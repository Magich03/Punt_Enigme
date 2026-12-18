#include "cbase.h"
#include "tier0/memdbgon.h"

class CEnvMovieRT : public CBaseEntity
{
public:
	DECLARE_CLASS( CEnvMovieRT, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	bool KeyValue( const char *name, const char *value ) override
	{
		if ( Q_stricmp( name, "moviename" ) )
			return BaseClass::KeyValue( name, value );
		Q_strncpy( m_strMovieName.GetForModify(), value, MAX_PATH );
		return true;
	}
	void Spawn() override
	{
		BaseClass::Spawn();
		m_bPlaying = !m_bStartPaused;
	}
	int UpdateTransmitState() override { return SetTransmitState( FL_EDICT_ALWAYS ); }
	void InputPlay( inputdata_t & ) { m_bPlaying = true; }
	void InputPause( inputdata_t & ) { m_bPlaying = false; }
	void InputRestart( inputdata_t & ) { ++m_nRestart; m_bPlaying = true; }
private:
	CNetworkString( m_strMovieName, MAX_PATH );
	CNetworkVar( bool, m_bPlaying );
	CNetworkVar( bool, m_bLoop );
	CNetworkVar( bool, m_bSound );
	CNetworkVar( int, m_nRestart );
	bool m_bStartPaused;
};

LINK_ENTITY_TO_CLASS( env_movie_rt, CEnvMovieRT );
BEGIN_DATADESC( CEnvMovieRT )
	DEFINE_ARRAY( m_strMovieName, FIELD_CHARACTER, MAX_PATH ),
	DEFINE_KEYFIELD( m_bStartPaused, FIELD_BOOLEAN, "StartPaused" ),
	DEFINE_KEYFIELD( m_bSound, FIELD_BOOLEAN, "sound" ),
	DEFINE_KEYFIELD( m_bLoop, FIELD_BOOLEAN, "loop" ),
	DEFINE_FIELD( m_bPlaying, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_nRestart, FIELD_INTEGER ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Play", InputPlay ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Pause", InputPause ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Restart", InputRestart ),
END_DATADESC()
IMPLEMENT_SERVERCLASS_ST( CEnvMovieRT, DT_EnvMovieRT )
	SendPropString( SENDINFO( m_strMovieName ) ),
	SendPropBool( SENDINFO( m_bPlaying ) ),
	SendPropBool( SENDINFO( m_bLoop ) ),
	SendPropBool( SENDINFO( m_bSound ) ),
	SendPropInt( SENDINFO( m_nRestart ) ),
END_SEND_TABLE()
