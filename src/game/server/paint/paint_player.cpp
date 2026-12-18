#include "cbase.h"
#include "paint_player.h"
#include "in_buttons.h"

#include "tier0/memdbgon.h"

ConVar paint_allow_portalgun( "paint_allow_portalgun", "0", FCVAR_CHEAT, "Allow the player to pick up weapon_portalgun in the Paint game." );

LINK_ENTITY_TO_CLASS( player, CPaint_Player );

IMPLEMENT_SERVERCLASS_ST( CPaint_Player, DT_Paint_Player )
	SendPropDataTable( SENDINFO_DT( m_PaintLocal ), &REFERENCE_SEND_TABLE( DT_PaintLocal ), SendProxy_SendLocalDataTable ),
END_SEND_TABLE()

BEGIN_DATADESC( CPaint_Player )
	DEFINE_EMBEDDED( m_PaintLocal ),
	DEFINE_FIELD( m_flPaintSprayTime, FIELD_FLOAT ),
	DEFINE_FIELD( m_hSurroundingLiquidPortal, FIELD_EHANDLE ),
END_DATADESC()

CPaint_Player::CPaint_Player()
{
	m_flPaintSprayTime = 0.0f;
}

CPaint_Player *CPaint_Player::CreatePlayer( const char *className, edict_t *ed )
{
	CPaint_Player::s_PlayerEdict = ed;
	return static_cast< CPaint_Player * >( CreateEntityByName( className ) );
}

void CPaint_Player::Spawn( void )
{
	BaseClass::Spawn();
	ResetChallengeStats();
}

void CPaint_Player::ResetChallengeStats( void )
{
	m_flPaintSprayTime = 0.0f;
	m_PaintLocal.Reset( gpGlobals->curtime );
}

int CPaint_Player::GetChallengeStat( PaintChallengeType nType ) const
{
	if ( nType <= PAINT_CHALLENGE_NONE || nType >= PAINT_CHALLENGE_TOTAL )
		return 0;

	return m_PaintLocal.m_nChallengeStat[ nType ];
}

void CPaint_Player::AddChallengeStat( PaintChallengeType nType, int nAmount )
{
	if ( nType <= PAINT_CHALLENGE_NONE || nType >= PAINT_CHALLENGE_TOTAL || nAmount == 0 )
		return;

	m_PaintLocal.m_nChallengeStat.Set( nType, m_PaintLocal.m_nChallengeStat[ nType ] + nAmount );
}

void CPaint_Player::PostThink( void )
{
	BaseClass::PostThink();

	CBaseCombatWeapon *pWeapon = GetActiveWeapon();
	if ( pWeapon && IsAlive() && FClassnameIs( pWeapon, "weapon_paintgun" ) && ( m_nButtons & ( IN_ATTACK | IN_ATTACK2 ) ) )
	{
		m_flPaintSprayTime += gpGlobals->frametime;
		int nTenths = (int)( m_flPaintSprayTime * 10.0f );
		if ( nTenths > 0 )
		{
			AddChallengeStat( PAINT_CHALLENGE_PAINT, nTenths );
			m_flPaintSprayTime -= nTenths * 0.1f;
		}
	}

	int nSeconds = (int)( gpGlobals->curtime - m_PaintLocal.m_flLevelStartTime );
	if ( nSeconds > m_PaintLocal.m_nChallengeStat[ PAINT_CHALLENGE_TIME ] )
	{
		m_PaintLocal.m_nChallengeStat.Set( PAINT_CHALLENGE_TIME, nSeconds );
	}
}

static bool IsBlockedPortalGun( CBaseCombatWeapon *pWeapon )
{
	return pWeapon && !paint_allow_portalgun.GetBool() && FClassnameIs( pWeapon, "weapon_portalgun" );
}

bool CPaint_Player::Weapon_CanUse( CBaseCombatWeapon *pWeapon )
{
	if ( IsBlockedPortalGun( pWeapon ) )
		return false;

	return BaseClass::Weapon_CanUse( pWeapon );
}

bool CPaint_Player::BumpWeapon( CBaseCombatWeapon *pWeapon )
{
	if ( IsBlockedPortalGun( pWeapon ) )
		return false;

	return BaseClass::BumpWeapon( pWeapon );
}

void CPaint_Player::PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force )
{
	AddChallengeStat( PAINT_CHALLENGE_STEPS, 1 );
	BaseClass::PlayStepSound( vecOrigin, psurface, fvol, force );
}
