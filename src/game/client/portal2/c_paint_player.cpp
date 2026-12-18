#include "cbase.h"
#include "c_paint_player.h"

#include "tier0/memdbgon.h"

#undef CPaint_Player

IMPLEMENT_CLIENTCLASS_DT( C_Paint_Player, DT_Paint_Player, CPaint_Player )
	RecvPropDataTable( RECVINFO_DT( m_PaintLocal ), 0, &REFERENCE_RECV_TABLE( DT_PaintLocal ) ),
END_RECV_TABLE()

LINK_ENTITY_TO_CLASS( player, C_Paint_Player );

C_Paint_Player::C_Paint_Player()
{
}

C_Paint_Player *C_Paint_Player::GetLocalPaintPlayer( int nSlot )
{
	return dynamic_cast< C_Paint_Player * >( C_BasePlayer::GetLocalPlayer( nSlot ) );
}

int C_Paint_Player::GetChallengeStat( PaintChallengeType nType ) const
{
	if ( nType <= PAINT_CHALLENGE_NONE || nType >= PAINT_CHALLENGE_TOTAL )
		return 0;

	return m_PaintLocal.m_nChallengeStat[ nType ];
}

const C_PaintPlayerLocalData &C_Paint_Player::GetPaintPlayerLocalData( void )
{
	const C_PortalPlayerLocalData &portalLocal = GetPortalPlayerLocalData();
	m_PaintLocal.m_Up = portalLocal.m_Up;

	const Vector vecCenter = WorldSpaceCenter();
	const Vector vecHalfSize = CollisionProp()->OBBSize() * 0.5f;

	for ( int i = 0; i < PAINT_POWER_TYPE_COUNT; ++i )
	{
		const CachedPaintPowerChoiceResult &result = portalLocal.m_CachedPaintPowerChoiceResults[i];
		const bool bValid = result.wasValid && !result.wasIgnored;
		m_PaintLocal.m_PaintPowerHudInfoValidity[i] = bValid;
		if ( !bValid )
			continue;

		const Vector &vecNormal = result.surfaceNormal;
		const float flExtent = fabsf( vecNormal.x ) * vecHalfSize.x + fabsf( vecNormal.y ) * vecHalfSize.y + fabsf( vecNormal.z ) * vecHalfSize.z;
		m_PaintLocal.m_PaintPowerHudInfoNormal[i] = vecNormal;
		m_PaintLocal.m_PaintPowerHudInfoPosition[i] = vecCenter - vecNormal * flExtent;
	}

	return m_PaintLocal;
}
