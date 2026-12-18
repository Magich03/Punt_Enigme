//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Standalone UGC file request utilities for p2map_publish
//
//======================================================================//

#include "ugc_utils.h"
#include "tier1/strtools.h"
#include "tier1/fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CUGCFileRequest::CUGCFileRequest( void ) :
	m_hCloudID( k_UGCHandleInvalid ),
	m_AsyncControl( NULL ),
	m_UGCStatus( UGCFILEREQUEST_READY )
{
	m_szFileName[0] = '\0';
	m_szTargetDirectory[0] = '\0';
	m_szTargetFilename[0] = '\0';
	m_szErrorText[0] = '\0';
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CUGCFileRequest::~CUGCFileRequest( void )
{
	if ( m_AsyncControl != NULL )
	{
		g_pFullFileSystem->AsyncFinish( m_AsyncControl, true );
		g_pFullFileSystem->AsyncRelease( m_AsyncControl );
		m_AsyncControl = NULL;
	}

	m_bufContents.Clear();
}

//-----------------------------------------------------------------------------
// Purpose: Return target filename if overridden, otherwise cloud filename
//-----------------------------------------------------------------------------
const char *CUGCFileRequest::GetFileName( void ) const
{
	return ( m_szTargetFilename[0] == '\0' ) ? m_szFileName : m_szTargetFilename;
}

//-----------------------------------------------------------------------------
// Purpose: Get the local file name on disk, accounting for target directory
//-----------------------------------------------------------------------------
void CUGCFileRequest::GetLocalFileName( char *pDest, size_t strSize ) const
{
	if ( m_szTargetDirectory[0] != '\0' )
	{
		V_snprintf( pDest, strSize, "%s/%s", m_szTargetDirectory, GetFileName() );
	}
	else
	{
		V_strncpy( pDest, GetFileName(), strSize );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Mark request finished and clear temporary contents buffer
//-----------------------------------------------------------------------------
void CUGCFileRequest::MarkCompleteAndFree( void )
{
	m_bufContents.Clear();
	m_UGCStatus = UGCFILEREQUEST_FINISHED;
}

//-----------------------------------------------------------------------------
// Purpose: Record an error description and transition to error state
//-----------------------------------------------------------------------------
UGCFileRequestStatus_t CUGCFileRequest::ThrowError( const char *lpszDesc )
{
	V_strncpy( m_szErrorText, lpszDesc, ARRAYSIZE( m_szErrorText ) );
	Warning( "%s", m_szErrorText );
	m_UGCStatus = UGCFILEREQUEST_ERROR;
	return m_UGCStatus;
}

//-----------------------------------------------------------------------------
// Purpose: Check whether an up-to-date local copy already exists on disk
//-----------------------------------------------------------------------------
bool CUGCFileRequest::CheckLocalFileExists( const char *lpszTargetDirectory, const char *lpszTargetFilename, uint32 timeUpdated )
{
	if ( lpszTargetFilename == NULL )
		return false;

	char szLocalFullPath[MAX_PATH];
	if ( lpszTargetDirectory != NULL )
	{
		V_ComposeFileName( lpszTargetDirectory, lpszTargetFilename, szLocalFullPath, ARRAYSIZE( szLocalFullPath ) );
	}
	else
	{
		V_strncpy( szLocalFullPath, lpszTargetFilename, ARRAYSIZE( szLocalFullPath ) );
	}

	if ( g_pFullFileSystem->FileExists( szLocalFullPath ) )
	{
		if ( timeUpdated == 0 || timeUpdated < (uint32)g_pFullFileSystem->GetFileTime( szLocalFullPath, "MOD" ) )
		{
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Start a UGC download by cloud handle
//-----------------------------------------------------------------------------
UGCFileRequestStatus_t CUGCFileRequest::StartDownload( UGCHandle_t hFileHandle, const char *lpszTargetDirectory /*= NULL*/, const char *lpszTargetFilename /*= NULL*/, uint32 timeUpdated /*= 0*/, bool bForceUpdate /*= false*/ )
{
	m_UGCStatus = UGCFILEREQUEST_ERROR;

	if ( bForceUpdate == false && CheckLocalFileExists( lpszTargetDirectory, lpszTargetFilename, timeUpdated ) )
	{
		m_hCloudID = hFileHandle;
		m_UGCStatus = UGCFILEREQUEST_FINISHED;

		if ( lpszTargetDirectory != NULL )
		{
			V_strncpy( m_szTargetDirectory, lpszTargetDirectory, ARRAYSIZE( m_szTargetDirectory ) );
		}

		if ( lpszTargetFilename != NULL )
		{
			V_strncpy( m_szTargetFilename, lpszTargetFilename, ARRAYSIZE( m_szTargetFilename ) );
		}

		return m_UGCStatus;
	}

	SteamAPICall_t hSteamAPICall = SteamRemoteStorage()->UGCDownload( hFileHandle, 0 );
	m_callbackUGCDownload.Set( hSteamAPICall, this, &CUGCFileRequest::Steam_OnUGCDownload );

	if ( hSteamAPICall != k_uAPICallInvalid )
	{
		m_UGCStatus = UGCFILEREQUEST_DOWNLOADING;
		m_hCloudID = hFileHandle;

		if ( lpszTargetDirectory != NULL )
		{
			V_strncpy( m_szTargetDirectory, lpszTargetDirectory, ARRAYSIZE( m_szTargetDirectory ) );
		}

		if ( lpszTargetFilename != NULL )
		{
			V_strncpy( m_szTargetFilename, lpszTargetFilename, ARRAYSIZE( m_szTargetFilename ) );
		}

		return m_UGCStatus;
	}

	return ThrowError( "Failed to initiate download of file from cloud\n" );
}

//-----------------------------------------------------------------------------
// Purpose: Start an upload of a buffer by filename
//-----------------------------------------------------------------------------
UGCFileRequestStatus_t CUGCFileRequest::StartUpload( CUtlBuffer &buffer, const char *lpszFilename )
{
	m_UGCStatus = UGCFILEREQUEST_ERROR;

	if ( !SteamRemoteStorage() || !SteamRemoteStorage()->FileWrite( lpszFilename, buffer.Base(), buffer.TellPut() ) )
	{
		return ThrowError( "Failed to write file to cloud\n" );
	}

	SteamAPICall_t hSteamAPICall = SteamRemoteStorage()->FileShare( lpszFilename );
	m_callbackFileShare.Set( hSteamAPICall, this, &CUGCFileRequest::Steam_OnFileShare );

	V_ExtractFilePath( lpszFilename, m_szTargetDirectory, ARRAYSIZE( m_szTargetDirectory ) );
	V_StripTrailingSlash( m_szTargetDirectory );
	V_strncpy( m_szTargetFilename, V_UnqualifiedFileName( lpszFilename ), ARRAYSIZE( m_szTargetFilename ) );

	m_UGCStatus = UGCFILEREQUEST_UPLOADING;
	return m_UGCStatus;
}

//-----------------------------------------------------------------------------
// Purpose: FileShare complete callback
//-----------------------------------------------------------------------------
void CUGCFileRequest::Steam_OnFileShare( RemoteStorageFileShareResult_t *pResult, bool bError )
{
	if ( bError || pResult->m_eResult != k_EResultOK )
	{
		ThrowError( "Upload of file to Steam cloud failed!\n" );
		return;
	}

	m_hCloudID = pResult->m_hFile;
	MarkCompleteAndFree();
}

//-----------------------------------------------------------------------------
// Purpose: UGCDownload complete callback
//-----------------------------------------------------------------------------
void CUGCFileRequest::Steam_OnUGCDownload( RemoteStorageDownloadUGCResult_t *pResult, bool bError )
{
	if ( bError || pResult->m_eResult != k_EResultOK )
	{
		ThrowError( "Download of file from cloud failed!\n" );
		return;
	}

	AppId_t nAppID;
	char *pchName = NULL;
	int32 nFileSizeInBytes = -1;
	CSteamID steamIDOwner;

	if ( !SteamRemoteStorage()->GetUGCDetails( m_hCloudID, &nAppID, &pchName, &nFileSizeInBytes, &steamIDOwner ) || nFileSizeInBytes <= 0 )
	{
		ThrowError( "Unable to retrieve cloud file info from Steam\n" );
		return;
	}

	m_bufContents.Clear();
	m_bufContents.SeekPut( CUtlBuffer::SEEK_HEAD, nFileSizeInBytes );

	if ( SteamRemoteStorage()->UGCRead( m_hCloudID, m_bufContents.Base(), nFileSizeInBytes, 0, k_EUGCRead_ContinueReadingUntilFinished ) != nFileSizeInBytes )
	{
		ThrowError( "Failed call to UGCRead on cloud file\n" );
		return;
	}

	V_strncpy( m_szFileName, pchName, ARRAYSIZE( m_szFileName ) );
	if ( m_szTargetFilename[0] == '\0' )
	{
		V_strncpy( m_szTargetFilename, pchName, ARRAYSIZE( m_szTargetFilename ) );
	}

	char szLocalFullPath[MAX_PATH];
	const char *lpszUnqualifiedName = V_UnqualifiedFileName( GetFileName() );
	if ( m_szTargetDirectory[0] != '\0' )
	{
		V_snprintf( szLocalFullPath, ARRAYSIZE( szLocalFullPath ), "%s/%s", m_szTargetDirectory, lpszUnqualifiedName );
		g_pFullFileSystem->CreateDirHierarchy( m_szTargetDirectory, "DEFAULT_WRITE_PATH" );
	}
	else
	{
		V_snprintf( szLocalFullPath, ARRAYSIZE( szLocalFullPath ), "%s", lpszUnqualifiedName );
	}

	if ( g_pFullFileSystem->AsyncWrite( szLocalFullPath, m_bufContents.Base(), m_bufContents.TellPut(), false, false, &m_AsyncControl ) < FSASYNC_OK )
	{
		ThrowError( CFmtStr( "Async write of downloaded file %s failed\n", szLocalFullPath ) );
		return;
	}

	m_UGCStatus = UGCFILEREQUEST_DOWNLOAD_WRITING;
}

//-----------------------------------------------------------------------------
// Purpose: Poll async disk write progress and advance request state
//-----------------------------------------------------------------------------
UGCFileRequestStatus_t CUGCFileRequest::Update( void )
{
	switch ( m_UGCStatus )
	{
	case UGCFILEREQUEST_READY:
	case UGCFILEREQUEST_DOWNLOADING:
	case UGCFILEREQUEST_UPLOADING:
	case UGCFILEREQUEST_FINISHED:
		return m_UGCStatus;

	case UGCFILEREQUEST_DOWNLOAD_WRITING:
		if ( m_AsyncControl != NULL )
		{
			FSAsyncStatus_t status = g_pFullFileSystem->AsyncStatus( m_AsyncControl );
			switch ( status )
			{
			case FSASYNC_STATUS_PENDING:
			case FSASYNC_STATUS_INPROGRESS:
			case FSASYNC_STATUS_UNSERVICED:
				return UGCFILEREQUEST_DOWNLOAD_WRITING;

			case FSASYNC_ERR_FILEOPEN:
				return ThrowError( "Unable to write file to disc!\n" );
			}

			g_pFullFileSystem->AsyncFinish( m_AsyncControl, true );
			g_pFullFileSystem->AsyncRelease( m_AsyncControl );
			m_AsyncControl = NULL;

			MarkCompleteAndFree();
			return m_UGCStatus;
		}
		return ThrowError( "Lost handle to async handle for downloaded file write!" );

	default:
		return UGCFILEREQUEST_ERROR;
	}
}
