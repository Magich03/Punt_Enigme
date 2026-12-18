#include "cbase.h"
#include "punt_box.h"
#include "physics.h"
#include "tier0/memdbgon.h"

class CGravityInclude : public CLogicalEntity
{
public:
	DECLARE_CLASS( CGravityInclude, CLogicalEntity );
	DECLARE_DATADESC();
	void Activate() override
	{
		BaseClass::Activate();
		SetThink( &CGravityInclude::FollowGravity );
		UpdateTargets();
	}
	void UpdateTargets()
	{
		m_bFlipped = PuntGravity_IsFlipped();
		SetNextThink( m_bDisabled ? TICK_NEVER_THINK : gpGlobals->curtime + 0.05f );
		if ( m_bDisabled || m_target == NULL_STRING ) return;
		CBaseEntity *target = NULL;
		while ( ( target = gEntList.FindEntityByName( target, m_target ) ) != NULL )
		{
			IPhysicsObject *body = target->VPhysicsGetObject();
			if ( body && body->IsMoveable() && body->IsGravityEnabled() )
				body->Wake();
			else if ( !body && target->GetMoveType() == MOVETYPE_FLYGRAVITY )
			{
				float scale = fabsf( target->GetGravity() );
				target->SetGravity( ( m_bFlipped ? -1 : 1 ) * ( scale > 0 ? scale : 1 ) );
			}
		}
	}
	void FollowGravity()
	{
		if ( m_bFlipped != PuntGravity_IsFlipped() ) UpdateTargets();
		else SetNextThink( gpGlobals->curtime + 0.05f );
	}
	void Enable( inputdata_t & ) { m_bDisabled = false; UpdateTargets(); }
	void Disable( inputdata_t & ) { m_bDisabled = true; SetNextThink( TICK_NEVER_THINK ); }
	void Toggle( inputdata_t &in ) { if ( m_bDisabled ) Enable( in ); else Disable( in ); }
private:
	bool m_bFlipped, m_bDisabled;
};
LINK_ENTITY_TO_CLASS( logic_gravity_include, CGravityInclude );
BEGIN_DATADESC( CGravityInclude )
	DEFINE_FIELD( m_bFlipped, FIELD_BOOLEAN ),
	DEFINE_KEYFIELD( m_bDisabled, FIELD_BOOLEAN, "StartDisabled" ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", Enable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", Disable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Toggle", Toggle ),
	DEFINE_THINKFUNC( FollowGravity ),
END_DATADESC()
