//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Browser dialog for managing the user's published Portal 2 maps
//
//======================================================================//

#include "publishedfilebrowserdialog.h"
#include "publishfiledialog.h"

#include <vgui/ISystem.h>
#include <vgui/IVGui.h>
#include "tier1/KeyValues.h"
#include "tier1/strtools.h"
#include "rtime.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

CPublishedFileBrowserDialog *g_pPublishedFileBrowserDialog = NULL;

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CPublishedFileBrowserDialog::CPublishedFileBrowserDialog( Panel *parent, const char *name ) :
	BaseClass( parent, name ),
	m_pPublishedFileList( NULL ),
	m_pStatusBox( NULL ),
	m_nTotalFilesToQuery( 0 ),
	m_nCurrentFileID( k_PublishedFileIdInvalid ),
	m_lQueryStartTime( 0 ),
	m_lQueryTimeout( 0 ),
	m_bQueryError( false ),
	m_bAutoPublish( false )
{
	g_pPublishedFileBrowserDialog = this;

	LoadControlSettings( "PublishedFileBrowserDialog.res" );
	ivgui()->AddTickSignal( GetVPanel(), 0 );
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CPublishedFileBrowserDialog::~CPublishedFileBrowserDialog()
{
	g_pPublishedFileBrowserDialog = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Configure automatic publish/update flow from command-line arguments
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::SetAutoPublish( CUtlString strMapFilename, CUtlString strPreviewFilename )
{
	m_bAutoPublish = true;
	m_strAutoMap = strMapFilename;
	m_strAutoPreview = strPreviewFilename;
}

//-----------------------------------------------------------------------------
// Purpose: Stop VGUI message loop when browser dialog closes
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnClose()
{
	BaseClass::OnClose();
	ivgui()->Stop();
}

//-----------------------------------------------------------------------------
// Purpose: Close browser automatically after auto-publish child dialog closes
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnChildClosed()
{
	if ( m_bAutoPublish )
	{
		SetVisible( false );
		Close();
	}
}

//-----------------------------------------------------------------------------
// Purpose: List item selection handler
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnItemSelected( const char *pPanelName )
{
	(void)pPanelName;
}

//-----------------------------------------------------------------------------
// Purpose: Refresh an entry after publishing or editing completes
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnChangedFile( int nPublishedFileID )
{
	if ( m_bAutoPublish )
	{
		SetVisible( false );
		Close();
		return;
	}

	PublishedFileId_t nFileID = (PublishedFileId_t)nPublishedFileID;
	RemovePublishedFile( nFileID );
	m_vecPendingFileIDs.AddToTail( nFileID );

	if ( m_pStatusBox != NULL )
	{
		m_pStatusBox->CloseModal();
		m_pStatusBox = NULL;
	}

	m_pStatusBox = new MessageBox( "", "Updating file, please wait...", this );
	m_pStatusBox->SetOKButtonVisible( false );
	m_pStatusBox->MoveToCenterOfScreen();
	m_pStatusBox->MoveToFront();
	m_pStatusBox->DoModal();

	m_nTotalFilesToQuery = m_vecPendingFileIDs.Count();
	m_lQueryStartTime = system()->GetTimeMillis();
	m_lQueryTimeout = 15000;
	m_bQueryError = false;

	QueryNextFile();
}

//-----------------------------------------------------------------------------
// Purpose: Initialize list columns and begin enumerating user's Workshop files
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pPublishedFileList = dynamic_cast<ListPanel *>( FindChildByName( "PublishedFileList" ) );
	m_pPublishedFileList->SetEnabled( true );
	m_pPublishedFileList->AddColumnHeader( 0, "title", "Title", 200 );
	m_pPublishedFileList->AddColumnHeader( 1, "file", "File", 200 );
	m_pPublishedFileList->AddColumnHeader( 2, "updated", "Last Updated", 80 );
	m_pPublishedFileList->SetMultiselectEnabled( false );
	m_pPublishedFileList->SetEmptyListText( "No Published Files" );
	m_pPublishedFileList->SetDragEnabled( false );
	m_pPublishedFileList->AddActionSignalTarget( this );
	m_pPublishedFileList->SetIgnoreDoubleClick( false );

	EnumeratePublishedFiles();
}

//-----------------------------------------------------------------------------
// Purpose: Poll for Steam file retrieval timeout
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnTick()
{
	BaseClass::OnTick();

	if ( m_pStatusBox != NULL )
	{
		if ( system()->GetTimeMillis() - m_lQueryStartTime > m_lQueryTimeout )
		{
			DevMsg( "Timeout on file requests!\n" );
			m_pStatusBox->CloseModal();
			m_pStatusBox = NULL;

			MessageBox *pError = new MessageBox( "Error", "File retrieval has timed out!\nSome files may be missing from the list. Please try again.", this );
			pError->DoModal();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Query Steam for the current user's published Workshop files
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::EnumeratePublishedFiles()
{
	ISteamRemoteStorage *pRemoteStorage = SteamRemoteStorage();
	if ( pRemoteStorage == NULL )
		return;

	SteamAPICall_t hCall = pRemoteStorage->EnumerateUserPublishedFiles( 0 );
	if ( hCall != k_uAPICallInvalid )
	{
		m_callbackEnumeratePublishedFiles.Set( hCall, this, &CPublishedFileBrowserDialog::OnEnumeratePublishedFiles );
	}
	else
	{
		Error( "Unable to retrieve your published files!" );
	}

	m_pStatusBox = new MessageBox( "", "Retrieving files from Steam Cloud, please wait...", this );
	m_pStatusBox->SetOKButtonVisible( false );
	m_pStatusBox->MoveToCenterOfScreen();
	m_pStatusBox->MoveToFront();
	m_pStatusBox->DoModal();

	m_lQueryStartTime = system()->GetTimeMillis();
	m_lQueryTimeout = 15000;
}

//-----------------------------------------------------------------------------
// Purpose: Receive list of published file IDs and start fetching their details
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnEnumeratePublishedFiles( RemoteStorageEnumerateUserPublishedFilesResult_t *pResult, bool bIOFailure )
{
	if ( bIOFailure || pResult->m_eResult != k_EResultOK )
	{
		Warning( "Unable to enumerate user's subscribed puzzles!\n" );
		return;
	}

	m_vecPendingFileIDs.Purge();
	m_mapFileDetails.Purge();
	SetDefLessFunc( m_mapFileDetails );

	for ( int i = 0; i < pResult->m_nResultsReturned; ++i )
	{
		m_vecPendingFileIDs.AddToTail( pResult->m_rgPublishedFileId[i] );
	}

	m_nTotalFilesToQuery = m_vecPendingFileIDs.Count();
	m_bQueryError = false;

	QueryNextFile();
}

//-----------------------------------------------------------------------------
// Purpose: Fetch details for the next queued published file ID
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::QueryNextFile()
{
	if ( system()->GetTimeMillis() - m_lQueryStartTime > m_lQueryTimeout )
	{
		m_vecPendingFileIDs.Purge();
		return;
	}

	if ( m_vecPendingFileIDs.Count() > 0 )
	{
		m_lQueryTimeout += 5000;
		m_nCurrentFileID = m_vecPendingFileIDs[0];
		m_vecPendingFileIDs.Remove( 0 );

		SteamAPICall_t hCall = SteamRemoteStorage()->GetPublishedFileDetails( m_nCurrentFileID, 0 );
		if ( hCall != k_uAPICallInvalid )
		{
			m_callbackGetPublishedFileDetails.Set( hCall, this, &CPublishedFileBrowserDialog::OnGetPublishedFileDetails );

			if ( m_pStatusBox != NULL )
			{
				CUtlString strStatus;
				strStatus.Format( "Downloading (%d of %d)", m_nTotalFilesToQuery - m_vecPendingFileIDs.Count(), m_nTotalFilesToQuery );
				m_pStatusBox->SetTitle( strStatus.String(), true );
			}
		}
	}
	else
	{
		if ( m_pStatusBox != NULL )
		{
			m_pStatusBox->CloseModal();
			m_pStatusBox = NULL;
		}

		if ( m_bQueryError )
		{
			MessageBox *pError = new MessageBox( "Error", "An error occurred while retrieving file information.\nSome files will not be shown!", this );
			pError->DoModal();
		}
		else if ( m_bAutoPublish )
		{
			AutoPublish();
		}

		DevMsg( "Completed query in %f seconds\n", (float)( system()->GetTimeMillis() - m_lQueryStartTime ) * 0.001f );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Receive details for a published file and populate the ListPanel
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnGetPublishedFileDetails( RemoteStorageGetPublishedFileDetailsResult_t *pResult, bool bIOFailure )
{
	if ( bIOFailure || pResult->m_eResult != k_EResultOK )
	{
		Msg( "Failed to retrieve file details for published file!\n" );
		m_bQueryError = true;
		QueryNextFile();
		return;
	}

	m_mapFileDetails.Insert( pResult->m_nPublishedFileId, *pResult );

	KeyValues *pItem = new KeyValues( "file" );
	pItem->SetString( "file", pResult->m_pchFileName );
	pItem->SetString( "title", pResult->m_rgchTitle );
	pItem->SetUint64( "publishedfileid", pResult->m_nPublishedFileId );
	pItem->SetString( "desc", pResult->m_rgchDescription );

	CUtlString strUpdated;
	CRTime timeUpdated( pResult->m_rtimeUpdated );
	strUpdated.Format( "%02d/%02d/%d", timeUpdated.GetMonth() + 1, timeUpdated.GetDayOfMonth(), timeUpdated.GetYear() );
	pItem->SetString( "updated", strUpdated.String() );

	m_pPublishedFileList->AddItem( pItem, 0, true, false );

	QueryNextFile();
}

//-----------------------------------------------------------------------------
// Purpose: Remove a published file from both the ListPanel and details map
//-----------------------------------------------------------------------------
bool CPublishedFileBrowserDialog::RemovePublishedFile( PublishedFileId_t nFileID )
{
	unsigned short nIndex = m_mapFileDetails.Find( nFileID );
	if ( nIndex == m_mapFileDetails.InvalidIndex() )
		return false;

	for ( int i = 0; i < m_pPublishedFileList->GetItemCount(); ++i )
	{
		ListPanelItem *pItemData = m_pPublishedFileList->GetItemData( i );
		if ( pItemData != NULL && pItemData->kv->GetUint64( "publishedfileid" ) == nFileID )
		{
			m_pPublishedFileList->RemoveItem( i );
			break;
		}
	}

	m_mapFileDetails.Remove( nFileID );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Steam callback when DeletePublishedFile completes
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnDeletePublishedFile( RemoteStorageDeletePublishedFileResult_t *pResult, bool bIOFailure )
{
	(void)bIOFailure;
	RemovePublishedFile( pResult->m_nPublishedFileId );
}

//-----------------------------------------------------------------------------
// Purpose: Match auto-publish map against existing published items or create new
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::AutoPublish()
{
	if ( m_strAutoMap.Length() != 0 )
	{
		for ( int i = 0; i < m_pPublishedFileList->GetItemCount(); ++i )
		{
			KeyValues *pItem = m_pPublishedFileList->GetItem( i );
			if ( pItem != NULL )
			{
				const char *lpszFile = pItem->GetString( "file" );
				if ( lpszFile != NULL && lpszFile[0] != '\0' )
				{
					if ( V_stricmp( V_UnqualifiedFileName( lpszFile ), V_UnqualifiedFileName( m_strAutoMap.String() ) ) == 0 )
					{
						EditFile( i );
						return;
					}
				}
			}
		}
	}

	AddFile();
}

//-----------------------------------------------------------------------------
// Purpose: Open publish dialog for a new map
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::AddFile()
{
	CFilePublishDialog *pDialog = new CFilePublishDialog( this, "PublishFileDialog", NULL );
	pDialog->AddActionSignalTarget( this );
	pDialog->DoModal();
	pDialog->SetAutoPublish( m_strAutoMap, m_strAutoPreview );
}

//-----------------------------------------------------------------------------
// Purpose: Open publish dialog to edit an existing published map
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::EditFile( int nItemID )
{
	KeyValues *pItem = m_pPublishedFileList->GetItem( nItemID );
	if ( pItem == NULL )
		return;

	PublishedFileId_t nFileID = pItem->GetUint64( "publishedfileid" );
	unsigned short nIndex = m_mapFileDetails.Find( nFileID );
	if ( nIndex == m_mapFileDetails.InvalidIndex() )
		return;

	PublishedFileDetails_t details;
	details.publishedFileDetails = m_mapFileDetails.Element( nIndex );
	details.lpszFilename = pItem->GetString( "file" );

	CFilePublishDialog *pDialog = new CFilePublishDialog( this, "PublishFileDialog", &details );
	pDialog->AddActionSignalTarget( this );
	pDialog->SetSizeable( false );
	pDialog->DoModal();

	if ( m_bAutoPublish )
	{
		pDialog->SetAutoPublish( m_strAutoMap, m_strAutoPreview );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Handle UI button commands
//-----------------------------------------------------------------------------
void CPublishedFileBrowserDialog::OnCommand( const char *command )
{
	if ( V_stricmp( command, "DeleteFile" ) == 0 )
	{
		if ( m_pPublishedFileList->GetSelectedItem( 0 ) >= 0 )
		{
			MessageBox *pConfirm = new MessageBox( "Delete File", "Are you sure you want to delete this file?", this );
			pConfirm->SetCancelButtonVisible( true );
			pConfirm->SetCommand( "DeleteFileConfirmed" );
			pConfirm->DoModal();
		}
	}
	else if ( V_stricmp( command, "DeleteFileConfirmed" ) == 0 )
	{
		int nSelected = m_pPublishedFileList->GetSelectedItem( 0 );
		if ( nSelected >= 0 )
		{
			KeyValues *pItem = m_pPublishedFileList->GetItem( nSelected );
			if ( pItem != NULL )
			{
				PublishedFileId_t nFileID = pItem->GetUint64( "publishedfileid" );
				SteamAPICall_t hCall = SteamRemoteStorage()->DeletePublishedFile( nFileID );
				if ( hCall != k_uAPICallInvalid )
				{
					m_callbackDeletePublishedFile.Set( hCall, this, &CPublishedFileBrowserDialog::OnDeletePublishedFile );
				}
				else
				{
					Error( "Unable to delete the file from Steam!" );
				}
			}
		}
	}
	else if ( V_stricmp( command, "EditFile" ) == 0 )
	{
		int nSelected = m_pPublishedFileList->GetSelectedItem( 0 );
		if ( nSelected >= 0 )
		{
			EditFile( nSelected );
		}
	}
	else if ( V_stricmp( command, "AddFile" ) == 0 )
	{
		AddFile();
	}
	else if ( V_stricmp( command, "Refresh" ) == 0 )
	{
		m_pPublishedFileList->RemoveAll();
		EnumeratePublishedFiles();
	}

	BaseClass::OnCommand( command );
}
