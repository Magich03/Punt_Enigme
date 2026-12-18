#ifndef PAINT_PLAYER_SHARED_H
#define PAINT_PLAYER_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#include "paint_shareddefs.h"

#ifdef CLIENT_DLL
#define CPaint_Player C_Paint_Player
#define CPaintPlayerLocalData C_PaintPlayerLocalData
#endif

class CBaseEntity;
class CPaint_Player;

CPaint_Player *ToPaintPlayer( CBaseEntity *pEntity );
const char *GetPaintChallengeName( PaintChallengeType nType );
int GetPaintChallengeValue( const CPaint_Player *pPlayer, PaintChallengeType nType );

#endif // PAINT_PLAYER_SHARED_H
