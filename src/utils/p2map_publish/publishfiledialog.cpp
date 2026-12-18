//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Dialog for publishing and updating Portal 2 maps on Steam Workshop
//
//======================================================================//

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

#include <setjmp.h>
#include <stdlib.h>

#include "publishfiledialog.h"

#include <vgui/ISurface.h>
#include <vgui/IVGui.h>
#include <vgui_controls/FileOpenDialog.h>
#include "tier1/KeyValues.h"
#include "tier1/strtools.h"
#include "tier1/utlbuffer.h"
#include "bitmap/imageformat.h"
#include "imageutils.h"
#include "bsplib.h"

#include "jpeglib/jpeglib.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern CUtlString g_strMapFilename;
extern CUtlString g_strPreviewFilename;

CFilePublishDialog *g_pFilePublishDialog = NULL;

//-----------------------------------------------------------------------------
// Purpose: Entity-to-Workshop-tag mapping table scanned during BSP parsing
//-----------------------------------------------------------------------------
struct TagEntity_t
{
	const char *lpszClassname;
	const char *lpszTag;
	const char *lpszKey;
	const char *lpszValue;
};

static TagEntity_t g_TagEntities[] =
{
	{ "info_player_start",			"Singleplayer",		NULL,					NULL },
	{ "info_coop_spawn",			"Cooperative",		NULL,					NULL },
	{ "prop_wall_projector",		"Light Bridge",		NULL,					NULL },
	{ "env_portal_laser",			"Laser Emitter",	NULL,					NULL },
	{ "prop_laser_relay",			"Laser Relay",		NULL,					NULL },
	{ "trigger_catapult",			"Faith Plate",		NULL,					NULL },
	{ "prop_tractor_beam",			"Tractor Beam",		NULL,					NULL },
	{ "info_paint_sprayer",			"Bounce Gel",		"PaintType",			"0" },
	{ "info_paint_sprayer",			"Speed Gel",		"PaintType",			"2" },
	{ "info_paint_sprayer",			"Conversion Gel",	"PaintType",			"3" },
	{ "prop_paint_bomb",			"Bounce Gel",		"PaintType",			"0" },
	{ "prop_paint_bomb",			"Speed Gel",		"PaintType",			"2" },
	{ "prop_paint_bomb",			"Conversion Gel",	"PaintType",			"3" },
	{ "paint_sphere",				"Bounce Gel",		"PaintType",			"0" },
	{ "paint_sphere",				"Speed Gel",		"PaintType",			"2" },
	{ "paint_sphere",				"Conversion Gel",	"PaintType",			"3" },
	{ "npc_portal_turret_floor",	"Turret",			NULL,					NULL },
	{ "logic_relay",				"Workshop Enabled",	"targetname",			"@relay_pti_level_end" },
	{ "logic_relay",				"Custom Story",		"disable_pti_audio",	"1" },
};

//-----------------------------------------------------------------------------
// Purpose: Parse a Portal 2 BSP file and extract Steam Workshop tags
//-----------------------------------------------------------------------------
static bool ParseBSP( const char *lpszFilename, CUtlVector<const char *> &vecTags )
{
	vecTags.Purge();

	LoadBSPFile( lpszFilename );
	ParseEntities();

	for ( int i = 0; i < num_entities; ++i )
	{
		for ( epair_t *pEpair = entities[i].epairs; pEpair != NULL; pEpair = pEpair->next )
		{
			if ( V_stricmp( pEpair->key, "classname" ) != 0 )
				continue;

			const char *lpszClassname = pEpair->value;
			for ( int j = 0; j < ARRAYSIZE( g_TagEntities ); ++j )
			{
				if ( V_stricmp( g_TagEntities[j].lpszClassname, lpszClassname ) != 0 )
					continue;

				if ( g_TagEntities[j].lpszKey != NULL && g_TagEntities[j].lpszValue != NULL )
				{
					epair_t *pKey = entities[i].epairs;
					while ( pKey != NULL && V_stricmp( pKey->key, g_TagEntities[j].lpszKey ) != 0 )
					{
						pKey = pKey->next;
					}

					if ( pKey == NULL || V_stricmp( pKey->value, g_TagEntities[j].lpszValue ) != 0 )
						continue;
				}

				const char *lpszTag = g_TagEntities[j].lpszTag;
				if ( vecTags.Find( lpszTag ) == vecTags.InvalidIndex() )
				{
					Msg( "Found tag: %s\n", lpszTag );
					vecTags.AddToTail( lpszTag );
				}
			}
		}
	}

	vecTags.AddToTail( "Custom Visuals" );

	// Cooperative maps should not also carry the Singleplayer tag
	if ( vecTags.Find( "Cooperative" ) != vecTags.InvalidIndex() )
	{
		Msg( "Removed singleplayer tag\n" );
		vecTags.FindAndRemove( "Singleplayer" );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Crop a rectangular sub-region out of an RGBA8888 buffer
//-----------------------------------------------------------------------------
static bool CropRGBAImage( int nX, int nY, int nSrcWidth, int nSrcHeight, int nDestWidth, int nDestHeight, const unsigned char *pSrc, unsigned char *pDest )
{
	(void)nSrcHeight;

	const size_t nRowBytes = (size_t)( nDestWidth * 4 );
	if ( nDestHeight > 0 )
	{
		const unsigned char *pSrcRow = pSrc + 4 * ( nX + nSrcWidth * nY );
		for ( int row = 0; row < nDestHeight; ++row )
		{
			memcpy( pDest, pSrcRow, nRowBytes );
			pSrcRow += nSrcWidth * 4;
			pDest += nRowBytes;
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: JPEG compression into a CUtlBuffer and writing to disk via LOCAL
//-----------------------------------------------------------------------------
#define JPEG_OUTPUT_BUF_SIZE 4096

struct JpegErrorHandler_t
{
	struct jpeg_error_mgr m_Base;
	jmp_buf m_ErrorContext;
};

static void JpegErrorHandler( j_common_ptr cinfo )
{
	JpegErrorHandler_t *pError = reinterpret_cast<JpegErrorHandler_t *>( cinfo->err );

	char buffer[JMSG_LENGTH_MAX];
	( *cinfo->err->format_message )( cinfo, buffer );
	Warning( "%s\n", buffer );

	longjmp( pError->m_ErrorContext, 1 );
}

struct JpegDestMgr_t
{
	struct jpeg_destination_mgr pub;
	CUtlBuffer *pBuffer;
	JOCTET *buffer;
};

static void JpegInitDestination( j_compress_ptr cinfo )
{
	JpegDestMgr_t *dest = (JpegDestMgr_t *)cinfo->dest;
	dest->buffer = (JOCTET *)( *cinfo->mem->alloc_small )( (j_common_ptr)cinfo, JPOOL_IMAGE, JPEG_OUTPUT_BUF_SIZE * sizeof( JOCTET ) );
	dest->pub.next_output_byte = dest->buffer;
	dest->pub.free_in_buffer = JPEG_OUTPUT_BUF_SIZE;
}

static boolean JpegEmptyOutputBuffer( j_compress_ptr cinfo )
{
	JpegDestMgr_t *dest = (JpegDestMgr_t *)cinfo->dest;
	dest->pBuffer->Put( dest->buffer, JPEG_OUTPUT_BUF_SIZE );
	dest->pub.next_output_byte = dest->buffer;
	dest->pub.free_in_buffer = JPEG_OUTPUT_BUF_SIZE;
	return TRUE;
}

static void JpegTermDestination( j_compress_ptr cinfo )
{
	JpegDestMgr_t *dest = (JpegDestMgr_t *)cinfo->dest;
	size_t datacount = JPEG_OUTPUT_BUF_SIZE - dest->pub.free_in_buffer;
	if ( datacount > 0 )
	{
		dest->pBuffer->Put( dest->buffer, datacount );
	}
}

static ConversionErrorType WriteRGBAAsJPEG( const unsigned char *pRGBAData, int nWidth, int nHeight, const char *lpszFilename )
{
	CUtlBuffer bufOutput;

	unsigned char *pRGBData = (unsigned char *)malloc( nWidth * nHeight * ImageLoader::SizeInBytes( IMAGE_FORMAT_RGB888 ) );
	if ( pRGBData == NULL )
	{
		return CE_MEMORY_ERROR;
	}

	ImageLoader::ConvertImageFormat( pRGBAData, IMAGE_FORMAT_RGBA8888, pRGBData, IMAGE_FORMAT_RGB888, nWidth, nHeight );

	const int nRowStride = nWidth * 3;

	struct jpeg_compress_struct cinfo;
	JpegErrorHandler_t jerr;

	cinfo.err = jpeg_std_error( &jerr.m_Base );
	jerr.m_Base.error_exit = JpegErrorHandler;

	jpeg_create_compress( &cinfo );

	if ( cinfo.dest == NULL )
	{
		cinfo.dest = (struct jpeg_destination_mgr *)( *cinfo.mem->alloc_small )( (j_common_ptr)&cinfo, JPOOL_PERMANENT, sizeof( JpegDestMgr_t ) );
	}

	JpegDestMgr_t *dest = (JpegDestMgr_t *)cinfo.dest;
	dest->pub.init_destination = JpegInitDestination;
	dest->pub.empty_output_buffer = JpegEmptyOutputBuffer;
	dest->pub.term_destination = JpegTermDestination;
	dest->pBuffer = &bufOutput;

	if ( setjmp( jerr.m_ErrorContext ) )
	{
		free( pRGBData );
		return CE_MEMORY_ERROR;
	}

	cinfo.image_width = nWidth;
	cinfo.image_height = nHeight;
	cinfo.input_components = 3;
	cinfo.in_color_space = JCS_RGB;

	jpeg_set_defaults( &cinfo );
	jpeg_set_quality( &cinfo, 100, TRUE );
	jpeg_start_compress( &cinfo, TRUE );

	JSAMPROW row_pointer[1];
	while ( cinfo.next_scanline < cinfo.image_height )
	{
		row_pointer[0] = &pRGBData[cinfo.next_scanline * nRowStride];
		jpeg_write_scanlines( &cinfo, row_pointer, 1 );
	}

	jpeg_finish_compress( &cinfo );
	jpeg_destroy_compress( &cinfo );

	free( pRGBData );

	FileHandle_t fh = g_pFullFileSystem->Open( lpszFilename, "wb", "LOCAL" );
	if ( fh != FILESYSTEM_INVALID_HANDLE )
	{
		g_pFullFileSystem->Write( bufOutput.Base(), bufOutput.TellPut(), fh );
		g_pFullFileSystem->Flush( fh );
		g_pFullFileSystem->Close( fh );
	}

	return CE_SUCCESS;
}

//=============================================================================
// CJPGImagePanel
//=============================================================================

CJPGImagePanel::CJPGImagePanel( Panel *parent, const char *name ) :
	BaseClass( parent, name ),
	m_nTextureID( -1 )
{
}

CJPGImagePanel::~CJPGImagePanel()
{
	if ( m_nTextureID != -1 )
	{
		surface()->DestroyTextureID( m_nTextureID );
	}
}

void CJPGImagePanel::SetImage( const unsigned char *pRGBAData, int nWidth, int nHeight )
{
	if ( m_nTextureID != -1 )
	{
		surface()->DestroyTextureID( m_nTextureID );
	}

	if ( pRGBAData == NULL )
	{
		m_nTextureID = -1;
		return;
	}

	unsigned char *pStretched = (unsigned char *)malloc( nWidth * nHeight * ImageLoader::SizeInBytes( IMAGE_FORMAT_RGBA8888 ) );
	if ( ImgUtl_StretchRGBAImage( pRGBAData, nWidth, nHeight, pStretched, GetWide(), GetTall() ) == CE_SUCCESS )
	{
		unsigned char *pBGRA = (unsigned char *)malloc( nWidth * nHeight * ImageLoader::SizeInBytes( IMAGE_FORMAT_BGRA8888 ) );
		ImageLoader::ConvertImageFormat( pStretched, IMAGE_FORMAT_RGBA8888, pBGRA, IMAGE_FORMAT_BGRA8888, nWidth, nHeight );

		m_nTextureID = surface()->CreateNewTextureID( true );
		surface()->DrawSetTextureRGBA( m_nTextureID, pBGRA, GetWide(), GetTall() );

		free( pBGRA );
	}

	free( pStretched );
	InvalidateLayout( true, false );
}

void CJPGImagePanel::PaintBackground()
{
	BaseClass::PaintBackground();

	surface()->DrawSetColor( GetFillColor() );
	surface()->DrawFilledRect( 0, 0, GetWide(), GetTall() );

	if ( m_nTextureID != -1 )
	{
		surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
		surface()->DrawSetTexture( m_nTextureID );
		surface()->DrawTexturedRect( 0, 0, GetWide(), GetTall() );
	}
}

//=============================================================================
// CFilePublishDialog
//=============================================================================

CFilePublishDialog::CFilePublishDialog( Panel *parent, const char *name, PublishedFileDetails_t *pFileDetails ) :
	BaseClass( parent, name )
{
	g_pFilePublishDialog = this;
	m_bValidMap = false;
	m_bValidPreview = false;

	ivgui()->AddTickSignal( GetVPanel(), 0 );

	LoadControlSettings( "PublishFileDialog.res" );

	if ( pFileDetails != NULL )
	{
		m_FileDetails = *pFileDetails;
		m_bNewFile = false;
		g_strMapFilename = m_FileDetails.lpszFilename;
	}
	else
	{
		m_FileDetails.publishedFileDetails.m_hFile = k_UGCHandleInvalid;
		m_FileDetails.publishedFileDetails.m_hPreviewFile = k_UGCHandleInvalid;
		m_FileDetails.lpszFilename = NULL;
		m_FileDetails.publishedFileDetails.m_eVisibility = k_ERemoteStoragePublishedFileVisibilityPublic;
		m_FileDetails.publishedFileDetails.m_nConsumerAppID = 0;
		m_FileDetails.publishedFileDetails.m_nCreatorAppID = 0;
		m_FileDetails.publishedFileDetails.m_nPublishedFileId = 0;
		m_FileDetails.publishedFileDetails.m_rtimeCreated = 0;
		m_FileDetails.publishedFileDetails.m_rtimeUpdated = 0;
		m_FileDetails.publishedFileDetails.m_ulSteamIDOwner = 0;
		memset( m_FileDetails.publishedFileDetails.m_rgchDescription, 0, sizeof( m_FileDetails.publishedFileDetails.m_rgchDescription ) );
		memset( m_FileDetails.publishedFileDetails.m_rgchTitle, 0, sizeof( m_FileDetails.publishedFileDetails.m_rgchTitle ) );
		m_bNewFile = true;
	}

	m_nDirtyFlags = 0;
	m_nBrowseType = BROWSE_NONE;

	m_pPreviewImage = new CJPGImagePanel( this, "PreviewImage" );
	m_pPreviewImage->SetSize( 225, 126 );
	m_pPreviewImage->SetVisible( true );
	m_pPreviewImage->SetPos( 32, 56 );
	m_pPreviewImage->SetFillColor( Color( 0, 0, 0, 255 ) );

	m_pStatusBox = NULL;
	m_pPreviewData = NULL;
	m_bAutoPublish = false;
	m_bDownloadingPreview = false;
}

CFilePublishDialog::~CFilePublishDialog()
{
	g_pFilePublishDialog = NULL;

	if ( m_pPreviewData != NULL )
	{
		free( m_pPreviewData );
		m_pPreviewData = NULL;
	}
}

void CFilePublishDialog::SetAutoPublish( CUtlString strMapFilename, CUtlString strPreviewFilename )
{
	m_bAutoPublish = true;
	m_strAutoMap = strMapFilename;
	m_strAutoPreview = strPreviewFilename;
}

bool CFilePublishDialog::ParseFile( const char *lpszFilename )
{
	return ParseBSP( lpszFilename, m_vecTags );
}

void CFilePublishDialog::OnClose()
{
	BaseClass::OnClose();
	PostActionSignal( new KeyValues( "ChildClosed" ) );
}

void CFilePublishDialog::ShowErrorBox( const char *lpszError )
{
	MessageBox *pBox = new MessageBox( "", lpszError, this );
	pBox->DoModal();
}

void CFilePublishDialog::ShowStatusBox( const char *lpszStatus )
{
	if ( m_pStatusBox != NULL )
	{
		m_pStatusBox->CloseModal();
		m_pStatusBox = NULL;
	}

	m_pStatusBox = new MessageBox( "", lpszStatus, this );
	m_pStatusBox->SetOKButtonVisible( false );
	m_pStatusBox->MoveToCenterOfScreen();
	m_pStatusBox->MoveToFront();
	m_pStatusBox->DoModal();
}

void CFilePublishDialog::DownloadPreview()
{
	if ( !m_bNewFile )
	{
		ShowStatusBox( "Retrieving file information..." );

		char szThumbFilename[MAX_PATH];
		V_snprintf( szThumbFilename, sizeof( szThumbFilename ), "%d_thumb.jpg", (int)m_FileDetails.publishedFileDetails.m_nPublishedFileId );

		m_UGCPreviewRequest.StartDownload( m_FileDetails.publishedFileDetails.m_hPreviewFile, NULL, szThumbFilename, 0, false );
		m_bDownloadingPreview = true;
	}
}

void CFilePublishDialog::PopulateFields()
{
	m_pFileTitle->SetText( m_FileDetails.publishedFileDetails.m_rgchTitle );
	m_pFileDesc->SetText( m_FileDetails.publishedFileDetails.m_rgchDescription );

	if ( m_FileDetails.lpszFilename != NULL && m_FileDetails.lpszFilename[0] != '\0' )
	{
		m_pSourceFile->SetText( m_FileDetails.lpszFilename );
	}
}

void CFilePublishDialog::UpdatePublishButtonState()
{
	if ( m_bNewFile )
	{
		if ( m_bValidMap && m_bValidPreview && m_pCheckboxWorkshop != NULL && m_pCheckboxWorkshop->IsSelected() )
		{
			m_pButtonPublish->SetEnabled( true );
		}
		else
		{
			m_pButtonPublish->SetEnabled( false );
		}
	}
	else
	{
		bool bEnabled = ( m_pCheckboxWorkshop != NULL && m_pCheckboxWorkshop->IsSelected() );
		m_pButtonPublish->SetEnabled( bEnabled );
	}
}

bool CFilePublishDialog::ResizePreviewImage( const unsigned char *pRGBAData, int nDataSize, unsigned int nWidth, unsigned int nHeight )
{
	(void)nDataSize;

	float flTargetRatio = (float)GetPreviewWidth() / (float)GetPreviewHeight();
	float flSourceRatio = (float)nWidth / (float)nHeight;

	unsigned int nScaledWidth = 0;
	unsigned int nScaledHeight = 0;

	if ( flTargetRatio > flSourceRatio )
	{
		nScaledWidth = GetPreviewWidth();
		nScaledHeight = (unsigned int)( (float)GetPreviewWidth() / flSourceRatio );
	}
	else
	{
		if ( flSourceRatio > flTargetRatio )
		{
			nScaledWidth = (unsigned int)( (float)GetPreviewHeight() * flSourceRatio );
		}
		else
		{
			nScaledWidth = GetPreviewWidth();
		}
		nScaledHeight = GetPreviewHeight();
	}

	unsigned char *pScaledBuffer = (unsigned char *)malloc( nScaledWidth * nScaledHeight * 4 );
	if ( pScaledBuffer == NULL )
	{
		return false;
	}

	if ( ImgUtl_StretchRGBAImage( pRGBAData, nWidth, nHeight, pScaledBuffer, nScaledWidth, nScaledHeight ) == CE_SUCCESS )
	{
		if ( m_pPreviewData != NULL )
		{
			free( m_pPreviewData );
			m_pPreviewData = NULL;
		}

		m_pPreviewData = (unsigned char *)malloc( GetPreviewWidth() * GetPreviewHeight() * 4 );
		if ( m_pPreviewData == NULL )
		{
			free( pScaledBuffer );
			return false;
		}

		int nCropX = ( nScaledWidth - GetPreviewWidth() ) / 2;
		int nCropY = ( nScaledHeight - GetPreviewHeight() ) / 2;

		if ( CropRGBAImage( nCropX, nCropY, nScaledWidth, nScaledHeight, GetPreviewWidth(), GetPreviewHeight(), pScaledBuffer, m_pPreviewData ) )
		{
			m_pPreviewImage->SetShouldScaleImage( true );
			m_pPreviewImage->SetImage( m_pPreviewData, GetPreviewWidth(), GetPreviewHeight() );
		}
		else
		{
			char szError[128];
			V_snprintf( szError, sizeof( szError ), "Failed to resize preview file!\nPlease verify the image format and try again." );
			ShowErrorBox( szError );
		}
	}

	free( pScaledBuffer );
	return true;
}

void CFilePublishDialog::SetPreviewFile( const char *lpszFilename )
{
	if ( lpszFilename == NULL )
		return;

	g_strPreviewFilename = lpszFilename;
	m_bValidPreview = false;

	int nWidth = 0;
	int nHeight = 0;
	ConversionErrorType errCode = CE_SUCCESS;

	unsigned char *pRGBAData = ImgUtl_ReadImageAsRGBA( lpszFilename, nWidth, nHeight, errCode );
	if ( errCode != CE_SUCCESS )
	{
		m_pPreviewImage->SetImage( NULL, 0, 0 );
		ShowErrorBox( "Unable to parse preview image!\nPlease check your file type and try again." );
		return;
	}

	if ( ResizePreviewImage( pRGBAData, nWidth * nHeight * 4, nWidth, nHeight ) )
	{
		m_bValidPreview = true;
		free( pRGBAData );
		UpdatePublishButtonState();
		return;
	}

	free( pRGBAData );
	m_pPreviewImage->SetImage( NULL, 0, 0 );
	ShowErrorBox( "Unable to convert preview image!\n\nPlease check your file type and try again." );
}

void CFilePublishDialog::SetMapFile( const char *lpszFilename )
{
	if ( !ParseFile( lpszFilename ) )
	{
		ShowErrorBox( "Invalid BSP File!\nPlease ensure the validity of the BSP file you're attempting to upload." );
		return;
	}

	if ( !m_vecTags.FindAndRemove( "Workshop Enabled" ) )
	{
		ShowErrorBox( "This map does not have proper support for Workshop.\nPlease visit http://www.thinkwithportals.com/puzzlemaker/workshop_compatibility.php for more information." );
		return;
	}

	m_bValidMap = true;
	g_strMapFilename = lpszFilename;

	char szFileBase[MAX_PATH];
	V_FileBase( g_strMapFilename.String(), szFileBase, sizeof( szFileBase ) );
	V_strncat( szFileBase, ".bsp", sizeof( szFileBase ) );
	m_pSourceFile->SetText( szFileBase );

	UpdatePublishButtonState();
}

void CFilePublishDialog::OnTick()
{
	BaseClass::OnTick();

	if ( m_bDownloadingPreview )
	{
		UGCFileRequestStatus_t status = m_UGCPreviewRequest.Update();
		if ( status == UGCFILEREQUEST_ERROR )
		{
			Warning( "An error occurred while attempting to download a file from the UGC server!\n" );
			m_bDownloadingPreview = false;
		}
		else if ( status == UGCFILEREQUEST_FINISHED )
		{
			char szLocalFilename[MAX_PATH];
			char szFullPath[MAX_PATH];

			m_UGCPreviewRequest.GetLocalFileName( szLocalFilename, sizeof( szLocalFilename ) );
			g_pFullFileSystem->RelativePathToFullPath( szLocalFilename, NULL, szFullPath, sizeof( szFullPath ) );

			SetPreviewFile( szFullPath );

			m_bDownloadingPreview = false;
			m_pStatusBox->CloseModal();
			m_pStatusBox = NULL;
		}
	}
}

void CFilePublishDialog::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pFileTitle = dynamic_cast<TextEntry *>( FindChildByName( "FileTitle" ) );
	m_pFileTitle->AddActionSignalTarget( this );

	m_pFileDesc = dynamic_cast<TextEntry *>( FindChildByName( "FileDesc" ) );
	if ( m_pFileDesc != NULL )
	{
		m_pFileDesc->SetMultiline( true );
		m_pFileDesc->SetVerticalScrollbar( true );
	}

	m_pSourceFile = dynamic_cast<TextEntry *>( FindChildByName( "SourceFile" ) );
	m_pSourceFile->SetText( g_strMapFilename.String() );

	m_pButtonPublish = dynamic_cast<Button *>( FindChildByName( "ButtonPublish" ) );

	m_pCheckboxWorkshop = dynamic_cast<CheckButton *>( FindChildByName( "CheckboxWorkshop" ) );
	if ( m_pCheckboxWorkshop == NULL )
	{
		exit( 0 );
	}
	m_pCheckboxWorkshop->SetSelected( false );

	if ( !m_bNewFile )
	{
		m_pButtonPublish->SetText( "Update" );
		m_pButtonPublish->SetCommand( "Update" );
	}

	if ( m_bAutoPublish )
	{
		m_bAutoPublish = false;

		if ( m_strAutoPreview.Length() != 0 )
		{
			SetPreviewFile( m_strAutoPreview.String() );
			m_nDirtyFlags |= PF_DIRTY_PREVIEW;
		}

		if ( m_strAutoMap.Length() != 0 )
		{
			SetMapFile( m_strAutoMap.String() );
			m_nDirtyFlags |= PF_DIRTY_FILE;
		}
	}
	else
	{
		DownloadPreview();
	}

	PopulateFields();
	UpdatePublishButtonState();
}

void CFilePublishDialog::OnFileSelected( const char *fullpath )
{
	if ( m_nBrowseType == BROWSE_MAP )
	{
		m_nDirtyFlags |= PF_DIRTY_FILE;
		SetMapFile( fullpath );
	}
	else if ( m_nBrowseType == BROWSE_PREVIEW )
	{
		m_nDirtyFlags |= PF_DIRTY_PREVIEW;
		SetPreviewFile( fullpath );
	}
}

bool CFilePublishDialog::SavePreviewFile( const char *lpszFilename )
{
	if ( WriteRGBAAsJPEG( m_pPreviewData, GetPreviewWidth(), GetPreviewHeight(), lpszFilename ) == CE_SUCCESS )
	{
		return true;
	}

	char szError[128];
	V_snprintf( szError, sizeof( szError ), "Failed to write JPEG file %s to disk!\nPlease verify the filename and format, then try again.", lpszFilename );
	ShowErrorBox( szError );
	return false;
}

bool CFilePublishDialog::UploadFileToSteamCloud( const char *lpszFilename )
{
	char szError[256];

	int32 nTotalBytes = 0;
	int32 nAvailableBytes = 0;
	if ( !SteamRemoteStorage()->GetQuota( &nTotalBytes, &nAvailableBytes ) )
	{
		V_snprintf( szError, sizeof( szError ), "Cannot upload file: %s\nSteam Cloud does not appear to be available!", lpszFilename );
		ShowErrorBox( szError );
		return false;
	}

	if ( !g_pFullFileSystem->FileExists( lpszFilename ) )
	{
		char szMissingError[256];
		V_snprintf( szMissingError, sizeof( szMissingError ), "Cannot upload file: %s\nThe file was not found on disk!", lpszFilename );
		ShowErrorBox( szMissingError );
		return false;
	}

	unsigned int nFileSize = g_pFullFileSystem->Size( lpszFilename );
	if ( nFileSize >= (unsigned int)nAvailableBytes )
	{
		V_snprintf( szError, sizeof( szError ),
			"Cannot upload file: %s\n"
			"Steam Cloud quota would be exhausted!\n"
			"Only %d bytes are available in your Steam Cloud.\n"
			"Please delete files from your cloud to make room!",
			lpszFilename,
			nAvailableBytes );
		ShowErrorBox( szError );
		return false;
	}

	CUtlBuffer bufFile;
	g_pFullFileSystem->ReadFile( lpszFilename, NULL, bufFile );

	char szCloudFilename[MAX_PATH];
	V_ComposeFileName( "mymaps", V_UnqualifiedFileName( lpszFilename ), szCloudFilename, sizeof( szCloudFilename ) );

	UGCFileWriteStreamHandle_t hStream = SteamRemoteStorage()->FileWriteStreamOpen( szCloudFilename );
	if ( hStream == k_UGCFileStreamHandleInvalid )
	{
		V_snprintf( szError, sizeof( szError ), "Failed to write file %s to Steam Cloud!\nPlease verify the filename and try again.", szCloudFilename );
		ShowErrorBox( szError );
		return false;
	}

	unsigned int nOffset = 0;
	unsigned int nRemaining = bufFile.TellPut();
	while ( nRemaining > 0 )
	{
		unsigned int nChunkSize = ( nRemaining >= k_unMaxCloudFileChunkSize ) ? k_unMaxCloudFileChunkSize : nRemaining;
		if ( !SteamRemoteStorage()->FileWriteStreamWriteChunk( hStream, (const unsigned char *)bufFile.Base() + nOffset, nChunkSize ) )
		{
			SteamRemoteStorage()->FileWriteStreamCancel( hStream );
			V_snprintf( szError, sizeof( szError ), "Failed to write chunk to Steam Cloud!\n" );
			ShowErrorBox( szError );
			return false;
		}

		nOffset += nChunkSize;
		nRemaining -= nChunkSize;
	}

	if ( !SteamRemoteStorage()->FileWriteStreamClose( hStream ) )
	{
		V_snprintf( szError, sizeof( szError ), "Failed to close file stream to Steam Cloud!\n" );
		ShowErrorBox( szError );
		return false;
	}

	bufFile.Purge();
	return true;
}

bool CFilePublishDialog::PublishFile( const char *lpszSourceFile, const char *lpszPreviewFile )
{
	if ( !UploadFileToSteamCloud( lpszSourceFile ) )
	{
		return false;
	}

	SavePreviewFile( lpszPreviewFile );
	if ( !UploadFileToSteamCloud( lpszPreviewFile ) )
	{
		return false;
	}

	char szTitle[k_cchPublishedDocumentTitleMax];
	m_pFileTitle->GetText( szTitle, sizeof( szTitle ) );

	char szDesc[k_cchPublishedDocumentDescriptionMax];
	m_pFileDesc->GetText( szDesc, sizeof( szDesc ) );

	char szCloudFile[MAX_PATH];
	V_ComposeFileName( "mymaps", V_UnqualifiedFileName( lpszSourceFile ), szCloudFile, sizeof( szCloudFile ) );

	char szCloudPreview[MAX_PATH];
	V_ComposeFileName( "mymaps", V_UnqualifiedFileName( lpszPreviewFile ), szCloudPreview, sizeof( szCloudPreview ) );

	SteamParamStringArray_t tags;
	tags.m_ppStrings = m_vecTags.Base();
	tags.m_nNumStrings = m_vecTags.Count();

	EWorkshopFileType eFileType = IsMicrotransaction() ? k_EWorkshopFileTypeMicrotransaction : k_EWorkshopFileTypeCommunity;

	SteamAPICall_t hCall = SteamRemoteStorage()->PublishWorkshopFile(
		szCloudFile,
		szCloudPreview,
		GetTargetAppID(),
		szTitle,
		szDesc,
		k_ERemoteStoragePublishedFileVisibilityPublic,
		&tags,
		eFileType );

	if ( hCall != k_uAPICallInvalid )
	{
		m_callbackPublishFile.Set( hCall, this, &CFilePublishDialog::OnPublishFile );
		ShowStatusBox( "Publishing file, please wait..." );
		return true;
	}

	ShowErrorBox( "Failed to publish the file to Steam!" );
	return false;
}

void CFilePublishDialog::OnPublishFile( RemoteStoragePublishFileResult_t *pResult, bool bIOFailure )
{
	m_pStatusBox->CloseModal();
	m_pStatusBox = NULL;

	if ( bIOFailure || pResult->m_eResult != k_EResultOK )
	{
		ShowErrorBox( "Failed to publish file!" );
		return;
	}

	char szURL[MAX_PATH];
	V_snprintf( szURL, sizeof( szURL ), "http://%s.steamcommunity.com/sharedfiles/filedetails/?id=%llu",
		( SteamUtils()->GetConnectedUniverse() == k_EUniverseBeta ) ? "beta" : "www",
		pResult->m_nPublishedFileId );

	ShellExecuteA( NULL, "open", szURL, NULL, NULL, SW_SHOWNORMAL );

	PostActionSignal( new KeyValues( "ChangedFile", "nPublishedFileID", (int)pResult->m_nPublishedFileId ) );
	CloseModal();
}

void CFilePublishDialog::UpdatePublishedFile()
{
	ShowStatusBox( "Updating, please wait..." );

	PublishedFileUpdateHandle_t hUpdate = SteamRemoteStorage()->CreatePublishedFileUpdateRequest( m_FileDetails.publishedFileDetails.m_nPublishedFileId );

	char szTitle[MAX_PATH];
	m_pFileTitle->GetText( szTitle, sizeof( szTitle ) );
	if ( V_stricmp( szTitle, m_FileDetails.publishedFileDetails.m_rgchTitle ) != 0 )
	{
		SteamRemoteStorage()->UpdatePublishedFileTitle( hUpdate, szTitle );
	}

	char szDesc[MAX_PATH];
	m_pFileDesc->GetText( szDesc, sizeof( szDesc ) );
	if ( V_stricmp( szDesc, m_FileDetails.publishedFileDetails.m_rgchDescription ) != 0 )
	{
		SteamRemoteStorage()->UpdatePublishedFileDescription( hUpdate, szDesc );
	}

	char szBaseName[MAX_PATH];
	V_StripExtension( g_strMapFilename.String(), szBaseName, sizeof( szBaseName ) );

	if ( m_nDirtyFlags & PF_DIRTY_PREVIEW )
	{
		char szPreviewFile[MAX_PATH];
		V_snprintf( szPreviewFile, sizeof( szPreviewFile ), "%s_thumb.jpg", szBaseName );

		SavePreviewFile( szPreviewFile );
		if ( !UploadFileToSteamCloud( szPreviewFile ) )
		{
			m_pStatusBox->CloseModal();
			m_pStatusBox = NULL;
			return;
		}

		char szCloudPreview[MAX_PATH];
		V_ComposeFileName( "mymaps", V_UnqualifiedFileName( szPreviewFile ), szCloudPreview, sizeof( szCloudPreview ) );
		SteamRemoteStorage()->UpdatePublishedFilePreviewFile( hUpdate, szCloudPreview );
	}

	if ( m_nDirtyFlags & PF_DIRTY_FILE )
	{
		if ( !UploadFileToSteamCloud( g_strMapFilename.String() ) )
		{
			m_pStatusBox->CloseModal();
			m_pStatusBox = NULL;
			return;
		}

		char szCloudFile[MAX_PATH];
		V_ComposeFileName( "mymaps", V_UnqualifiedFileName( g_strMapFilename.String() ), szCloudFile, sizeof( szCloudFile ) );
		SteamRemoteStorage()->UpdatePublishedFileFile( hUpdate, szCloudFile );

		SteamParamStringArray_t tags;
		tags.m_ppStrings = m_vecTags.Base();
		tags.m_nNumStrings = m_vecTags.Count();
		SteamRemoteStorage()->UpdatePublishedFileTags( hUpdate, &tags );
	}

	SteamAPICall_t hCall = SteamRemoteStorage()->CommitPublishedFileUpdate( hUpdate );
	if ( hCall != k_uAPICallInvalid )
	{
		m_callbackUpdatePublishedFile.Set( hCall, this, &CFilePublishDialog::OnUpdatePublishedFile );
	}
	else
	{
		ShowErrorBox( "Unable to update file in Steam!" );
	}
}

void CFilePublishDialog::OnUpdatePublishedFile( RemoteStorageUpdatePublishedFileResult_t *pResult, bool bIOFailure )
{
	m_pStatusBox->CloseModal();
	m_pStatusBox = NULL;

	if ( bIOFailure || pResult->m_eResult != k_EResultOK )
	{
		ShowErrorBox( "Failed to update file! Please try again later." );
		return;
	}

	PostActionSignal( new KeyValues( "ChangedFile", "nPublishedFileID", (int)m_FileDetails.publishedFileDetails.m_nPublishedFileId ) );
	CloseModal();
}

void CFilePublishDialog::OnCommand( const char *command )
{
	if ( V_stricmp( command, "Publish" ) == 0 )
	{
		bool bHasTitle = ( m_pFileTitle->GetTextLength() > 0 );
		bool bHasDesc = ( m_pFileDesc->GetTextLength() > 0 );
		if ( !bHasTitle && !bHasDesc )
		{
			ShowErrorBox( "You cannot publish a file without a title and description!" );
			return;
		}

		char szBaseName[MAX_PATH];
		char szPreviewFile[MAX_PATH];
		V_StripExtension( g_strMapFilename.String(), szBaseName, sizeof( szBaseName ) );
		V_snprintf( szPreviewFile, sizeof( szPreviewFile ), "%s_thumb.jpg", szBaseName );

		PublishFile( g_strMapFilename.String(), szPreviewFile );
	}
	else if ( V_stricmp( command, "Update" ) == 0 )
	{
		UpdatePublishedFile();
	}
	else if ( V_stricmp( command, "MapBrowse" ) == 0 )
	{
		m_nBrowseType = BROWSE_MAP;

		FileOpenDialog *pDialog = new FileOpenDialog( this, "Select File", true );
		pDialog->MakeReadyForUse();
		pDialog->AddFilter( GetSourceFileFilter(), GetSourceFileFilterName(), true );

		char szCurrentFile[1024];
		m_pSourceFile->GetText( szCurrentFile, sizeof( szCurrentFile ) );

		char szDirectory[MAX_PATH];
		g_pFullFileSystem->GetCurrentDirectory( szDirectory, sizeof( szDirectory ) );
		pDialog->SetStartDirectory( szDirectory );

		pDialog->MoveToCenterOfScreen();
		pDialog->AddActionSignalTarget( this );
		pDialog->SetDeleteSelfOnClose( true );
		pDialog->DoModal( false );
	}
	else if ( V_stricmp( command, "PreviewBrowse" ) == 0 )
	{
		m_nBrowseType = BROWSE_PREVIEW;

		FileOpenDialog *pDialog = new FileOpenDialog( this, "Select File", true );
		pDialog->MakeReadyForUse();
		pDialog->AddFilter( GetPreviewFileFilter(), GetPreviewFileFilterName(), true );

		char szDirectory[MAX_PATH];
		g_pFullFileSystem->GetCurrentDirectory( szDirectory, sizeof( szDirectory ) );
		pDialog->SetStartDirectory( szDirectory );

		pDialog->MoveToCenterOfScreen();
		pDialog->AddActionSignalTarget( this );
		pDialog->SetDeleteSelfOnClose( true );
		pDialog->DoModal( false );
	}
	else if ( V_stricmp( command, "ViewTerms" ) == 0 )
	{
		ShellExecuteA( NULL, "open", "http://www.steamcommunity.com/workshop/workshoplegalagreement", NULL, NULL, SW_SHOWNORMAL );
	}
	else if ( V_stricmp( command, "AgreementChanged" ) == 0 )
	{
		UpdatePublishButtonState();
	}

	BaseClass::OnCommand( command );
}
