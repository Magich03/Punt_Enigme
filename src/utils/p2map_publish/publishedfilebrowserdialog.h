//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Browser dialog for managing the user's published Portal 2 maps
//
//======================================================================//

#ifndef PUBLISHEDFILEBROWSERDIALOG_H
#define PUBLISHEDFILEBROWSERDIALOG_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Frame.h>
#include <vgui_controls/ListPanel.h>
#include <vgui_controls/MessageBox.h>
#include "tier1/utlvector.h"
#include "tier1/utlmap.h"
#include "tier1/utlstring.h"
#include "steam/steam_api.h"

class CPublishedFileBrowserDialog : public vgui::Frame
{
	typedef vgui::Frame Frame;
	DECLARE_CLASS_SIMPLE( CPublishedFileBrowserDialog, Frame );

public:
	CPublishedFileBrowserDialog( vgui::Panel *parent, const char *name );
	virtual ~CPublishedFileBrowserDialog();

	void SetAutoPublish( CUtlString strMapFilename, CUtlString strPreviewFilename );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );
	virtual void OnClose();
	virtual void OnTick();

private:
	void EnumeratePublishedFiles();
	void QueryNextFile();
	void AutoPublish();
	void AddFile();
	void EditFile( int nItemID );
	bool RemovePublishedFile( PublishedFileId_t nFileID );

	void OnEnumeratePublishedFiles( RemoteStorageEnumerateUserPublishedFilesResult_t *pResult, bool bIOFailure );
	void OnGetPublishedFileDetails( RemoteStorageGetPublishedFileDetailsResult_t *pResult, bool bIOFailure );
	void OnDeletePublishedFile( RemoteStorageDeletePublishedFileResult_t *pResult, bool bIOFailure );

	vgui::ListPanel			*m_pPublishedFileList;
	vgui::MessageBox		*m_pStatusBox;

	CCallResult<CPublishedFileBrowserDialog, RemoteStorageEnumerateUserPublishedFilesResult_t>	m_callbackEnumeratePublishedFiles;
	CCallResult<CPublishedFileBrowserDialog, RemoteStorageGetPublishedFileDetailsResult_t>		m_callbackGetPublishedFileDetails;
	CCallResult<CPublishedFileBrowserDialog, RemoteStorageDownloadUGCResult_t>					m_callbackDownloadUGC;
	CCallResult<CPublishedFileBrowserDialog, RemoteStorageDeletePublishedFileResult_t>			m_callbackDeletePublishedFile;

	int														m_nTotalFilesToQuery;
	CUtlVector<PublishedFileId_t>							m_vecPendingFileIDs;
	PublishedFileId_t										m_nCurrentFileID;
	CUtlMap<PublishedFileId_t, RemoteStorageGetPublishedFileDetailsResult_t>	m_mapFileDetails;

	long					m_lQueryStartTime;
	long					m_lQueryTimeout;
	bool					m_bQueryError;
	bool					m_bAutoPublish;
	CUtlString				m_strAutoMap;
	CUtlString				m_strAutoPreview;

protected:
	MESSAGE_FUNC_CHARPTR( OnItemSelected, "ItemSelected", pPanelName );
	MESSAGE_FUNC_INT( OnChangedFile, "ChangedFile", nPublishedFileID );
	MESSAGE_FUNC( OnChildClosed, "ChildClosed" );
};

extern CPublishedFileBrowserDialog *g_pPublishedFileBrowserDialog;

#endif // PUBLISHEDFILEBROWSERDIALOG_H
