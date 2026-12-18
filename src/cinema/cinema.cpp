#include <windows.h>
#include <mfplay.h>
#include <mmsystem.h>
#include <xaudio2.h>
#pragma comment(lib, "xaudio2.lib")
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "icinema.h"
#include "binkdec_interface.h"

#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

namespace
{
class AudioQueue
{
    struct Block { WAVEHDR header{}; std::vector<short> samples; };
    Block blocks[64];
    HWAVEOUT device = nullptr;
    IXAudio2 *engine = nullptr;
    IXAudio2MasteringVoice *master = nullptr;
    IXAudio2SourceVoice *voice = nullptr;
    bool uninit = false;
    float gain = 1;
    unsigned next = 0, rate = 0, channels = 0;
    unsigned submitted = 0, errors = 0, peak = 0;
    char status[240]{};

    void ReleaseVoices()
    {
        if ( voice ) { voice->DestroyVoice(); voice = nullptr; }
        if ( master ) { master->DestroyVoice(); master = nullptr; }
        if ( engine ) { engine->Release(); engine = nullptr; }
        if ( uninit ) { CoUninitialize(); uninit = false; }
    }
public:
    void Volume( float value )
    {
        gain = std::clamp( value, 0.f, 1.f );
        if ( voice ) voice->SetVolume( gain );
    }
    void Start( unsigned hz, unsigned count, float volume )
    {
        if ( !hz || (count != 1 && count != 2) ) return;
        rate = hz;
        channels = count;
        WAVEFORMATEX fmt{ WAVE_FORMAT_PCM, WORD(channels), rate, rate * channels * 2, WORD(channels * 2), 16, 0 };
        // Open even when muted. A later slider change must not require reopening the movie.
        uninit = SUCCEEDED( CoInitializeEx( nullptr, COINIT_MULTITHREADED ) );
        if ( SUCCEEDED( XAudio2Create( &engine ) ) &&
             SUCCEEDED( engine->CreateMasteringVoice( &master ) ) &&
             SUCCEEDED( engine->CreateSourceVoice( &voice, &fmt ) ) &&
             SUCCEEDED( voice->Start() ) )
        {
            Volume( volume );
            return;
        }
        ReleaseVoices();
        Volume( volume );
        if ( waveOutOpen( &device, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL ) != MMSYSERR_NOERROR )
        {
            device = nullptr;
            ++errors;
        }
    }
    void Pause( bool paused )
    {
        if ( voice ) { if ( paused ) voice->Stop(); else voice->Start(); }
        if ( device ) { if ( paused ) waveOutPause( device ); else waveOutRestart( device ); }
    }
    void Stop()
    {
        ReleaseVoices();
        if ( device ) waveOutReset( device );
        for ( auto &b : blocks )
        {
            if ( device && ( b.header.dwFlags & WHDR_PREPARED ) )
                waveOutUnprepareHeader( device, &b.header, sizeof(WAVEHDR) );
            b.header = {};
            b.samples.clear();
        }
        if ( device ) waveOutClose( device );
        device = nullptr;
        next = rate = channels = submitted = errors = peak = 0;
    }
    const char *Status()
    {
        if ( !rate ) return "no native audio track";
        unsigned played = 0;
        if ( voice )
        {
            XAUDIO2_VOICE_STATE state{};
            voice->GetState( &state );
            played = unsigned(state.SamplesPlayed);
        }
        if ( device )
        {
            MMTIME time{};
            time.wType = TIME_SAMPLES;
            if ( waveOutGetPosition( device, &time, sizeof(time) ) == MMSYSERR_NOERROR )
                played = time.wType == TIME_SAMPLES ? time.u.sample : time.u.cb / (channels*2);
        }
        snprintf( status, sizeof(status), "%s %u Hz %u ch, gain %.3f, played %u/%u samples, PCM peak %u, errors %u",
            voice ? "XAudio2" : device ? "waveOut" : "no output", rate, channels, gain, played, submitted, peak, errors );
        return status;
    }
    template<typename Sample>
    void Send( const Sample *src, size_t count, float scale )
    {
        if ( (!voice && !device) || !src || !count ) return;
        Block &b = blocks[next];
        WAVEHDR &hdr = b.header;
        if ( voice )
        {
            XAUDIO2_VOICE_STATE state{};
            voice->GetState( &state, XAUDIO2_VOICE_NOSAMPLESPLAYED );
            if ( state.BuffersQueued >= 64 ) { ++errors; return; }
        }
        if ( hdr.dwFlags & WHDR_INQUEUE ) { ++errors; return; }
        if ( hdr.dwFlags & WHDR_PREPARED )
            waveOutUnprepareHeader( device, &hdr, sizeof(hdr) );
        b.samples.resize( count );
        for ( size_t i = 0; i < count; ++i )
        {
            const int sample = int( std::clamp( src[i] * scale, -32768.f, 32767.f ) );
            peak = std::max(peak, unsigned(std::abs(sample)));
            b.samples[i] = short( voice ? sample : sample * gain );
        }
        if ( voice )
        {
            XAUDIO2_BUFFER buf{};
            buf.AudioBytes = UINT32( count * sizeof(short) );
            buf.pAudioData = reinterpret_cast<const BYTE *>(b.samples.data());
            if ( FAILED( voice->SubmitSourceBuffer( &buf ) ) ) { ++errors; return; }
        }
        else
        {
            hdr = {};
            hdr.lpData = reinterpret_cast<char *>( b.samples.data() );
            hdr.dwBufferLength = DWORD( count * sizeof(short) );
            if ( waveOutPrepareHeader( device, &hdr, sizeof(hdr) ) != MMSYSERR_NOERROR ||
                 waveOutWrite( device, &hdr, sizeof(hdr) ) != MMSYSERR_NOERROR ) { ++errors; return; }
        }
        submitted += unsigned(count / channels);
        next = (next + 1) % 64;
    }
};

class Cinema final : public IPuntCinema
{
    FILE *file = nullptr;
    plm_t *mpeg = nullptr;
    bdec_decoder_t *bink = nullptr;
    IMFPMediaPlayer *mf = nullptr;
    HWND child = nullptr;
    bool uninit = false;
    bool paused = false;
    bool hasAudio = false;
    unsigned width = 0, height = 0;
    int frame = 0;
    double clock = 0;
    AudioQueue audio;
    std::vector<unsigned char> rgba;

    static void Video( plm_t *, plm_frame_t *v, void *ctx )
    {
        auto &self = *static_cast<Cinema *>(ctx);
        if ( v->width != self.width || v->height != self.height ) return;
        plm_frame_to_rgba( v, self.rgba.data(), self.width * 4 );
        ++self.frame;
    }
    static void Sound( plm_t *, plm_samples_t *s, void *ctx )
    {
        static_cast<Cinema *>(ctx)->audio.Send( s->interleaved, s->count * 2, 32767.f );
    }
    bool OpenBink( float gain )
    {
        bdec_file_io_t io{};
        io.error = [](void *p) { return ferror( (FILE *)p ) != 0 || feof( (FILE *)p ) != 0; };
        io.seek = [](int32_t off, uint8_t origin, void *p) { fseek( (FILE *)p, off, origin ); };
        io.read = [](void *out, uint32_t len, void *p) { return uint32_t( fread( out, 1, len, (FILE *)p ) ); };
        bink = bdec_decoder_new();
        if ( !bink || !bdec_open_file( bink, io, file ) ) return false;
        bdec_get_info( bink, &width, &height, nullptr );
        hasAudio = bdec_get_audio_track_count( bink ) > 0;
        if ( hasAudio )
        {
            auto info = bdec_get_audio_track_info( bink, 0 );
            audio.Start( info.sampleRate, info.channelCount, gain );
        }
        return bdec_get_frame_count( bink ) && bdec_get_frame_rate( bink ) > 0;
    }
    bool OpenMpeg( float gain )
    {
        mpeg = plm_create_with_file( file, 0 );
        if ( !mpeg || !plm_has_headers( mpeg ) ) return false;
        width = plm_get_width( mpeg );
        height = plm_get_height( mpeg );
        plm_set_video_decode_callback( mpeg, Video, this );
        if ( plm_get_num_audio_streams( mpeg ) )
        {
            audio.Start( plm_get_samplerate( mpeg ), 2, gain );
            plm_set_audio_decode_callback( mpeg, Sound, this );
            plm_set_audio_lead_time( mpeg, 0.075 );
        }
        return true;
    }
    bool OpenMF( const char *path, HWND owner, float volume )
    {
        if ( !IsWindow( owner ) ) return false;
        wchar_t name[1024];
        if ( !MultiByteToWideChar( CP_ACP, 0, path, -1, name, 1024 ) ) return false;
        uninit = SUCCEEDED( CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED ) );
        RECT r{};
        GetClientRect( owner, &r );
        child = CreateWindowExW( 0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_DISABLED | SS_BLACKRECT,
                                  0, 0, r.right, r.bottom, owner, nullptr, nullptr, nullptr );
        if ( !child || FAILED( MFPCreateMediaPlayer( name, FALSE, 0, nullptr, child, &mf ) ) ) return false;
        mf->SetVolume( std::clamp( volume, 0.f, 1.f ) );
        return SUCCEEDED( mf->Play() );
    }
    bool BinkFrame()
    {
        if ( unsigned(frame) >= bdec_get_frame_count( bink ) ) return false;
        bdec_video_plane_t planes[4]{};
        bdec_get_next_frame( bink, planes );
        if ( hasAudio )
        {
            auto a = bdec_get_audio_data( bink, 0 );
            audio.Send( reinterpret_cast<const short *>( a.data ), a.dataSize / 2, 1.f );
        }
        for ( unsigned y = 0; y < height; ++y )
        {
            auto *dst = rgba.data() + y * width * 4;
            const auto *luma = planes[0].data + y * planes[0].pitch;
            const auto *u = planes[1].data + (y/2) * planes[1].pitch;
            const auto *v = planes[2].data + (y/2) * planes[2].pitch;
            for ( unsigned x = 0; x < width; ++x, dst += 4 )
            {
                const int c = 298 * (int(luma[x]) - 16) + 128;
                const int d = int(u[x/2]) - 128, e = int(v[x/2]) - 128;
                dst[0] = (unsigned char)std::clamp( (c + 409*e) >> 8, 0, 255 );
                dst[1] = (unsigned char)std::clamp( (c - 100*d - 208*e) >> 8, 0, 255 );
                dst[2] = (unsigned char)std::clamp( (c + 516*d) >> 8, 0, 255 );
                dst[3] = 255;
            }
        }
        ++frame;
        return true;
    }
public:
    bool Open( const char *path, bool useMF, void *owner, float gain ) override
    {
        Stop();
        if ( useMF && OpenMF( path, HWND(owner), gain ) ) return true;
        Stop();
        file = fopen( path, "rb" );
        if ( !file ) return false;
        const char *ext = strrchr( path, '.' );
        bool ok = ext && ( !_stricmp( ext, ".bik" ) ? OpenBink( gain ) :
            ( !_stricmp( ext, ".mpg" ) || !_stricmp( ext, ".mpeg" ) ) && OpenMpeg( gain ) );
        if ( !ok || !width || !height || width > 4096 || height > 4096 )
        {
            Stop();
            return false;
        }
        rgba.assign( width * height * 4, 255 );
        return true;
    }
    void Stop() override
    {
        if ( mf ) { mf->Shutdown(); mf->Release(); mf = nullptr; }
        if ( child ) { DestroyWindow( child ); child = nullptr; }
        if ( uninit ) { CoUninitialize(); uninit = false; }
        if ( mpeg ) { plm_destroy( mpeg ); mpeg = nullptr; }
        if ( bink ) { bdec_decoder_free( bink ); bink = nullptr; }
        if ( file ) { fclose( file ); file = nullptr; }
        audio.Stop();
        std::vector<unsigned char>().swap( rgba );
        width = height = frame = 0;
        paused = hasAudio = false;
        clock = 0;
    }
    void Pause( bool value ) override
    {
        if ( !IsPlaying() || value == paused ) return;
        paused = value;
        audio.Pause( value );
        if ( mf ) { if ( value ) mf->Pause(); else mf->Play(); }
    }
    void SetVolume( float gain ) override
    {
        if ( mf ) mf->SetVolume( std::clamp(gain, 0.f, 1.f) );
        else audio.Volume( gain );
    }
    const char *AudioStatus() override { return mf ? "Media Foundation" : audio.Status(); }
    bool IsPlaying() const override { return mf || mpeg || bink; }
    bool IsPaused() const override { return paused; }
    const unsigned char *Pixels() const override { return rgba.empty() ? nullptr : rgba.data(); }
    int Width() const override { return width; }
    int Height() const override { return height; }
    int Frame() const override { return frame; }
    const char *Backend() const override { return mf ? "MFPlay" : bink ? "Bink" : mpeg ? "MPEG-1" : "stopped"; }
    bool Update( double elapsed ) override
    {
        if ( paused ) return true;
        clock += elapsed;
        if ( mpeg )
        {
            plm_decode( mpeg, elapsed );
            return !plm_has_ended( mpeg );
        }
        if ( bink )
        {
            int target = int( clock * bdec_get_frame_rate( bink ) );
            while ( frame <= target ) if ( !BinkFrame() ) return false;
            return true;
        }
        if ( mf )
        {
            MFP_MEDIAPLAYER_STATE state;
            if ( FAILED( mf->GetState( &state ) ) ) return false;
            RECT r{};
            GetClientRect( GetParent(child), &r );
            SetWindowPos( child, nullptr, 0, 0, r.right, r.bottom, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE );
            mf->UpdateVideo();
            return state == MFP_MEDIAPLAYER_STATE_PLAYING || clock < 1;
        }
        return false;
    }
};
}

extern "C" __declspec(dllexport) void *CreateInterface( const char *version, int *rc )
{
    static Cinema player;
    struct MovieFactory : IPuntMovieFactory
    {
        IPuntCinema *Create() override { return new Cinema(); }
        void Destroy( IPuntCinema *p ) override { p->Stop(); delete static_cast<Cinema *>(p); }
    };
    static MovieFactory factory;
    if ( !strcmp( version, PUNT_MOVIE_FACTORY_VERSION ) )
    {
        if ( rc ) *rc = 0;
        return &factory;
    }
    bool valid = !strcmp( version, PUNT_CINEMA_VERSION );
    if ( rc ) *rc = valid ? 0 : 1;
    return valid ? &player : nullptr;
}
