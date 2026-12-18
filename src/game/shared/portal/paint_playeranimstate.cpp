#include "cbase.h"
#include "paint_playeranimstate.h"

#ifdef CLIENT_DLL
#include "c_portal_player.h"
#else
#include "portal_player.h"
#endif

#include "tier0/memdbgon.h"

CPortalPlayerAnimState *CreatePaintPlayerAnimState( CPortal_Player *pPlayer )
{
	MultiPlayerMovementData_t movementData;
	movementData.m_flBodyYawRate = 720.0f;
	movementData.m_flRunSpeed = 320.0f;
	movementData.m_flWalkSpeed = -1;
	movementData.m_flSprintSpeed = -1.0f;

	CPaintPlayerAnimState *pRet = new CPaintPlayerAnimState( pPlayer, movementData );
	pRet->InitPortal( pPlayer );
	return pRet;
}

CPaintPlayerAnimState::CPaintPlayerAnimState( CBasePlayer *pPlayer, MultiPlayerMovementData_t &movementData )
	: CPortalPlayerAnimState( pPlayer, movementData )
{
}

bool CPaintPlayerAnimState::ShouldLongFall( void ) const
{
	return false;
}
