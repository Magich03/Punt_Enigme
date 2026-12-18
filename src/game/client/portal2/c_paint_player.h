#ifndef C_PAINT_PLAYER_H
#define C_PAINT_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "c_portal_player.h"
#include "paint_player_shared.h"
#include "c_paint_playerlocaldata.h"

class C_Paint_Player : public C_Portal_Player
{
public:
	DECLARE_CLASS( C_Paint_Player, C_Portal_Player );
	DECLARE_CLIENTCLASS();

	C_Paint_Player();

	static C_Paint_Player *GetLocalPaintPlayer( int nSlot = -1 );

	int GetChallengeStat( PaintChallengeType nType ) const;
	float GetLevelStartTime( void ) const { return m_PaintLocal.m_flLevelStartTime; }
	const C_PaintPlayerLocalData &GetPaintPlayerLocalData( void );

	C_PaintPlayerLocalData m_PaintLocal;

private:
	C_Paint_Player( const C_Paint_Player & );
};

#endif // C_PAINT_PLAYER_H
