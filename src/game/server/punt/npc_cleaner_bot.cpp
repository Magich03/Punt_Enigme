#include "cbase.h"
#include "baseanimating.h"
#include "tier0/memdbgon.h"

class CPuntCleaner : public CBaseAnimating
{
public:
	DECLARE_CLASS( CPuntCleaner, CBaseAnimating );
	DECLARE_DATADESC();
	void Precache() override
	{
		PrecacheModel( "models/props_interiors/cleaning_robot.mdl" );
		BaseClass::Precache();
	}
	void Spawn() override
	{
		Precache();
		BaseClass::Spawn();
		SetModel( "models/props_interiors/cleaning_robot.mdl" );
		SetMoveType( MOVETYPE_NONE );
		SetSolid( SOLID_BBOX );
		SetSize( Vector( -12, -12, 0 ), Vector( 12, 12, 8 ) );
		ResetSequence( LookupSequence( "cleaning" ) );
		SetThink( &CPuntCleaner::Clean );
		SetNextThink( gpGlobals->curtime + 0.05f );
	}
	void Clean() { StudioFrameAdvance(); SetNextThink( gpGlobals->curtime + 0.05f ); }
};
LINK_ENTITY_TO_CLASS( npc_cleaner_bot, CPuntCleaner );
BEGIN_DATADESC( CPuntCleaner )
	DEFINE_THINKFUNC( Clean ),
END_DATADESC()
