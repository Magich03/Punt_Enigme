#include "cbase.h"
#include "baseanimating.h"
#include "tier0/memdbgon.h"

class CPuntPoster : public CBaseAnimating
{
public:
	DECLARE_CLASS( CPuntPoster, CBaseAnimating );
	DECLARE_DATADESC();
	void Precache() override
	{
		PrecacheModel( "models/props_interiors/poster.mdl" );
		PrecacheScriptSound( "World.Signage_light_hum" );
		BaseClass::Precache();
	}
	void Spawn() override
	{
		Precache();
		BaseClass::Spawn();
		SetModel( "models/props_interiors/poster.mdl" );
		SetSolid( SOLID_NONE );
		SetMoveType( MOVETYPE_NONE );
		ApplyPoster();
	}
	void Activate() override { BaseClass::Activate(); Sound( m_bHum ); }
	void UpdateOnRemove() override { Sound( false ); BaseClass::UpdateOnRemove(); }
	void ApplyPoster()
	{
		if ( m_Texture == NULL_STRING ) return;
		const char *name = Q_UnqualifiedFileName( STRING( m_Texture ) );
		if ( !Q_strnicmp( name, "poster", 6 ) ) name += 6;
		int n = atoi( name );
		if ( n >= 1 && GetModelPtr() && n <= GetModelPtr()->numskinfamilies() ) m_nSkin = n - 1;
	}
	void Sound( bool enabled )
	{
		m_bHum = enabled;
		if ( enabled ) EmitSound( "World.Signage_light_hum" );
		else StopSound( "World.Signage_light_hum" );
	}
	void SetPoster( inputdata_t &in ) { m_Texture = in.value.StringID(); ApplyPoster(); }
	void SetSoundState( inputdata_t &in ) { Sound( in.value.Bool() ); }
private:
	bool m_bHum = true;
	string_t m_Texture;
};
LINK_ENTITY_TO_CLASS( prop_poster, CPuntPoster );
BEGIN_DATADESC( CPuntPoster )
	DEFINE_KEYFIELD( m_bHum, FIELD_BOOLEAN, "ShouldHum" ),
	DEFINE_KEYFIELD( m_Texture, FIELD_STRING, "texturename" ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetPoster", SetPoster ),
	DEFINE_INPUTFUNC( FIELD_BOOLEAN, "SetSoundState", SetSoundState ),
END_DATADESC()
