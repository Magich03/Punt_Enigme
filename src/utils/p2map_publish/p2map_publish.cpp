//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Portal 2 Map Publishing Tool (Steam Workshop uploader)
//
//======================================================================//

#ifdef _WIN32
#include <windows.h>
#endif

#include "appframework/tier3app.h"
#include "inputsystem/iinputsystem.h"
#include "vgui/IVGui.h"
#include "vgui/ISurface.h"
#include "vgui/IScheme.h"
#include "vgui/ILocalize.h"
#include "vgui_controls/Panel.h"
#include "filesystem.h"
#include "filesystem_init.h"
#include "tier0/icommandline.h"
#include "tier1/utlstring.h"
#include "steam/steam_api.h"
#include "cmdlib.h"

#include "publishfiledialog.h"
#include "publishedfilebrowserdialog.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CUtlString g_strMapFilename;
CUtlString g_strPreviewFilename;

CFilePublishDialog *g_pPublishDialog = NULL;
CPublishedFileBrowserDialog *g_pBrowserDialog = NULL;

//-----------------------------------------------------------------------------
// Purpose: Root embedded VGUI panel hosting the published file browser dialog
//-----------------------------------------------------------------------------
class CAppPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CAppPanel, vgui::Panel );

public:
	CAppPanel( vgui::Panel *parent, const char *name ) :
		BaseClass( parent, name )
	{
	}

protected:
	MESSAGE_FUNC( OnChildClosed, "ChildClosed" );
};

void CAppPanel::OnChildClosed()
{
	if ( g_pPublishedFileBrowserDialog == NULL )
	{
		vgui::ivgui()->Stop();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Application object for Portal 2 Map Publish tool
//-----------------------------------------------------------------------------
class CP2MapPublishApp : public CVguiSteamApp
{
	DECLARE_CLASS_SIMPLE( CP2MapPublishApp, CVguiSteamApp );

public:
	virtual bool Create();
	virtual bool PreInit();
	virtual int Main();

private:
	bool InitVGUI();
};

DEFINE_WINDOWED_STEAM_APPLICATION_OBJECT( CP2MapPublishApp );

//-----------------------------------------------------------------------------
// Purpose: Register required Source app systems
//-----------------------------------------------------------------------------
bool CP2MapPublishApp::Create()
{
	AppSystemInfo_t appSystems[] =
	{
		{ "inputsystem.dll",	INPUTSYSTEM_INTERFACE_VERSION },
		{ "vgui2.dll",			VGUI_IVGUI_INTERFACE_VERSION },
		{ "", "" }
	};

	return AddSystems( appSystems );
}

//-----------------------------------------------------------------------------
// Purpose: Initialize Tier3, VGUI, Steam API, and filesystem search paths
//-----------------------------------------------------------------------------
bool CP2MapPublishApp::PreInit()
{
	if ( !BaseClass::PreInit() )
		return false;

	if ( !g_pFullFileSystem )
	{
		MessageBoxA( NULL, "Application is missing a required interface!", "Error", MB_OK );
		Warning( "P2Map_Publish is missing a required interface!\n" );
		return false;
	}

#ifdef VERSION_SAFE_STEAM_API_INTERFACES
	if ( !SteamAPI_InitSafe() || !SteamRemoteStorage() || !SteamUtils() )
#else
	if ( !SteamAPI_Init() )
#endif
	{
		MessageBoxA( NULL, "Steam must be running for this application to function!", "Error", MB_OK );
		return false;
	}

	FileSystem_UseVProjectBinDir( false );
	g_pFullFileSystem->AddSearchPath( "", "LOCAL" );
	g_pFullFileSystem->AddSearchPath( "../platform", "PLATFORM" );
	g_pFullFileSystem->AddSearchPath( "../portal2", "MOD" );
	g_pFullFileSystem->AddSearchPath( "p2map_publish", "MOD" );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Create top-level VGUI hierarchy, load scheme/localization, open UI
//-----------------------------------------------------------------------------
bool CP2MapPublishApp::InitVGUI()
{
	vgui::ivgui()->SetSleep( false );

	CAppPanel *pTopPanel = new CAppPanel( NULL, "TopPanel" );
	pTopPanel->SetVisible( true );

	vgui::surface()->SetEmbeddedPanel( pTopPanel->GetVPanel() );

	vgui::scheme()->LoadSchemeFromFile( "p2map_publish_scheme.res", "p2map_publish_scheme" );

	g_pVGuiLocalize->AddFile( "resource/platform_%language%.txt" );
	g_pVGuiLocalize->AddFile( "resource/vgui_%language%.txt" );
	g_pVGuiLocalize->AddFile( "p2map_publish_english.txt" );

	vgui::ivgui()->Start();

	g_pBrowserDialog = new CPublishedFileBrowserDialog( pTopPanel, "PublishedFileBrowserDialog" );
	g_pBrowserDialog->MoveToCenterOfScreen();
	g_pBrowserDialog->Activate();
	g_pBrowserDialog->SetSizeable( false );
	g_pBrowserDialog->SetMenuButtonVisible( false );

	if ( g_strMapFilename.Length() != 0 || g_strPreviewFilename.Length() != 0 )
	{
		g_pBrowserDialog->SetAutoPublish( g_strMapFilename, g_strPreviewFilename );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Application entry point
//-----------------------------------------------------------------------------
int CP2MapPublishApp::Main()
{
	g_strMapFilename = CommandLine()->ParmValue( "-map" );
	g_strPreviewFilename = CommandLine()->ParmValue( "-preview" );

	g_pFileSystem = g_pFullFileSystem;

	if ( !InitVGUI() )
		return 0;

	while ( vgui::ivgui()->IsRunning() )
	{
		Sleep( 10 );
		SteamAPI_RunCallbacks();
		vgui::ivgui()->RunFrame();
	}

	if ( g_pPublishDialog != NULL )
	{
		delete g_pPublishDialog;
	}

	if ( g_pBrowserDialog != NULL )
	{
		delete g_pBrowserDialog;
	}

	SteamAPI_Shutdown();
	return 1;
}
