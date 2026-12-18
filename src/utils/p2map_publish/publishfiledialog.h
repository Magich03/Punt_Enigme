//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Dialog for publishing and updating Portal 2 maps on Steam Workshop
//
//======================================================================//

#ifndef PUBLISHFILEDIALOG_H
#define PUBLISHFILEDIALOG_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Frame.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/MessageBox.h>
#include <vgui_controls/TextEntry.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/CheckButton.h>
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"
#include "steam/steam_api.h"
#include "ugc_utils.h"

//-----------------------------------------------------------------------------
// Purpose: Details passed into CFilePublishDialog when editing an existing item
//-----------------------------------------------------------------------------
struct PublishedFileDetails_t
{
	RemoteStorageGetPublishedFileDetailsResult_t publishedFileDetails;
	const char *lpszFilename;
};

//-----------------------------------------------------------------------------
// Purpose: Image panel backed by a procedural VGUI texture from RGBA data
//-----------------------------------------------------------------------------
class CJPGImagePanel : public vgui::ImagePanel
{
	DECLARE_CLASS_SIMPLE( CJPGImagePanel, vgui::ImagePanel );

public:
	CJPGImagePanel( vgui::Panel *parent, const char *name );
	virtual ~CJPGImagePanel();

	void SetImage( const unsigned char *pRGBAData, int nWidth, int nHeight );
	virtual void PaintBackground();

private:
	int m_nTextureID;
};

//-----------------------------------------------------------------------------
// Purpose: Modal dialog to publish a new map or update an existing Workshop map
//-----------------------------------------------------------------------------
class CFilePublishDialog : public vgui::Frame
{
	typedef vgui::Frame Frame;
	DECLARE_CLASS_SIMPLE( CFilePublishDialog, Frame );

public:
	CFilePublishDialog( vgui::Panel *parent, const char *name, PublishedFileDetails_t *pFileDetails );
	virtual ~CFilePublishDialog();

	void SetAutoPublish( CUtlString strMapFilename, CUtlString strPreviewFilename );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );
	virtual void OnClose();
	virtual void OnTick();

	// Overridable publishing configuration hooks (vtable slots 251-259)
	virtual bool ParseFile( const char *lpszFilename );
	virtual AppId_t GetTargetAppID() { return 620; }
	virtual unsigned int GetPreviewHeight() { return 312; }
	virtual unsigned int GetPreviewWidth() { return 555; }
	virtual bool IsMicrotransaction() { return false; }
	virtual const char *GetPreviewFileFilter() { return "*.jpg, *.png, *.bmp, *.tga"; }
	virtual const char *GetPreviewFileFilterName() { return "JPEG Files (*.jpg); PNG files (*.png); Bitmap files (*.bmp); TGA files (*.tga)"; }
	virtual const char *GetSourceFileFilter() { return "*.bsp"; }
	virtual const char *GetSourceFileFilterName() { return "BSP Files (*.bsp)"; }

private:
	enum BrowseType_t
	{
		BROWSE_NONE = 0,
		BROWSE_MAP = 1,
		BROWSE_PREVIEW = 2
	};

	enum DirtyFlags_t
	{
		PF_DIRTY_FILE		= ( 1 << 2 ),	// 0x04
		PF_DIRTY_PREVIEW	= ( 1 << 3 )	// 0x08
	};

	void ShowErrorBox( const char *lpszError );
	void ShowStatusBox( const char *lpszStatus );
	void DownloadPreview();
	void PopulateFields();
	void UpdatePublishButtonState();
	bool ResizePreviewImage( const unsigned char *pRGBAData, int nDataSize, unsigned int nWidth, unsigned int nHeight );
	void SetPreviewFile( const char *lpszFilename );
	void SetMapFile( const char *lpszFilename );
	bool SavePreviewFile( const char *lpszFilename );
	bool UploadFileToSteamCloud( const char *lpszFilename );
	bool PublishFile( const char *lpszSourceFile, const char *lpszPreviewFile );
	void UpdatePublishedFile();

	void OnPublishFile( RemoteStoragePublishFileResult_t *pResult, bool bIOFailure );
	void OnUpdatePublishedFile( RemoteStorageUpdatePublishedFileResult_t *pResult, bool bIOFailure );

	CUtlVector<const char *>	m_vecTags;
	int							m_nBrowseType;
	CUtlString					m_strAutoMap;
	CUtlString					m_strAutoPreview;
	bool						m_bValidMap;
	bool						m_bValidPreview;
	bool						m_bAutoPublish;
	CJPGImagePanel				*m_pPreviewImage;
	unsigned char				*m_pPreviewData;

	PublishedFileDetails_t		m_FileDetails;

	uint32						m_nDirtyFlags;
	vgui::MessageBox			*m_pStatusBox;
	vgui::TextEntry				*m_pFileTitle;
	vgui::TextEntry				*m_pFileDesc;
	vgui::TextEntry				*m_pSourceFile;
	vgui::Button				*m_pButtonPublish;
	vgui::CheckButton			*m_pCheckboxWorkshop;

	CCallResult<CFilePublishDialog, RemoteStoragePublishFileResult_t>			m_callbackPublishFile;
	CCallResult<CFilePublishDialog, RemoteStorageUpdatePublishedFileResult_t>	m_callbackUpdatePublishedFile;

	CUGCFileRequest				m_UGCPreviewRequest;
	bool						m_bDownloadingPreview;
	bool						m_bNewFile;

protected:
	MESSAGE_FUNC_CHARPTR( OnFileSelected, "FileSelected", fullpath );
};

#endif // PUBLISHFILEDIALOG_H
