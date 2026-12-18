//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Standalone UGC file request utilities for p2map_publish
//
//======================================================================//

#ifndef UGC_UTILS_H
#define UGC_UTILS_H

#ifdef _WIN32
#pragma once
#endif

#include "steam/steam_api.h"
#include "filesystem.h"
#include "utlbuffer.h"

#ifdef VERSION_SAFE_STEAM_API_INTERFACES
inline ISteamRemoteStorage *SteamRemoteStorage()
{
	if ( !SteamClient() )
		return NULL;
	return SteamClient()->GetISteamRemoteStorage( SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), STEAMREMOTESTORAGE_INTERFACE_VERSION );
}

inline ISteamUtils *SteamUtils()
{
	if ( !SteamClient() )
		return NULL;
	return SteamClient()->GetISteamUtils( SteamAPI_GetHSteamPipe(), STEAMUTILS_INTERFACE_VERSION );
}
#endif

enum UGCFileRequestStatus_t
{
	UGCFILEREQUEST_INVALID = -2,		// This was an invalid request for some reason
	UGCFILEREQUEST_ERROR = -1,			// An error occurred while processing the file operation
	UGCFILEREQUEST_READY,				// File request is ready to do work
	UGCFILEREQUEST_DOWNLOADING,			// Currently downloading a file
	UGCFILEREQUEST_DOWNLOAD_WRITING,	// Async write of the downloaded file to the disc
	UGCFILEREQUEST_UPLOADING,			// Currently uploading a file
	UGCFILEREQUEST_FINISHED				// Operation complete, no work waiting
};

class CUGCFileRequest
{
public:
	CUGCFileRequest( void );
	~CUGCFileRequest( void );

	UGCFileRequestStatus_t StartDownload( UGCHandle_t hFileHandle, const char *lpszTargetDirectory = NULL, const char *lpszTargetFilename = NULL, uint32 timeUpdated = 0, bool bForceUpdate = false );
	UGCFileRequestStatus_t StartUpload( CUtlBuffer &buffer, const char *lpszFilename );
	UGCFileRequestStatus_t Update( void );
	UGCFileRequestStatus_t GetStatus( void ) const { return m_UGCStatus; }

	const char *GetLastError( void ) const { return m_szErrorText; }
	UGCHandle_t GetCloudHandle( void ) const { return m_hCloudID; }

	void GetLocalFileName( char *pDest, size_t strSize ) const;
	const char *GetFileName( void ) const;

private:
	void MarkCompleteAndFree( void );
	bool CheckLocalFileExists( const char *lpszTargetDirectory, const char *lpszTargetFilename, uint32 timeUpdated );
	UGCFileRequestStatus_t ThrowError( const char *lpszDesc );

	void Steam_OnUGCDownload( RemoteStorageDownloadUGCResult_t *pResult, bool bError );
	CCallResult<CUGCFileRequest, RemoteStorageDownloadUGCResult_t> m_callbackUGCDownload;

	void Steam_OnFileShare( RemoteStorageFileShareResult_t *pResult, bool bError );
	CCallResult<CUGCFileRequest, RemoteStorageFileShareResult_t> m_callbackFileShare;

	char					m_szTargetDirectory[MAX_PATH];
	char					m_szTargetFilename[MAX_PATH];
	char					m_szFileName[MAX_PATH];

	SteamAPICall_t			m_hSteamAPICall;
	CUtlBuffer				m_bufContents;
	UGCHandle_t				m_hCloudID;
	FSAsyncControl_t		m_AsyncControl;

	UGCFileRequestStatus_t	m_UGCStatus;
	char					m_szErrorText[512];
};

#endif // UGC_UTILS_H
