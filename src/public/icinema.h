#pragma once

// Private interface. The original Cinema001 C++ ABI is not available in the SDK.
#define PUNT_CINEMA_VERSION "PuntCinema001"
class IPuntCinema
{
public:
    virtual bool Open( const char *path, bool mediaFoundation, void *owner, float volume ) = 0;
    virtual void Stop() = 0;
    virtual void Pause( bool pause ) = 0;
    virtual bool IsPaused() const = 0;
    virtual bool IsPlaying() const = 0;
    virtual bool Update( double elapsed ) = 0;
    virtual const unsigned char *Pixels() const = 0;
    virtual int Width() const = 0;
    virtual int Height() const = 0;
    virtual int Frame() const = 0;
    virtual const char *Backend() const = 0;
    virtual void SetVolume( float gain ) = 0;
    virtual const char *AudioStatus() = 0;
};

#define PUNT_MOVIE_FACTORY_VERSION "PuntMovieFactory001"
class IPuntMovieFactory
{
public:
	virtual IPuntCinema *Create() = 0;
	virtual void Destroy( IPuntCinema *player ) = 0;
};
