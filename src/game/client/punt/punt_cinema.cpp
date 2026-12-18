#include "cbase.h"
#include "icinema.h"
#include "ienginevgui.h"
#include "inputsystem/iinputsystem.h"
#include "vgui_controls/Panel.h"
#include "vgui/ISurface.h"
#include "filesystem.h"
#include "tier0/icommandline.h"
#include "tier0/memdbgon.h"

static IPuntCinema *s_Player;
static CSysModule *s_Module;
static bool s_MenuMovie;
static bool s_MenuFailed;
static double s_MenuTime;
static ConVar cinema_volume( "cinema_volume", "1", FCVAR_ARCHIVE, "Video volume relative to game volume.", true, 0, true, 1 );

static float MovieVolume()
{
    static ConVarRef volume( "volume", true );
    return cinema_volume.GetFloat() * (volume.IsValid() ? volume.GetFloat() : 1.f);
}

class CPuntCinemaPanel : public vgui::Panel
{
    DECLARE_CLASS_SIMPLE( CPuntCinemaPanel, vgui::Panel );
public:
    CPuntCinemaPanel() : BaseClass( NULL, "PuntCinema" )
    {
        SetParent( enginevgui->GetPanel( PANEL_TOOLS ) );
        SetPaintBackgroundEnabled( false );
        SetMouseInputEnabled( false );
        SetKeyBoardInputEnabled( false );
        SetZPos( 500 );
        SetVisible( false );
    }
    void Stop()
    {
        SetVisible( false );
        s_MenuMovie = false;
        if ( s_Player ) s_Player->Stop();
        if ( m_Texture >= 0 ) vgui::surface()->DestroyTextureID( m_Texture );
        m_Texture = -1;
        m_Frame = -1;
    }
    void Begin()
    {
        m_Last = Plat_FloatTime();
        int w, h;
        vgui::surface()->GetScreenSize( w, h );
        SetBounds( 0, 0, w, h );
        SetVisible( true );
        MoveToFront();
        Repaint();
    }
    void OnThink() override
    {
        if ( s_MenuMovie || !s_Player || !s_Player->IsPlaying() ) return;
        float volume = MovieVolume();
        if ( m_Volume != volume )
        {
            s_Player->SetVolume( volume );
            m_Volume = volume;
        }
        double now = Plat_FloatTime();
        double dt = clamp( now - m_Last, 0.0, 0.15 );
        m_Last = now;
        if ( g_pInputSystem->IsButtonDown( KEY_ESCAPE ) || !s_Player->Update( dt ) )
        {
            Stop();
            return;
        }
        int w, h;
        vgui::surface()->GetScreenSize( w, h );
        SetSize( w, h );
        Repaint();
    }
    void Paint() override
    {
        DrawMovie( GetWide(), GetTall(), false );
    }
    void DrawMovie( int wide, int tall, bool cover )
    {
        if ( !s_Player || !s_Player->Pixels() || s_Player->Frame() == 0 ) return;
        vgui::ISurface *surface = vgui::surface();
        int w = s_Player->Width(), h = s_Player->Height();
        if ( m_Texture < 0 )
        {
            m_Texture = surface->CreateNewTextureID( true );
            surface->DrawSetTextureRGBALinear( m_Texture, s_Player->Pixels(), w, h );
        }
        else if ( m_Frame != s_Player->Frame() )
        {
            surface->DrawUpdateRegionTextureRGBA( m_Texture, 0, 0, s_Player->Pixels(), w, h, IMAGE_FORMAT_RGBA8888 );
        }
        m_Frame = s_Player->Frame();
        const float scale = cover ? MAX( float(wide) / w, float(tall) / h )
                                  : MIN( float(wide) / w, float(tall) / h );
        int x = (wide - int(w*scale)) / 2, y = (tall - int(h*scale)) / 2;
        surface->DrawSetColor( 0, 0, 0, 255 );
        surface->DrawFilledRect( 0, 0, wide, tall );
        surface->DrawSetColor( 255, 255, 255, 255 );
        surface->DrawSetTexture( m_Texture );
        surface->DrawTexturedRect( x, y, wide-x, tall-y );
    }
    int PresentedFrame() const { return m_Frame; }
private:
    double m_Last = 0;
    float m_Volume = -1;
    int m_Texture = -1, m_Frame = -1;
};
static CPuntCinemaPanel *s_Panel;

void PuntCinema_Shutdown()
{
    if ( s_Panel )
    {
        s_Panel->Stop();
        delete s_Panel;
        s_Panel = NULL;
    }
    s_Player = NULL;
    if ( s_Module ) filesystem->UnloadModule( s_Module );
    s_Module = NULL;
}

static bool EnsureCinema()
{
    if ( !s_Player )
    {
        s_Module = filesystem->LoadModule( "cinema.dll", "EXECUTABLE_PATH", false );
        CreateInterfaceFn factory = s_Module ? Sys_GetFactory( s_Module ) : NULL;
        s_Player = factory ? (IPuntCinema *)factory( PUNT_CINEMA_VERSION, NULL ) : NULL;
        if ( !s_Player )
        {
            PuntCinema_Shutdown();
            Warning( "PUNT Cinema: missing or incompatible cinema.dll\n" );
            return false;
        }
    }
    if ( !s_Panel ) s_Panel = new CPuntCinemaPanel;
    return true;
}

// The background shares the decoder with fullscreen movies. Only the RmlUi
// menu draws this texture, so it never captures focus or covers the controls.
bool PuntCinema_UpdateMenu( bool visible )
{
    if ( !visible )
    {
        if ( s_MenuMovie ) s_Panel->Stop();
        s_MenuFailed = false;
        return false;
    }
    if ( s_MenuFailed || CommandLine()->FindParm( "-nomenuvid" ) ||
         ( s_Player && s_Player->IsPlaying() && !s_MenuMovie ) ) return false;

    const double now = Plat_FloatTime();
    static ConVarRef music( "snd_musicvolume", true );
    const float gain = MovieVolume() * (music.IsValid() ? music.GetFloat() : 1.f);
    if ( s_MenuMovie )
    {
        s_Player->SetVolume( gain );
        const double elapsed = clamp( now - s_MenuTime, 0.0, 0.15 );
        s_MenuTime = now;
        if ( s_Player->Update( elapsed ) ) return true;
        s_Panel->Stop();
    }

    char path[MAX_PATH];
    if ( !filesystem->RelativePathToFullPath( "media/puntbg.bik", "GAME", path, sizeof(path) ) ||
         !EnsureCinema() || !s_Player->Open( path, false, NULL, gain ) || !s_Player->Update( 0 ) )
    {
        if ( s_Panel ) s_Panel->Stop();
        s_MenuFailed = true;
        Warning( "Stargazer: unable to play media/puntbg.bik, using still background.\n" );
        return false;
    }
    s_MenuTime = Plat_FloatTime();
    s_MenuMovie = true;
    return true;
}

void PuntCinema_DrawMenu( int width, int height )
{
    if ( s_MenuMovie && s_Panel )
        s_Panel->DrawMovie( width, height, true );
}

static void PlayPuntMovie( const CCommand &args, bool mf )
{
    const char *name = args[1];
    if ( !Q_strnicmp( name, "media/", 6 ) || !Q_strnicmp( name, "media\\", 6 ) ) name += 6;
    if ( args.ArgC() != 2 || !*name || *name == '/' || *name == '\\' || strchr( name, ':' ) ||
         strstr( name, ".." ) || Q_strlen( name ) >= MAX_PATH - 8 )
    {
        Warning( "Usage: %s <filename in media/>\n", args[0] );
        return;
    }
    char rel[MAX_PATH], path[MAX_PATH];
    Q_snprintf( rel, sizeof(rel), "media/%s", name );
    const char *ext = V_GetFileExtension( rel );
    if ( !ext || ( Q_stricmp( ext, "mpg" ) && Q_stricmp( ext, "mpeg" ) && Q_stricmp( ext, "bik" ) &&
        Q_stricmp( ext, "mp4" ) && Q_stricmp( ext, "wmv" ) && Q_stricmp( ext, "avi" ) ) ||
        !filesystem->RelativePathToFullPath( rel, "GAME", path, sizeof(path) ) )
    {
        Warning( "PUNT Cinema: unavailable media %s\n", rel );
        return;
    }
    if ( !EnsureCinema() ) return;
    s_Panel->Stop();
    float gain = MovieVolume();
    mf = mf || !Q_stricmp( ext, "mp4" ) || !Q_stricmp( ext, "wmv" ) || !Q_stricmp( ext, "avi" );
    if ( !s_Player->Open( path, mf, (void *)g_pInputSystem->GetAttachedWindow(), gain ) )
    {
        Warning( "PUNT Cinema: unable to decode %s\n", rel );
        return;
    }
    s_Panel->Begin();
    Msg( "PUNT movie audio: %s\n", s_Player->AudioStatus() );
    Msg( "PUNT Cinema: %s, %s %dx%d\n", rel, s_Player->Backend(), s_Player->Width(), s_Player->Height() );
}

CON_COMMAND_F( cinema_play, "Play a local video from media/.", FCVAR_CLIENTDLL ) { PlayPuntMovie( args, false ); }
CON_COMMAND_F( cinema_play_mpeg, "Play a local MPEG program stream.", FCVAR_CLIENTDLL ) { PlayPuntMovie( args, false ); }
CON_COMMAND_F( cinema_play_mfplay, "Use Media Foundation, falling back to native PUNT decoders.", FCVAR_CLIENTDLL ) { PlayPuntMovie( args, true ); }
CON_COMMAND_F( cinema_pause, "Pause the current movie.", FCVAR_CLIENTDLL ) { if ( s_Player ) s_Player->Pause( true ); }
CON_COMMAND_F( cinema_resume, "Resume the current movie.", FCVAR_CLIENTDLL ) { if ( s_Player ) s_Player->Pause( false ); }
CON_COMMAND_F( cinema_stop, "Stop the current movie.", FCVAR_CLIENTDLL ) { if ( s_Panel ) s_Panel->Stop(); }
CON_COMMAND_F( cinema_status, "Show the decoder and last presented frame.", FCVAR_CLIENTDLL )
{
    Msg( "PUNT Cinema: %s frame %d paused %d\n", s_Player ? s_Player->Backend() : "stopped",
        s_Panel ? s_Panel->PresentedFrame() : -1, s_Player && s_Player->IsPaused() );
    if ( s_Player && s_Player->IsPlaying() ) Msg( "PUNT movie audio: %s\n", s_Player->AudioStatus() );
}
