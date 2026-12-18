#include <RmlUi/Core.h>
#include <algorithm>
#include <iterator>
#include <time.h>

#include "cbase.h"
#include "punt_rml_menus.h"
#include "rmlui/rmlui_panel.h"
#include "vgui_controls/Panel.h"
#include "vgui/ILocalize.h"
#include "vgui/ISurface.h"
#include "inputsystem/iinputsystem.h"
#include "igameuifuncs.h"
#include "modes.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystem_config.h"
#include "filesystem.h"
#include "tier1/fmtstr.h"
#include "tier1/KeyValues.h"

#include "tier0/memdbgon.h"

extern IGameUIFuncs *gameuifuncs;
bool PuntCinema_UpdateMenu( bool visible );
void PuntCinema_DrawMenu( int width, int height );

int SaveReadNameAndComment( FileHandle_t f, char *name, char *comment );

static ConVar punt_menu_document( "punt_menu_document", "menu.rml", 0, "RmlUi document of the PUNT main and pause menu." );
static ConVar punt_menu_data( "punt_menu_data", "stargazer/menu_data.txt", 0, "Chapters, key bindings, options and dialog text of the PUNT RmlUi menu." );

struct PuntMenuMap_t
{
	Rml::String map;
	Rml::String label;
	Rml::String preview;
};

struct PuntMenuChapter_t
{
	Rml::String title;
	Rml::Vector< PuntMenuMap_t > maps;
};

struct PuntMenuSave_t
{
	Rml::String name;
	Rml::String title;
	Rml::String comment;
	Rml::String time;
	Rml::String kind;
	long stamp;
};

struct PuntMenuBinding_t
{
	Rml::String label;
	Rml::String command;
	Rml::String key;
};

struct PuntMenuChoice_t
{
	Rml::String name;
	Rml::String convar;
	bool video;
	Rml::Vector< Rml::String > labels;
	Rml::Vector< int > values;
	int pending;
};

struct PuntMenuSlider_t
{
	Rml::String name;
	Rml::String convar;
};

struct PuntMenuMapEntry_t
{
	Rml::String chapter;
	Rml::String map;
	Rml::String label;
};

enum PuntMenuAction_t
{
	PUNT_ACTION_NONE,
	PUNT_ACTION_COMMAND,
	PUNT_ACTION_RESTART,
	PUNT_ACTION_OVERWRITE_SAVE,
	PUNT_ACTION_DELETE_SAVE,
	PUNT_ACTION_RESET_KEYS,
	PUNT_ACTION_CALLBACK,
};

class CPuntMenuPanel;

class CPuntMenu
{
public:
	CPuntMenu();

	void Create( vgui::Panel *pParent );
	void Shutdown();
	void Update( vgui::Panel *pParent, bool bUIVisible, bool bLevelLoading, bool bConnected, bool bBackgroundLevel );
	bool HasMenu() const;
	bool WantsEscape() const;
	void SetLoadingProgress( float flProgress );
	void BeginLoading( const char *pszLevel );
	bool ShowMessage( const char *pszTitle, const char *pszText, const wchar_t *pwszText, bool bCancel, PuntMenuCallback_t pfnOk, PuntMenuCallback_t pfnCancel );

	bool HandleShortcut( vgui::KeyCode code )
	{
		if ( m_bVisible && !m_bConfirm && m_Page == "chapters" && m_nMissionPages > 1 )
		{
			if ( code == KEY_PAGEUP || code == KEY_XBUTTON_LEFT_SHOULDER ) { SetMissionPage( m_nMissionPage - 1 ); return true; }
			if ( code == KEY_PAGEDOWN || code == KEY_XBUTTON_RIGHT_SHOULDER ) { SetMissionPage( m_nMissionPage + 1 ); return true; }
		}
		if ( !m_bVisible || m_bConfirm || ( m_Page != "main" && m_Page != "pause" ) )
			return false;
		switch ( code )
		{
		case KEY_F2: Go( "chapters" ); break;
		case KEY_F3: Go( "options" ); break;
		case KEY_F4: Go( "load" ); break;
		default: return false;
		}
		return true;
	}

	bool IsCapturing() const { return m_nCapture >= 0; }
	void Go( const Rml::String &page );
	void SetTab( const Rml::String &tab );
	void PrintState();
	void CaptureButton( ButtonCode_t code );
	void Back();

private:
	void BuildModel( Rml::Context *pContext );
	void LoadData();
	void CheckDataFile();
	Rml::String Text( const char *pszId ) const;
	const PuntMenuMapEntry_t *FindMap( const char *pszMap ) const;
	PuntMenuChoice_t *FindChoice( const Rml::String &name );
	void Dirty();
	void Reset();
	void Refresh( const Rml::String &page );

	void Confirm( const Rml::String &title, const Rml::String &text, const Rml::String &ok, PuntMenuAction_t action, const Rml::String &argument );
	void ConfirmAccept();
	void ConfirmCancel();

	void ScanSaves();
	void DeleteSave( const Rml::String &name );
	void SaveGame( const Rml::String &name );
	Rml::String MapTitle( const char *pszMap ) const;

public:
private:

	int ChoiceIndexFromConVar( const PuntMenuChoice_t &choice ) const;
	Rml::String ChoiceLabel( const PuntMenuChoice_t &choice ) const;
	void Cycle( const Rml::String &name, int nDir );
	void LoadVideo();
	void BuildModes();
	void ApplyVideo();
	void WriteConfig();

	void RefreshBindings();
	void UnbindCommand( const char *pszCommand );
	void ResetBindings();

	void BuildChapters();
	void SelectChapter( int nIndex );
	void SelectMission( int nIndex );
	void SetMissionPage( int page );
	const PuntMenuMap_t *GetSelectedMission() const;
	void StartMap( const Rml::String &map );

	CPuntMenuPanel *m_pMenu;
	CRmlUiPanel *m_pLoadingScreen;
	Rml::DataModelHandle m_Handle;
	Rml::String m_LoadingLevel;
	Rml::String m_MenuDocument;

	void ShowLoadingScreen();
	void UpdateDocument();
	void ApplyLoadingLevel();

	Rml::String m_Page;
	Rml::String m_Tab;
	Rml::Vector< Rml::String > m_Stack;
	bool m_bMenuVideo = false;
	bool m_bInGame;
	bool m_bVisible;

	Rml::Vector< PuntMenuChapter_t > m_Chapters;
	Rml::Vector< PuntMenuMap_t > m_ChapterMissions;
	int m_nChapterIndex;
	int m_nMissionIndex;
	int m_nExtraChapter = -1;
	int m_nMissionPage = 0;
	int m_nMissionPages = 0;
	Rml::String m_ExtraTitle;
	Rml::Vector< PuntMenuSave_t > m_Saves;
	int m_nSelectedSave;
	bool m_bHasSaves;
	Rml::String m_ContinueLabel;
	Rml::String m_SaveStatus;
	bool m_bEscapeDown;
	bool m_bEscapeHeld;

	Rml::Vector< PuntMenuBinding_t > m_Bindings;
	int m_nCapture;

	bool m_bConfirm;
	bool m_bConfirmCancel;
	Rml::String m_ConfirmTitle;
	Rml::String m_ConfirmText;
	Rml::String m_ConfirmOk;
	PuntMenuAction_t m_ConfirmAction;
	Rml::String m_ConfirmArgument;
	PuntMenuCallback_t m_pfnConfirmOk;
	PuntMenuCallback_t m_pfnConfirmCancel;

	Rml::Vector< PuntMenuChoice_t > m_Choices;
	Rml::Vector< PuntMenuSlider_t > m_Sliders;
	Rml::Vector< PuntMenuMapEntry_t > m_Maps;
	Rml::Vector< PuntMenuBinding_t > m_DataBindings;
	KeyValues *m_pText;
	Rml::String m_NewGameMap;
	long m_nDataTime;
	float m_flDataCheckTime;
	Rml::Vector< vmode_t > m_Modes;
	int m_nResIndex;
	int m_nDisplayMode;
	bool m_bVideoDirty;
	bool m_bSettingsChanged;
};

static CPuntMenu s_PuntMenu;

class CPuntMenuPanel : public CRmlUiPanel
{
	DECLARE_CLASS_SIMPLE( CPuntMenuPanel, CRmlUiPanel );

public:
	CPuntMenuPanel( vgui::Panel *pParent ) : BaseClass( pParent, "PuntMenu", true ) {}

	void Paint() override
	{
		PuntCinema_DrawMenu( GetWide(), GetTall() );
		BaseClass::Paint();
	}

	virtual void OnKeyCodePressed( vgui::KeyCode code )
	{
		if ( code == KEY_ESCAPE || code == KEY_XBUTTON_B )
			return;
		if ( s_PuntMenu.IsCapturing() )
		{
			s_PuntMenu.CaptureButton( code );
			return;
		}
		if ( s_PuntMenu.HandleShortcut( code ) )
			return;

		switch ( code )
		{
		case KEY_XBUTTON_UP: code = KEY_UP; break;
		case KEY_XBUTTON_DOWN: code = KEY_DOWN; break;
		case KEY_XBUTTON_LEFT: code = KEY_LEFT; break;
		case KEY_XBUTTON_RIGHT: code = KEY_RIGHT; break;
		case KEY_XBUTTON_A: code = KEY_ENTER; break;
		}

		// Start keyboard navigation at the first available action.
		if ( GetDocument() && ( code == KEY_DOWN || code == KEY_UP || code == KEY_ENTER ) )
		{
			Rml::Element *pFocus = GetContext()->GetFocusElement();
			if ( !pFocus || pFocus == GetDocument() )
			{
				if ( Rml::Element *pFirst = GetDocument()->FindNextTabElement( GetDocument(), code != KEY_UP ) )
				{
					pFirst->Focus( true );
					if ( code != KEY_ENTER )
						return;
				}
			}
		}
		BaseClass::OnKeyCodePressed( code );
	}

	virtual void OnMousePressed( vgui::MouseCode code )
	{
		if ( s_PuntMenu.IsCapturing() )
		{
			s_PuntMenu.CaptureButton( code );
			return;
		}
		BaseClass::OnMousePressed( code );
	}

	virtual void OnMouseWheeled( int delta )
	{
		if ( s_PuntMenu.IsCapturing() )
		{
			s_PuntMenu.CaptureButton( delta > 0 ? MOUSE_WHEEL_UP : MOUSE_WHEEL_DOWN );
			return;
		}
		BaseClass::OnMouseWheeled( delta );
	}
};

static Rml::String PuntMenu_Localize( const char *pszText )
{
	if ( !pszText )
		return Rml::String();
	if ( pszText[0] == '#' && g_pVGuiLocalize )
	{
		const wchar_t *pwsz = g_pVGuiLocalize->Find( pszText );
		if ( pwsz )
		{
			char szUTF8[1024];
			V_UnicodeToUTF8( pwsz, szUTF8, sizeof( szUTF8 ) );
			return Rml::String( szUTF8 );
		}
	}
	return Rml::String( pszText );
}

static Rml::String PuntMenu_KeyLabel( const char *pszKey )
{
	if ( !pszKey || !pszKey[0] )
		return Rml::String( "-" );
	Rml::String label( pszKey );
	for ( size_t i = 0; i < label.size(); ++i )
		label[i] = ( char )toupper( ( unsigned char )label[i] );
	return label;
}

CPuntMenu::CPuntMenu() :
	m_pMenu( NULL ),
	m_pLoadingScreen( NULL ),
	m_bInGame( false ),
	m_bVisible( false ),
	m_nChapterIndex( -1 ),
	m_nMissionIndex( -1 ),
	m_nSelectedSave( -1 ),
	m_bHasSaves( false ),
	m_bEscapeDown( false ),
	m_bEscapeHeld( false ),
	m_nCapture( -1 ),
	m_bConfirm( false ),
	m_bConfirmCancel( true ),
	m_ConfirmAction( PUNT_ACTION_NONE ),
	m_pfnConfirmOk( NULL ),
	m_pfnConfirmCancel( NULL ),
	m_nResIndex( 0 ),
	m_nDisplayMode( 0 ),
	m_bVideoDirty( false ),
	m_bSettingsChanged( false ),
	m_pText( NULL ),
	m_nDataTime( 0 ),
	m_flDataCheckTime( 0.0f )
{
	m_Page = "main";
	m_Tab = "video";
}

void CPuntMenu::LoadData()
{
	const char *pszFile = punt_menu_data.GetString();
	m_nDataTime = g_pFullFileSystem->GetFileTime( pszFile, "GAME" );
	KeyValues *pData = new KeyValues( "menu_data" );
	if ( !pData->LoadFromFile( g_pFullFileSystem, pszFile, "GAME" ) )
	{
		Warning( "PUNT menu: cannot read %s\n", pszFile );
		pData->deleteThis();
		return;
	}

	m_NewGameMap = pData->GetString( "new_game" );

	m_Maps.clear();
	if ( KeyValues *pChapters = pData->FindKey( "chapters" ) )
	{
		for ( KeyValues *pChapter = pChapters->GetFirstTrueSubKey(); pChapter; pChapter = pChapter->GetNextTrueSubKey() )
		{
			const char *pszTitle = pChapter->GetString( "title" );
			for ( KeyValues *pMap = pChapter->GetFirstValue(); pMap; pMap = pMap->GetNextValue() )
			{
				if ( !V_stricmp( pMap->GetName(), "title" ) )
					continue;
				PuntMenuMapEntry_t entry;
				entry.chapter = pszTitle;
				char szMap[MAX_PATH];
				V_strncpy( szMap, pMap->GetName(), sizeof( szMap ) );
				V_strlower( szMap );
				entry.map = szMap;
				entry.label = pMap->GetString();
				m_Maps.push_back( entry );
			}
		}
	}

	Rml::Vector< Rml::String > extraMaps;
	FileFindHandle_t hFind;
	for ( const char *pszName = g_pFullFileSystem->FindFirstEx( "maps/*.bsp", "GAME", &hFind ); pszName; pszName = g_pFullFileSystem->FindNext( hFind ) )
	{
		if ( g_pFullFileSystem->FindIsDirectory( hFind ) )
			continue;
		char szMap[MAX_PATH];
		V_StripExtension( pszName, szMap, sizeof( szMap ) );
		V_strlower( szMap );
		Rml::String name( szMap );
		if ( name.empty() || name.find_first_not_of( "abcdefghijklmnopqrstuvwxyz0123456789_-" ) != Rml::String::npos || FindMap( szMap ) )
			continue;
		extraMaps.push_back( name );
	}
	g_pFullFileSystem->FindClose( hFind );
	std::sort( extraMaps.begin(), extraMaps.end() );
	extraMaps.erase( std::unique( extraMaps.begin(), extraMaps.end() ), extraMaps.end() );
	m_ExtraTitle = pData->GetString( "extra_maps_title", "Other maps" );
	for ( const Rml::String &name : extraMaps )
	{
		PuntMenuMapEntry_t entry;
		entry.chapter = m_ExtraTitle;
		entry.map = name;
		entry.label = name;
		m_Maps.push_back( entry );
	}

	m_DataBindings.clear();
	if ( KeyValues *pBindings = pData->FindKey( "bindings" ) )
	{
		for ( KeyValues *pBinding = pBindings->GetFirstValue(); pBinding; pBinding = pBinding->GetNextValue() )
		{
			PuntMenuBinding_t binding;
			binding.command = pBinding->GetName();
			binding.label = pBinding->GetString();
			m_DataBindings.push_back( binding );
		}
	}

	m_Sliders.clear();
	if ( KeyValues *pSliders = pData->FindKey( "sliders" ) )
	{
		for ( KeyValues *pSlider = pSliders->GetFirstValue(); pSlider; pSlider = pSlider->GetNextValue() )
		{
			PuntMenuSlider_t slider;
			char szName[128];
			V_strncpy( szName, pSlider->GetName(), sizeof( szName ) );
			V_strlower( szName );
			slider.name = szName;
			slider.convar = pSlider->GetString();
			m_Sliders.push_back( slider );
		}
	}

	m_Choices.clear();
	if ( KeyValues *pChoices = pData->FindKey( "choices" ) )
	{
		for ( KeyValues *pChoice = pChoices->GetFirstTrueSubKey(); pChoice; pChoice = pChoice->GetNextTrueSubKey() )
		{
			PuntMenuChoice_t choice;
			char szName[128];
			V_strncpy( szName, pChoice->GetName(), sizeof( szName ) );
			V_strlower( szName );
			choice.name = szName;
			choice.convar = pChoice->GetString( "convar" );
			choice.video = pChoice->GetBool( "video" );
			choice.pending = 0;
			if ( KeyValues *pValues = pChoice->FindKey( "values" ) )
			{
				for ( KeyValues *pValue = pValues->GetFirstValue(); pValue; pValue = pValue->GetNextValue() )
				{
					choice.values.push_back( atoi( pValue->GetName() ) );
					choice.labels.push_back( pValue->GetString() );
				}
			}
			if ( !choice.values.empty() )
				m_Choices.push_back( choice );
		}
	}

	if ( m_pText )
		m_pText->deleteThis();
	m_pText = pData->FindKey( "text" ) ? pData->FindKey( "text" )->MakeCopy() : NULL;
	pData->deleteThis();
}

void CPuntMenu::CheckDataFile()
{
	if ( gpGlobals->realtime < m_flDataCheckTime )
		return;
	m_flDataCheckTime = gpGlobals->realtime + 0.5f;
	static ConVarRef rmlui_autoreload( "rmlui_autoreload" );
	if ( rmlui_autoreload.IsValid() && !rmlui_autoreload.GetBool() )
		return;
	if ( g_pFullFileSystem->GetFileTime( punt_menu_data.GetString(), "GAME" ) == m_nDataTime )
		return;
	Msg( "PUNT menu: %s changed, reloading menu data\n", punt_menu_data.GetString() );
	LoadData();
	BuildChapters();
	m_Bindings = m_DataBindings;
	RefreshBindings();
	LoadVideo();
	Dirty();
}

Rml::String CPuntMenu::Text( const char *pszId ) const
{
	const char *pszText = m_pText ? m_pText->GetString( pszId, NULL ) : NULL;
	return Rml::String( pszText ? pszText : pszId );
}

const PuntMenuMapEntry_t *CPuntMenu::FindMap( const char *pszMap ) const
{
	for ( const PuntMenuMapEntry_t &entry : m_Maps )
	{
		if ( !V_stricmp( entry.map.c_str(), pszMap ) )
			return &entry;
	}
	return NULL;
}

PuntMenuChoice_t *CPuntMenu::FindChoice( const Rml::String &name )
{
	for ( PuntMenuChoice_t &choice : m_Choices )
	{
		if ( choice.name == name )
			return &choice;
	}
	return NULL;
}

void CPuntMenu::BuildModel( Rml::Context *pContext )
{
	Rml::DataModelConstructor ctor = pContext->CreateDataModel( "punt" );
	if ( !ctor )
		return;

	if ( Rml::StructHandle< PuntMenuMap_t > h = ctor.RegisterStruct< PuntMenuMap_t >() )
	{
		h.RegisterMember( "label", &PuntMenuMap_t::label );
	}
	ctor.RegisterArray< Rml::Vector< PuntMenuMap_t > >();
	if ( Rml::StructHandle< PuntMenuChapter_t > h = ctor.RegisterStruct< PuntMenuChapter_t >() )
	{
		h.RegisterMember( "title", &PuntMenuChapter_t::title );
	}
	ctor.RegisterArray< Rml::Vector< PuntMenuChapter_t > >();
	if ( Rml::StructHandle< PuntMenuSave_t > h = ctor.RegisterStruct< PuntMenuSave_t >() )
	{
		h.RegisterMember( "name", &PuntMenuSave_t::name );
		h.RegisterMember( "title", &PuntMenuSave_t::title );
		h.RegisterMember( "comment", &PuntMenuSave_t::comment );
		h.RegisterMember( "time", &PuntMenuSave_t::time );
		h.RegisterMember( "kind", &PuntMenuSave_t::kind );
	}
	ctor.RegisterArray< Rml::Vector< PuntMenuSave_t > >();
	if ( Rml::StructHandle< PuntMenuBinding_t > h = ctor.RegisterStruct< PuntMenuBinding_t >() )
	{
		h.RegisterMember( "label", &PuntMenuBinding_t::label );
		h.RegisterMember( "key", &PuntMenuBinding_t::key );
	}
	ctor.RegisterArray< Rml::Vector< PuntMenuBinding_t > >();

	ctor.Bind( "page", &m_Page );
	ctor.Bind( "tab", &m_Tab );
	ctor.Bind( "ingame", &m_bInGame );
	ctor.Bind( "menu_video", &m_bMenuVideo );
	ctor.Bind( "chapters", &m_Chapters );
	ctor.Bind( "chapter_missions", &m_ChapterMissions );
	ctor.Bind( "chapter_index", &m_nChapterIndex );
	ctor.Bind( "extra_chapter", &m_nExtraChapter );
	ctor.Bind( "extra_title", &m_ExtraTitle );
	ctor.Bind( "mission_page", &m_nMissionPage );
	ctor.Bind( "mission_pages", &m_nMissionPages );
	ctor.Bind( "mission_index", &m_nMissionIndex );
	ctor.BindFunc( "chapter_title", [this]( Rml::Variant &value ) {
		value = m_nChapterIndex >= 0 ? m_Chapters[m_nChapterIndex].title : Rml::String();
	} );
	ctor.BindFunc( "mission_title", [this]( Rml::Variant &value ) {
		const PuntMenuMap_t *pMission = GetSelectedMission();
		value = pMission ? pMission->label : Rml::String();
	} );
	ctor.BindFunc( "mission_preview", [this]( Rml::Variant &value ) {
		const PuntMenuMap_t *pMission = GetSelectedMission();
		value = pMission ? pMission->preview : Rml::String();
	} );
	ctor.Bind( "saves", &m_Saves );
	ctor.Bind( "save_status", &m_SaveStatus );
	ctor.Bind( "selected_save", &m_nSelectedSave );
	ctor.Bind( "has_saves", &m_bHasSaves );
	ctor.Bind( "continue_label", &m_ContinueLabel );
	ctor.Bind( "bindings", &m_Bindings );
	ctor.Bind( "capture_index", &m_nCapture );
	ctor.Bind( "confirm", &m_bConfirm );
	ctor.Bind( "confirm_cancel", &m_bConfirmCancel );
	ctor.Bind( "confirm_title", &m_ConfirmTitle );
	ctor.Bind( "confirm_text", &m_ConfirmText );
	ctor.Bind( "confirm_ok", &m_ConfirmOk );
	ctor.Bind( "video_dirty", &m_bVideoDirty );

	for ( const PuntMenuChoice_t &choice : m_Choices )
	{
		const Rml::String name = choice.name;
		ctor.BindFunc( name, [this, name]( Rml::Variant &value ) {
			const PuntMenuChoice_t *pChoice = FindChoice( name );
			value = pChoice ? ChoiceLabel( *pChoice ) : Rml::String( "-" );
		} );
	}
	for ( const PuntMenuSlider_t &slider : m_Sliders )
	{
		const Rml::String name = slider.name;
		auto convar = [this, name]() -> Rml::String {
			for ( const PuntMenuSlider_t &s : m_Sliders )
			{
				if ( s.name == name )
					return s.convar;
			}
			return Rml::String();
		};
		ctor.BindFunc( name,
			[convar]( Rml::Variant &value ) { ConVarRef ref( convar().c_str(), true ); value = ref.IsValid() ? ref.GetFloat() : 0.0f; },
			[this, convar]( const Rml::Variant &value ) {
				ConVarRef ref( convar().c_str(), true );
				if ( ref.IsValid() && ref.GetFloat() != value.Get< float >() )
				{
					ref.SetValue( value.Get< float >() );
					m_bSettingsChanged = true;
				}
			} );
	}
	ctor.BindFunc( "resolution", [this]( Rml::Variant &value ) {
		if ( m_nResIndex >= 0 && m_nResIndex < ( int )m_Modes.size() )
			value = Rml::CreateString( "%d x %d", m_Modes[m_nResIndex].width, m_Modes[m_nResIndex].height );
		else
			value = Rml::String( "-" );
	} );
	ctor.BindFunc( "displaymode", [this]( Rml::Variant &value ) {
		static const char *s_pszModes[] = { "displaymode_fullscreen", "displaymode_windowed", "displaymode_borderless" };
		value = Text( s_pszModes[clamp( m_nDisplayMode, 0, 2 )] );
	} );
	ctor.BindFunc( "subtitles", [this]( Rml::Variant &value ) {
		ConVarRef closecaption( "closecaption", true );
		ConVarRef cc_subtitles( "cc_subtitles", true );
		if ( !closecaption.IsValid() || !closecaption.GetBool() )
			value = Text( "subtitles_off" );
		else if ( cc_subtitles.IsValid() && cc_subtitles.GetBool() )
			value = Text( "subtitles_subtitles" );
		else
			value = Text( "subtitles_captions" );
	} );
	ctor.BindFunc( "invert", [this]( Rml::Variant &value ) {
		ConVarRef m_pitch( "m_pitch", true );
		value = Text( m_pitch.IsValid() && m_pitch.GetFloat() < 0.0f ? "invert_on" : "invert_off" );
	} );

	ctor.BindEventCallback( "go", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
			Go( args[0].Get< Rml::String >() );
	} );
	ctor.BindEventCallback( "back", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) { Back(); } );
	ctor.BindEventCallback( "set_tab", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
			SetTab( args[0].Get< Rml::String >() );
	} );
	ctor.BindEventCallback( "cycle", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( args.size() >= 2 )
			Cycle( args[0].Get< Rml::String >(), args[1].Get< int >() );
	} );
	ctor.BindEventCallback( "resume", []( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		engine->ClientCmd_Unrestricted( "gameui_hide" );
	} );
	ctor.BindEventCallback( "new_game", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) { StartMap( m_NewGameMap ); } );
	ctor.BindEventCallback( "select_chapter", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
			SelectChapter( args[0].Get< int >() );
	} );
	ctor.BindEventCallback( "mission_page_step", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
			SetMissionPage( m_nMissionPage + args[0].Get< int >() );
	} );
	ctor.BindEventCallback( "select_mission", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
			SelectMission( args[0].Get< int >() );
	} );
	ctor.BindEventCallback( "play_mission", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		if ( const PuntMenuMap_t *pMission = GetSelectedMission() )
			StartMap( pMission->map );
	} );
	ctor.BindEventCallback( "continue_game", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		if ( !m_Saves.empty() )
			engine->ClientCmd_Unrestricted( CFmtStr( "load \"%s\"", m_Saves[0].name.c_str() ) );
	} );
	ctor.BindEventCallback( "select_save", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
		{
			m_nSelectedSave = args[0].Get< int >();
			Dirty();
		}
	} );
	ctor.BindEventCallback( "load_save", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		if ( m_nSelectedSave < 0 || m_nSelectedSave >= ( int )m_Saves.size() )
			return;
		const Rml::String &name = m_Saves[m_nSelectedSave].name;
		if ( m_bInGame )
			Confirm( Text( "load_title" ), Text( "unsaved_progress" ), Text( "load_ok" ), PUNT_ACTION_COMMAND, Rml::CreateString( "load \"%s\"", name.c_str() ) );
		else
			engine->ClientCmd_Unrestricted( CFmtStr( "load \"%s\"", name.c_str() ) );
	} );
	ctor.BindEventCallback( "delete_save", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		if ( m_nSelectedSave >= 0 && m_nSelectedSave < ( int )m_Saves.size() )
			Confirm( Text( "delete_title" ), Text( "delete_text" ), Text( "delete_ok" ), PUNT_ACTION_DELETE_SAVE, m_Saves[m_nSelectedSave].name );
	} );
	ctor.BindEventCallback( "save_new", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		SaveGame( Rml::String() );
	} );
	ctor.BindEventCallback( "overwrite_save", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		if ( m_nSelectedSave >= 0 && m_nSelectedSave < ( int )m_Saves.size() )
			Confirm( Text( "overwrite_title" ), Text( "overwrite_text" ), Text( "overwrite_ok" ), PUNT_ACTION_OVERWRITE_SAVE, m_Saves[m_nSelectedSave].name );
	} );
	ctor.BindEventCallback( "apply_video", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) { ApplyVideo(); } );
	ctor.BindEventCallback( "bind_key", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		if ( !args.empty() )
		{
			m_nCapture = args[0].Get< int >();
			Dirty();
		}
	} );
	ctor.BindEventCallback( "clear_key", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &args ) {
		const int nIndex = args.empty() ? -1 : args[0].Get< int >();
		if ( nIndex >= 0 && nIndex < ( int )m_Bindings.size() )
		{
			UnbindCommand( m_Bindings[nIndex].command.c_str() );
			m_bSettingsChanged = true;
			RefreshBindings();
		}
	} );
	ctor.BindEventCallback( "reset_keys", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		Confirm( Text( "reset_keys_title" ), Text( "reset_keys_text" ), Text( "reset_keys_ok" ), PUNT_ACTION_RESET_KEYS, Rml::String() );
	} );
	ctor.BindEventCallback( "restart_level", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		Confirm( Text( "restart_title" ), Text( "restart_text" ), Text( "restart_ok" ), PUNT_ACTION_RESTART, Rml::String() );
	} );
	ctor.BindEventCallback( "main_menu", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		Confirm( Text( "main_menu_title" ), Text( "unsaved_progress" ), Text( "main_menu_ok" ), PUNT_ACTION_COMMAND, "gameui_hide; disconnect" );
	} );
	ctor.BindEventCallback( "quit", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) {
		Confirm( Text( "quit_title" ), Text( m_bInGame ? "unsaved_progress" : "quit_text" ), Text( "quit_ok" ), PUNT_ACTION_COMMAND, "quit" );
	} );
	ctor.BindEventCallback( "confirm_accept", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) { ConfirmAccept(); } );
	ctor.BindEventCallback( "confirm_dismiss", [this]( Rml::DataModelHandle, Rml::Event &, const Rml::VariantList & ) { ConfirmCancel(); } );

	m_Handle = ctor.GetModelHandle();
}

void CPuntMenu::Dirty()
{
	if ( m_Handle )
		m_Handle.DirtyAllVariables();
}

void CPuntMenu::Create( vgui::Panel *pParent )
{
	if ( m_pMenu || !pParent )
		return;
	if ( !PuntRmlUi_Init() )
		return;

	LoadData();
	BuildChapters();
	m_Bindings = m_DataBindings;

	m_pMenu = new CPuntMenuPanel( pParent );
	if ( m_pMenu->GetContext() )
		BuildModel( m_pMenu->GetContext() );
	m_Page = "main";
	m_MenuDocument.clear();
	UpdateDocument();
	m_pMenu->SetVisible( false );
	m_pMenu->SetZPos( 1000 );

	m_pLoadingScreen = new CRmlUiPanel( pParent, "PuntLoadingScreen", false );
	if ( !m_pLoadingScreen->LoadDocument( "loading_screen.rml" ) )
		Warning( "Failed to load RmlUi document loading_screen.rml\n" );
	m_pLoadingScreen->SetVisible( false );
	m_pLoadingScreen->SetZPos( 1001 );
	m_pLoadingScreen->SetPaintBackgroundEnabled( true );
	m_pLoadingScreen->SetPaintBackgroundType( 0 );
	m_pLoadingScreen->SetBgColor( Color( 0, 0, 0, 255 ) );
}

void CPuntMenu::Shutdown()
{
	PuntCinema_UpdateMenu( false );
	m_bMenuVideo = false;
	if ( m_pMenu )
		m_pMenu->MarkForDeletion();
	if ( m_pLoadingScreen )
		m_pLoadingScreen->MarkForDeletion();
	m_pMenu = NULL;
	m_pLoadingScreen = NULL;
	m_Handle = Rml::DataModelHandle();
	if ( m_pText )
		m_pText->deleteThis();
	m_pText = NULL;
}

bool CPuntMenu::HasMenu() const
{
	return m_pMenu && m_pMenu->HasDocument();
}

bool CPuntMenu::WantsEscape() const
{
	return m_bVisible && ( m_bEscapeHeld || m_bConfirm || m_nCapture >= 0 || m_Stack.size() > 1 || !m_bInGame );
}

void CPuntMenu::Reset()
{
	m_Stack.clear();
	m_bConfirm = false;
	m_nCapture = -1;
	Go( m_bInGame ? "pause" : "main" );
}

void CPuntMenu::Go( const Rml::String &page )
{
	m_nCapture = -1;
	if ( m_Stack.empty() || m_Stack.back() != page )
		m_Stack.push_back( page );
	m_Page = page;
	m_SaveStatus.clear();
	Refresh( page );
	Dirty();
}

void CPuntMenu::SetTab( const Rml::String &tab )
{
	m_Tab = tab;
	m_nCapture = -1;
	Dirty();
}

void CPuntMenu::PrintState()
{
	Msg( "PUNT menu: visible %d ingame %d page %s tab %s stack %d saves %d selected %d confirm %d '%s' capture %d video_dirty %d modes %d res %d mode %d\n",
		m_bVisible ? 1 : 0, m_bInGame ? 1 : 0, m_Page.c_str(), m_Tab.c_str(), ( int )m_Stack.size(), ( int )m_Saves.size(), m_nSelectedSave,
		m_bConfirm ? 1 : 0, m_ConfirmTitle.c_str(), m_nCapture, m_bVideoDirty ? 1 : 0, ( int )m_Modes.size(), m_nResIndex, m_nDisplayMode );
	for ( size_t i = 0; i < m_Saves.size() && i < 5; ++i )
		Msg( "PUNT menu save %s | %s | %s | %s | %s\n", m_Saves[i].name.c_str(), m_Saves[i].title.c_str(), m_Saves[i].comment.c_str(), m_Saves[i].time.c_str(), m_Saves[i].kind.c_str() );
	for ( size_t i = 0; i < m_Bindings.size(); ++i )
		Msg( "PUNT menu bind %s = %s\n", m_Bindings[i].label.c_str(), m_Bindings[i].key.c_str() );
	for ( const PuntMenuChoice_t &choice : m_Choices )
		Msg( "PUNT menu choice %s = %s\n", choice.name.c_str(), ChoiceLabel( choice ).c_str() );
	if ( const PuntMenuMap_t *mission = GetSelectedMission() )
		Msg( "Stargazer: video %d, chapter %s, page %d/%d, selected %s\n", m_bMenuVideo,
			m_Chapters[m_nChapterIndex].title.c_str(), m_nMissionPage + 1, m_nMissionPages, mission->map.c_str() );
	Msg( "PUNT menu data: %d maps, %d chapters, %d bindings, %d choices, %d sliders, new game %s\n", ( int )m_Maps.size(), ( int )m_Chapters.size(),
		( int )m_Bindings.size(), ( int )m_Choices.size(), ( int )m_Sliders.size(), m_NewGameMap.c_str() );
}

void CPuntMenu::Back()
{
	if ( m_bConfirm )
	{
		ConfirmCancel();
		return;
	}
	if ( m_nCapture >= 0 )
	{
		m_nCapture = -1;
		Dirty();
		return;
	}
	if ( m_Stack.size() > 1 )
	{
		if ( m_Stack.back() == "options" )
			WriteConfig();
		m_Stack.pop_back();
		m_Page = m_Stack.back();
		Refresh( m_Page );
		Dirty();
		return;
	}
	if ( m_bInGame )
		engine->ClientCmd_Unrestricted( "gameui_hide" );
}

void CPuntMenu::Refresh( const Rml::String &page )
{
	if ( page == "main" || page == "pause" || page == "load" || page == "save" )
		ScanSaves();
	if ( page == "options" )
	{
		LoadVideo();
		RefreshBindings();
	}
}

void CPuntMenu::Confirm( const Rml::String &title, const Rml::String &text, const Rml::String &ok, PuntMenuAction_t action, const Rml::String &argument )
{
	m_bConfirm = true;
	m_bConfirmCancel = true;
	m_ConfirmTitle = title;
	m_ConfirmText = text;
	m_ConfirmOk = ok;
	m_ConfirmAction = action;
	m_ConfirmArgument = argument;
	m_pfnConfirmOk = NULL;
	m_pfnConfirmCancel = NULL;
	Dirty();
}

void CPuntMenu::ConfirmAccept()
{
	if ( !m_bConfirm )
		return;
	m_bConfirm = false;
	const PuntMenuAction_t action = m_ConfirmAction;
	m_ConfirmAction = PUNT_ACTION_NONE;
	PuntMenuCallback_t pfnOk = m_pfnConfirmOk;
	m_pfnConfirmOk = m_pfnConfirmCancel = NULL;
	Dirty();
	switch ( action )
	{
	case PUNT_ACTION_COMMAND:
		engine->ClientCmd_Unrestricted( m_ConfirmArgument.c_str() );
		break;
	case PUNT_ACTION_OVERWRITE_SAVE:
		SaveGame( m_ConfirmArgument );
		break;
	case PUNT_ACTION_RESTART:
		engine->ClientCmd_Unrestricted( "gameui_hide" );
		engine->ServerCmd( "restart_level" );
		break;
	case PUNT_ACTION_DELETE_SAVE:
		DeleteSave( m_ConfirmArgument );
		break;
	case PUNT_ACTION_RESET_KEYS:
		ResetBindings();
		break;
	case PUNT_ACTION_CALLBACK:
		if ( pfnOk )
			pfnOk();
		break;
	default:
		break;
	}
}

void CPuntMenu::ConfirmCancel()
{
	if ( !m_bConfirm )
		return;
	PuntMenuCallback_t pfnCancel = m_ConfirmAction == PUNT_ACTION_CALLBACK ? m_pfnConfirmCancel : NULL;
	m_bConfirm = false;
	m_ConfirmAction = PUNT_ACTION_NONE;
	m_pfnConfirmOk = m_pfnConfirmCancel = NULL;
	Dirty();
	if ( pfnCancel )
		pfnCancel();
}

bool CPuntMenu::ShowMessage( const char *pszTitle, const char *pszText, const wchar_t *pwszText, bool bCancel, PuntMenuCallback_t pfnOk, PuntMenuCallback_t pfnCancel )
{
	if ( !HasMenu() )
		return false;
	m_bConfirm = true;
	m_bConfirmCancel = bCancel;
	m_ConfirmTitle = PuntMenu_Localize( pszTitle );
	if ( pwszText )
	{
		char szUTF8[2048];
		V_UnicodeToUTF8( pwszText, szUTF8, sizeof( szUTF8 ) );
		m_ConfirmText = szUTF8;
	}
	else
	{
		m_ConfirmText = PuntMenu_Localize( pszText );
	}
	m_ConfirmOk = Text( "ok" );
	m_ConfirmAction = PUNT_ACTION_CALLBACK;
	m_ConfirmArgument.clear();
	m_pfnConfirmOk = pfnOk;
	m_pfnConfirmCancel = pfnCancel;
	Dirty();
	return true;
}

Rml::String CPuntMenu::MapTitle( const char *pszMap ) const
{
	if ( const PuntMenuMapEntry_t *pEntry = FindMap( pszMap ) )
		return pEntry->chapter + " " + pEntry->label;
	return Rml::String( pszMap );
}

void CPuntMenu::ScanSaves()
{
	m_Saves.clear();
	const char *pszDir = engine->GetSaveDirName();
	if ( !pszDir )
		pszDir = "SAVE/";
	char szWildcard[MAX_PATH];
	V_snprintf( szWildcard, sizeof( szWildcard ), "%s*.sav", pszDir );
	FileFindHandle_t hFind;
	for ( const char *pszName = g_pFullFileSystem->FindFirstEx( szWildcard, "MOD", &hFind ); pszName; pszName = g_pFullFileSystem->FindNext( hFind ) )
	{
		if ( strpbrk( pszName, "\";\r\n" ) )
			continue;
		char szFile[MAX_PATH];
		V_snprintf( szFile, sizeof( szFile ), "%s%s", pszDir, pszName );
		FileHandle_t f = g_pFullFileSystem->Open( szFile, "rb", "MOD" );
		if ( f == FILESYSTEM_INVALID_HANDLE )
			continue;
		char szMap[256] = { 0 };
		char szComment[256] = { 0 };
		const int nRead = SaveReadNameAndComment( f, szMap, szComment );
		g_pFullFileSystem->Close( f );
		if ( !nRead )
			continue;

		PuntMenuSave_t save;
		char szBase[MAX_PATH];
		V_StripExtension( pszName, szBase, sizeof( szBase ) );
		save.name = szBase;
		save.title = MapTitle( szMap );
		int nLen = V_strlen( szComment );
		if ( nLen >= 6 && szComment[nLen - 3] == ':' )
		{
			szComment[nLen - 6] = 0;
			nLen -= 6;
			while ( nLen > 0 && szComment[nLen - 1] == ' ' )
				szComment[--nLen] = 0;
		}
		save.comment = szComment;
		if ( V_stristr( szBase, "quick" ) )
			save.kind = Text( "save_kind_quick" );
		else if ( V_stristr( szBase, "autosave" ) )
			save.kind = Text( "save_kind_auto" );
		else
			save.kind = Text( "save_kind_manual" );
		save.stamp = g_pFullFileSystem->GetFileTime( szFile, "MOD" );
		time_t t = ( time_t )save.stamp;
		struct tm *pTime = localtime( &t );
		char szTime[64] = { 0 };
		if ( pTime )
			strftime( szTime, sizeof( szTime ), "%Y-%m-%d %H:%M", pTime );
		save.time = szTime;
		m_Saves.push_back( save );
	}
	g_pFullFileSystem->FindClose( hFind );
	std::sort( m_Saves.begin(), m_Saves.end(), []( const PuntMenuSave_t &a, const PuntMenuSave_t &b ) {
		return a.stamp != b.stamp ? a.stamp > b.stamp : a.name > b.name;
	} );
	m_bHasSaves = !m_Saves.empty();
	m_ContinueLabel = m_bHasSaves ? m_Saves[0].title : Rml::String();
	if ( m_nSelectedSave >= ( int )m_Saves.size() )
		m_nSelectedSave = ( int )m_Saves.size() - 1;
	if ( m_nSelectedSave < 0 && !m_Saves.empty() )
		m_nSelectedSave = 0;
	Dirty();
}

void CPuntMenu::DeleteSave( const Rml::String &name )
{
	const char *pszDir = engine->GetSaveDirName();
	if ( !pszDir )
		pszDir = "SAVE/";
	static const char *s_pszExtensions[] = { ".sav", ".tga" };
	for ( int i = 0; i < ARRAYSIZE( s_pszExtensions ); ++i )
	{
		char szFile[MAX_PATH];
		V_snprintf( szFile, sizeof( szFile ), "%s%s%s", pszDir, name.c_str(), s_pszExtensions[i] );
		if ( g_pFullFileSystem->FileExists( szFile, "MOD" ) )
			g_pFullFileSystem->RemoveFile( szFile, "MOD" );
	}
	ScanSaves();
	m_SaveStatus = Text( g_pFullFileSystem->FileExists( CFmtStr( "%s%s.sav", pszDir, name.c_str() ), "MOD" ) ? "delete_failed" : "deleted" );
	Dirty();
}

void CPuntMenu::SaveGame( const Rml::String &name )
{
	if ( !m_bInGame || m_Page != "save" )
		return;

	// An empty slot requests a new file, even for rapid successive clicks.
	Rml::String slot = name;
	if ( slot.empty() )
	{
		unsigned int id = (unsigned int)time( NULL );
		do
		{
			slot = Rml::CreateString( "punt_%u", id++ );
		} while ( g_pFullFileSystem->FileExists( CFmtStr( "%s%s.sav", engine->GetSaveDirName(), slot.c_str() ), "MOD" ) );
	}

	char filename[MAX_PATH] = {}, comment[256] = {};
	engine->FinishAsyncSave();
	const bool started = engine->SaveGame( slot.c_str(), false, filename, sizeof( filename ), comment, sizeof( comment ) );
	if ( started )
		engine->FinishAsyncSave();

	ScanSaves();
	m_SaveStatus = Text( "save_failed" );
	if ( started )
	{
		for ( size_t i = 0; i < m_Saves.size(); ++i )
		{
			if ( m_Saves[i].name != slot )
				continue;
			m_nSelectedSave = int( i );
			m_SaveStatus = Text( "saved" );
			break;
		}
	}
	Dirty();
}

static bool PuntMenu_MapExists( const char *pszMap )
{
	return g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", pszMap ), "GAME" );
}

void CPuntMenu::BuildChapters()
{
	m_Chapters.clear();
	m_nExtraChapter = -1;
	m_nMissionPages = m_nMissionPage = 0;
	m_ChapterMissions.clear();
	m_nChapterIndex = -1;
	m_nMissionIndex = -1;
	for ( const PuntMenuMapEntry_t &entry : m_Maps )
	{
		if ( !PuntMenu_MapExists( entry.map.c_str() ) )
			continue;

		if ( m_Chapters.empty() || m_Chapters.back().title != entry.chapter )
		{
			PuntMenuChapter_t chapter;
			chapter.title = entry.chapter;
			m_Chapters.push_back( chapter );
			if ( entry.chapter == m_ExtraTitle )
				m_nExtraChapter = int( m_Chapters.size() ) - 1;
		}

		PuntMenuMap_t map;
		map.map = entry.map;
		map.label = entry.label;
		const CFmtStr preview( "loading/%s.tga", entry.map.c_str() );
		const char *pszPreview = preview;
		if ( g_pFullFileSystem->FileExists( CFmtStr( "stargazer/%s", pszPreview ), "GAME" ) )
			map.preview = pszPreview;
		m_Chapters.back().maps.push_back( map );
	}

	if ( !m_Chapters.empty() )
		SelectChapter( 0 );
}

void CPuntMenu::SelectChapter( int nIndex )
{
	if ( nIndex < 0 || nIndex >= ( int )m_Chapters.size() || nIndex == m_nChapterIndex )
		return;
	m_nChapterIndex = nIndex;
	SetMissionPage( 0 );
}

void CPuntMenu::SetMissionPage( int page )
{
	if ( m_nChapterIndex < 0 ) return;
	const auto &maps = m_Chapters[m_nChapterIndex].maps;
	const int count = int( maps.size() );
	const int perPage = 6;
	m_nMissionPages = ( count + perPage - 1 ) / perPage;
	if ( page < 0 || page >= m_nMissionPages ) return;
	m_nMissionPage = page;
	const int first = page * perPage;
	m_ChapterMissions.assign( maps.begin() + first, maps.begin() + MIN( count, first + perPage ) );
	SelectMission( 0 );
}

void CPuntMenu::SelectMission( int nIndex )
{
	if ( nIndex < 0 || nIndex >= ( int )m_ChapterMissions.size() )
		return;
	m_nMissionIndex = nIndex;
	Dirty();
}

const PuntMenuMap_t *CPuntMenu::GetSelectedMission() const
{
	return m_nMissionIndex >= 0 && m_nMissionIndex < ( int )m_ChapterMissions.size()
		? &m_ChapterMissions[m_nMissionIndex] : NULL;
}

void CPuntMenu::StartMap( const Rml::String &map )
{
	const PuntMenuMapEntry_t *pInstalledMap = FindMap( map.c_str() );
	if ( !pInstalledMap || !PuntMenu_MapExists( pInstalledMap->map.c_str() ) )
	{
		ShowMessage( Text( "map_missing_title" ).c_str(), Text( "map_missing_text" ).c_str(), NULL, false, NULL, NULL );
		return;
	}
	const Rml::String command = Rml::CreateString( "gameui_hide; map %s", pInstalledMap->map.c_str() );
	if ( m_bInGame )
		Confirm( Text( "start_title" ), Text( "unsaved_progress" ), Text( "start_ok" ), PUNT_ACTION_COMMAND, command );
	else
		engine->ClientCmd_Unrestricted( command.c_str() );
}

int CPuntMenu::ChoiceIndexFromConVar( const PuntMenuChoice_t &choice ) const
{
	ConVarRef ref( choice.convar.c_str(), true );
	const int nValue = ref.IsValid() ? ref.GetInt() : choice.values[0];
	int nBest = 0;
	for ( int i = 0; i < ( int )choice.values.size(); ++i )
	{
		if ( choice.values[i] <= nValue )
			nBest = i;
	}
	return nBest;
}

Rml::String CPuntMenu::ChoiceLabel( const PuntMenuChoice_t &choice ) const
{
	const int nIndex = choice.video ? choice.pending : ChoiceIndexFromConVar( choice );
	return choice.labels[clamp( nIndex, 0, ( int )choice.labels.size() - 1 )];
}

void CPuntMenu::Cycle( const Rml::String &name, int nDir )
{
	nDir = nDir < 0 ? -1 : 1;
	if ( name == "resolution" )
	{
		if ( !m_Modes.empty() )
		{
			m_nResIndex = ( m_nResIndex + nDir + ( int )m_Modes.size() ) % ( int )m_Modes.size();
			m_bVideoDirty = true;
		}
	}
	else if ( name == "displaymode" )
	{
		const int nWidth = m_nResIndex >= 0 && m_nResIndex < ( int )m_Modes.size() ? m_Modes[m_nResIndex].width : 0;
		const int nHeight = m_nResIndex >= 0 && m_nResIndex < ( int )m_Modes.size() ? m_Modes[m_nResIndex].height : 0;
		m_nDisplayMode = ( m_nDisplayMode + nDir + 3 ) % 3;
		BuildModes();
		for ( int i = 0; i < ( int )m_Modes.size(); ++i )
		{
			if ( m_Modes[i].width == nWidth && m_Modes[i].height == nHeight )
				m_nResIndex = i;
		}
		m_bVideoDirty = true;
	}
	else if ( name == "subtitles" )
	{
		ConVarRef closecaption( "closecaption", true );
		ConVarRef cc_subtitles( "cc_subtitles", true );
		int nIndex = !closecaption.GetBool() ? 0 : ( cc_subtitles.GetBool() ? 1 : 2 );
		nIndex = ( nIndex + nDir + 3 ) % 3;
		closecaption.SetValue( nIndex != 0 );
		cc_subtitles.SetValue( nIndex == 1 );
		m_bSettingsChanged = true;
	}
	else if ( name == "invert" )
	{
		ConVarRef m_pitch( "m_pitch", true );
		if ( m_pitch.IsValid() )
			m_pitch.SetValue( -m_pitch.GetFloat() );
		m_bSettingsChanged = true;
	}
	else
	{
		if ( PuntMenuChoice_t *pChoice = FindChoice( name ) )
		{
			const int nCount = ( int )pChoice->values.size();
			if ( pChoice->video )
			{
				pChoice->pending = ( pChoice->pending + nDir + nCount ) % nCount;
				m_bVideoDirty = true;
			}
			else
			{
				const int nIndex = ( ChoiceIndexFromConVar( *pChoice ) + nDir + nCount ) % nCount;
				ConVarRef ref( pChoice->convar.c_str(), true );
				if ( ref.IsValid() )
					ref.SetValue( pChoice->values[nIndex] );
				m_bSettingsChanged = true;
			}
		}
	}
	Dirty();
}

void CPuntMenu::BuildModes()
{
	m_Modes.clear();
	if ( !gameuifuncs )
		return;
	vmode_t *pList = NULL;
	int nCount = 0;
	gameuifuncs->GetVideoModes( &pList, &nCount );
	int nDesktopWidth = 0, nDesktopHeight = 0;
	gameuifuncs->GetDesktopResolution( nDesktopWidth, nDesktopHeight );
	for ( int i = 0; i < nCount; ++i )
	{
		const vmode_t &mode = pList[i];
		if ( mode.width < 640 || mode.height < 480 )
			continue;
		if ( m_nDisplayMode != 0 && nDesktopWidth > 0 && ( mode.width > nDesktopWidth || mode.height > nDesktopHeight ) )
			continue;
		bool bFound = false;
		for ( size_t j = 0; j < m_Modes.size() && !bFound; ++j )
			bFound = m_Modes[j].width == mode.width && m_Modes[j].height == mode.height;
		if ( !bFound )
			m_Modes.push_back( mode );
	}
	std::sort( m_Modes.begin(), m_Modes.end(), []( const vmode_t &a, const vmode_t &b ) { return a.width != b.width ? a.width < b.width : a.height < b.height; } );
}

void CPuntMenu::LoadVideo()
{
	for ( PuntMenuChoice_t &choice : m_Choices )
	{
		if ( choice.video )
			choice.pending = ChoiceIndexFromConVar( choice );
	}
	const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
	m_nDisplayMode = !config.Windowed() ? 0 : ( config.NoWindowBorder() ? 2 : 1 );
	BuildModes();
	m_nResIndex = -1;
	for ( int i = 0; i < ( int )m_Modes.size(); ++i )
	{
		if ( m_Modes[i].width == config.m_VideoMode.m_Width && m_Modes[i].height == config.m_VideoMode.m_Height )
			m_nResIndex = i;
	}
	if ( m_nResIndex < 0 )
	{
		vmode_t mode;
		mode.width = config.m_VideoMode.m_Width;
		mode.height = config.m_VideoMode.m_Height;
		mode.bpp = 32;
		mode.refreshRate = 0;
		m_Modes.push_back( mode );
		m_nResIndex = ( int )m_Modes.size() - 1;
	}
	m_bVideoDirty = false;
}

void CPuntMenu::ApplyVideo()
{
	for ( const PuntMenuChoice_t &choice : m_Choices )
	{
		if ( !choice.video )
			continue;
		ConVarRef ref( choice.convar.c_str(), true );
		const int nValue = choice.values[clamp( choice.pending, 0, ( int )choice.values.size() - 1 )];
		if ( ref.IsValid() && ref.GetInt() != nValue )
			ref.SetValue( nValue );
	}
	const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
	if ( m_nResIndex >= 0 && m_nResIndex < ( int )m_Modes.size() )
	{
		const vmode_t &mode = m_Modes[m_nResIndex];
		const bool bWindowed = m_nDisplayMode != 0;
		const bool bNoBorder = m_nDisplayMode == 2;
		if ( mode.width != config.m_VideoMode.m_Width || mode.height != config.m_VideoMode.m_Height || bWindowed != config.Windowed() || bNoBorder != config.NoWindowBorder() )
			engine->ClientCmd_Unrestricted( CFmtStr( "mat_setvideomode %d %d %d %d", mode.width, mode.height, bWindowed ? 1 : 0, bNoBorder ? 1 : 0 ) );
	}
	engine->ClientCmd_Unrestricted( "mat_savechanges" );
	m_bSettingsChanged = true;
	WriteConfig();
	m_bVideoDirty = false;
	Dirty();
}

void CPuntMenu::WriteConfig()
{
	if ( !m_bSettingsChanged )
		return;
	m_bSettingsChanged = false;
	engine->ClientCmd_Unrestricted( "host_writeconfig" );
}

void CPuntMenu::RefreshBindings()
{
	for ( size_t i = 0; i < m_Bindings.size(); ++i )
	{
		const char *pszKey = engine->Key_LookupBinding( m_Bindings[i].command.c_str() );
		m_Bindings[i].key = PuntMenu_KeyLabel( pszKey );
	}
	Dirty();
}

void CPuntMenu::UnbindCommand( const char *pszCommand )
{
	if ( !gameuifuncs || !g_pInputSystem )
		return;
	for ( int i = 0; i < BUTTON_CODE_LAST; ++i )
	{
		const char *pszBinding = gameuifuncs->GetBindingForButtonCode( ( ButtonCode_t )i );
		if ( !pszBinding || V_stricmp( pszBinding, pszCommand ) )
			continue;
		const char *pszKey = g_pInputSystem->ButtonCodeToString( ( ButtonCode_t )i );
		if ( pszKey && pszKey[0] )
			engine->ExecuteClientCmd( CFmtStr( "unbind \"%s\"", pszKey ) );
	}
}

void CPuntMenu::CaptureButton( ButtonCode_t code )
{
	const int nIndex = m_nCapture;
	m_nCapture = -1;
	if ( code == KEY_ESCAPE || nIndex < 0 || nIndex >= ( int )m_Bindings.size() || !g_pInputSystem )
	{
		Dirty();
		return;
	}
	const char *pszKey = g_pInputSystem->ButtonCodeToString( code );
	if ( pszKey && pszKey[0] )
	{
		UnbindCommand( m_Bindings[nIndex].command.c_str() );
		engine->ExecuteClientCmd( CFmtStr( "bind \"%s\" \"%s\"", pszKey, m_Bindings[nIndex].command.c_str() ) );
		m_bSettingsChanged = true;
	}
	RefreshBindings();
}

void CPuntMenu::ResetBindings()
{
	CUtlBuffer buffer( 0, 0, CUtlBuffer::TEXT_BUFFER );
	if ( !g_pFullFileSystem->ReadFile( "scripts/kb_def.lst", NULL, buffer ) )
		return;
	for ( size_t i = 0; i < m_Bindings.size(); ++i )
		UnbindCommand( m_Bindings[i].command.c_str() );
	Rml::Vector< Rml::String > tokens;
	const char *pszData = ( const char * )buffer.Base();
	const int nSize = buffer.TellPut();
	for ( int i = 0; i < nSize; ++i )
	{
		if ( pszData[i] != '"' )
			continue;
		const int nStart = i + 1;
		int nEnd = nStart;
		while ( nEnd < nSize && pszData[nEnd] != '"' && pszData[nEnd] != '\n' )
			++nEnd;
		tokens.push_back( Rml::String( pszData + nStart, nEnd - nStart ) );
		i = nEnd;
	}
	for ( size_t t = 0; t + 1 < tokens.size(); t += 2 )
	{
		const char *szKey = tokens[t].c_str();
		const char *szCommand = tokens[t + 1].c_str();
		for ( size_t i = 0; i < m_Bindings.size(); ++i )
		{
			if ( !V_stricmp( m_Bindings[i].command.c_str(), szCommand ) )
			{
				engine->ExecuteClientCmd( CFmtStr( "bind \"%s\" \"%s\"", szKey, szCommand ) );
				break;
			}
		}
	}
	m_bSettingsChanged = true;
	RefreshBindings();
}

void CPuntMenu::UpdateDocument()
{
	const char *pszPath = punt_menu_document.GetString();
	if ( !m_bConfirm && m_Page == "main" )
		pszPath = "main_menu.rml";
	else if ( !m_bConfirm && m_Page == "pause" )
		pszPath = "pause_menu.rml";

	if ( m_MenuDocument == pszPath && m_pMenu->HasDocument() )
		return;

	if ( !m_pMenu->LoadDocument( pszPath ) )
	{
		Warning( "Stargazer: could not load %s\n", pszPath );
		return;
	}
	m_MenuDocument = pszPath;
	m_pMenu->RequestFocus();
	Dirty();
}

void CPuntMenu::Update( vgui::Panel *pParent, bool bUIVisible, bool bLevelLoading, bool bConnected, bool bBackgroundLevel )
{
	if ( !pParent || !m_pMenu )
		return;
	CheckDataFile();
	int w, h;
	pParent->GetSize( w, h );
	const bool bLoading = bLevelLoading && m_pLoadingScreen && m_pLoadingScreen->HasDocument();
	const bool bMenu = !bLevelLoading && bUIVisible;
	const bool bInGame = bConnected && !bBackgroundLevel;
	const bool video = PuntCinema_UpdateMenu( bMenu && !bInGame && !engine->IsTransitioningToLoad() );
	if ( video != m_bMenuVideo )
	{
		m_bMenuVideo = video;
		if ( m_Handle ) m_Handle.DirtyVariable( "menu_video" );
	}
	const bool bEscapeDown = g_pInputSystem && ( g_pInputSystem->IsButtonDown( KEY_ESCAPE ) || g_pInputSystem->IsButtonDown( KEY_XBUTTON_B ) );
	const bool bEscapePressed = bEscapeDown && !m_bEscapeDown;
	m_bEscapeDown = bEscapeDown;
	if ( !bEscapeDown )
		m_bEscapeHeld = false;

	if ( m_pLoadingScreen )
	{
		if ( bLoading )
		{
			if ( m_pLoadingScreen->GetWide() != w || m_pLoadingScreen->GetTall() != h )
				m_pLoadingScreen->SetBounds( 0, 0, w, h );
			ShowLoadingScreen();
		}
		else if ( m_pLoadingScreen->IsVisible() )
		{
			m_pLoadingScreen->SetVisible( false );
		}
	}

	if ( !bMenu )
	{
		if ( m_pMenu->IsVisible() )
			m_pMenu->SetVisible( false );
		if ( m_bVisible )
			WriteConfig();
		m_bVisible = false;
		return;
	}

	if ( m_pMenu->GetWide() != w || m_pMenu->GetTall() != h )
		m_pMenu->SetBounds( 0, 0, w, h );
	if ( !m_bVisible || bInGame != m_bInGame )
	{
		const bool bKeepMessage = m_bConfirm && m_ConfirmAction == PUNT_ACTION_CALLBACK;
		m_bInGame = bInGame;
		const bool bConfirm = m_bConfirm;
		Reset();
		if ( bKeepMessage )
		{
			m_bConfirm = bConfirm;
			Dirty();
		}
	}
	UpdateDocument();
	if ( !m_pMenu->IsVisible() )
	{
		m_pMenu->SetCursor( vgui::dc_arrow );
		m_pMenu->SetMouseInputEnabled( true );
		m_pMenu->SetKeyBoardInputEnabled( true );
		m_pMenu->SetVisible( true );
		m_pMenu->MoveToFront();
		m_pMenu->RequestFocus();
		vgui::surface()->UnlockCursor();
		vgui::surface()->SetCursor( vgui::dc_arrow );
	}
	if ( bEscapePressed && m_bVisible && m_pMenu->IsVisible() )
	{
		m_bEscapeHeld = WantsEscape();
		Back();
	}
	m_bVisible = true;

}

void CPuntMenu::ShowLoadingScreen()
{
	if ( !m_pLoadingScreen || m_pLoadingScreen->IsVisible() || !m_pLoadingScreen->HasDocument() )
		return;
	if ( vgui::Panel *pParent = m_pLoadingScreen->GetParent() )
	{
		int w, h;
		pParent->GetSize( w, h );
		m_pLoadingScreen->SetBounds( 0, 0, w, h );
	}
	if ( m_pMenu && m_pMenu->IsVisible() )
		m_pMenu->SetVisible( false );
	ApplyLoadingLevel();
	m_pLoadingScreen->SetElementAttribute( "progressbar", "value", "0" );
	m_pLoadingScreen->SetVisible( true );
	m_pLoadingScreen->MoveToFront();
}

void CPuntMenu::ApplyLoadingLevel()
{
	Rml::ElementDocument *pDoc = m_pLoadingScreen ? m_pLoadingScreen->GetDocument() : NULL;
	if ( !pDoc )
		return;

	const PuntMenuMapEntry_t *pEntry = FindMap( m_LoadingLevel.c_str() );
	const char *pszChapter = pEntry ? pEntry->chapter.c_str() : "";
	const char *pszLabel = pEntry ? pEntry->label.c_str() : m_LoadingLevel.c_str();
	if ( Rml::Element *pLevel = pDoc->GetElementById( "level" ) )
		pLevel->SetInnerRML( pszLabel );
	if ( Rml::Element *pChapter = pDoc->GetElementById( "chapter" ) )
		pChapter->SetInnerRML( pszChapter );

	Rml::ElementList shots;
	pDoc->GetElementsByClassName( shots, "shot" );
	Rml::Element *pPick = m_LoadingLevel.empty() ? NULL : pDoc->GetElementById( "shot_" + m_LoadingLevel );
	if ( !pPick && !shots.empty() )
		pPick = shots[RandomInt( 0, ( int )shots.size() - 1 )];
	for ( Rml::Element *pShot : shots )
		pShot->SetClass( "active", pShot == pPick );
}

void CPuntMenu::BeginLoading( const char *pszLevel )
{
	PuntCinema_UpdateMenu( false );
	char szLevel[MAX_PATH];
	V_FileBase( pszLevel ? pszLevel : "", szLevel, sizeof( szLevel ) );
	m_LoadingLevel = szLevel;
	if ( m_pLoadingScreen && m_pLoadingScreen->IsVisible() )
		ApplyLoadingLevel();
	else
		ShowLoadingScreen();
}

void CPuntMenu::SetLoadingProgress( float flProgress )
{
	if ( !m_pLoadingScreen )
		return;
	ShowLoadingScreen();
	char szValue[32];
	V_snprintf( szValue, sizeof( szValue ), "%f", clamp( flProgress, 0.0f, 1.0f ) );
	m_pLoadingScreen->SetElementAttribute( "progressbar", "value", szValue );
}

bool PuntRmlUi_Init()
{
	if ( RmlUi_IsInitialized() )
		return true;
	if ( !RmlUi_Initialize( "stargazer" ) )
		return false;
	RmlUi_SetDefaultStyle( "body > div { height: 100%; }" );
	return true;
}

void PuntRmlMenus_Create( vgui::Panel *pParent )
{
	s_PuntMenu.Create( pParent );
}

void PuntRmlMenus_Shutdown()
{
	s_PuntMenu.Shutdown();
}

bool PuntRmlMenus_IsActive()
{
	return s_PuntMenu.HasMenu();
}

bool PuntRmlMenus_ReplacesMainMenu()
{
	return s_PuntMenu.HasMenu();
}

bool PuntRmlMenus_ReplacesPauseMenu()
{
	return s_PuntMenu.HasMenu();
}

bool PuntRmlMenus_WantsEscape()
{
	return s_PuntMenu.WantsEscape();
}

void PuntRmlMenus_Update( vgui::Panel *pParent, bool bUIVisible, bool bLevelLoading, bool bConnected, bool bBackgroundLevel )
{
	s_PuntMenu.Update( pParent, bUIVisible, bLevelLoading, bConnected, bBackgroundLevel );
}

void PuntRmlMenus_SetLoadingProgress( float flProgress )
{
	s_PuntMenu.SetLoadingProgress( flProgress );
}

void PuntRmlMenus_BeginLoading( const char *pszLevel )
{
	s_PuntMenu.BeginLoading( pszLevel );
}

bool PuntRmlMenus_ShowMessage( const char *pszTitle, const char *pszText, const wchar_t *pwszText, bool bCancel, PuntMenuCallback_t pfnOk, PuntMenuCallback_t pfnCancel )
{
	return s_PuntMenu.ShowMessage( pszTitle, pszText, pwszText, bCancel, pfnOk, pfnCancel );
}

CON_COMMAND( punt_menu_go, "Open a page of the PUNT RmlUi menu (chapters, load, save, options) and optionally an options tab." )
{
	if ( args.ArgC() >= 2 )
		s_PuntMenu.Go( args[1] );
	if ( args.ArgC() >= 3 )
		s_PuntMenu.SetTab( args[2] );
}

CON_COMMAND( punt_menu_back, "Go back one page in the PUNT RmlUi menu." )
{
	s_PuntMenu.Back();
}

CON_COMMAND( punt_menu_state, "Print the state of the PUNT RmlUi menu." )
{
	s_PuntMenu.PrintState();
}
