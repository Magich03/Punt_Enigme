#ifndef PAINT_PLAYERANIMSTATE_H
#define PAINT_PLAYERANIMSTATE_H
#ifdef _WIN32
#pragma once
#endif

#include "portal_playeranimstate.h"

class CPaintPlayerAnimState : public CPortalPlayerAnimState
{
public:
	DECLARE_CLASS( CPaintPlayerAnimState, CPortalPlayerAnimState );

	CPaintPlayerAnimState( CBasePlayer *pPlayer, MultiPlayerMovementData_t &movementData );

	virtual bool ShouldLongFall( void ) const;
};

CPortalPlayerAnimState *CreatePaintPlayerAnimState( CPortal_Player *pPlayer );

#endif // PAINT_PLAYERANIMSTATE_H
