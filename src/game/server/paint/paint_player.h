#ifndef PAINT_PLAYER_H
#define PAINT_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "portal_player.h"
#include "paint_player_shared.h"
#include "paint_playerlocaldata.h"

class CFunc_LiquidPortal;

class CPaint_Player : public CPortal_Player
{
public:
	DECLARE_CLASS( CPaint_Player, CPortal_Player );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CPaint_Player();

	static CPaint_Player *CreatePlayer( const char *className, edict_t *ed );

	virtual void Spawn( void );
	virtual void PostThink( void );
	virtual void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	virtual bool Weapon_CanUse( CBaseCombatWeapon *pWeapon );
	virtual bool BumpWeapon( CBaseCombatWeapon *pWeapon );

	int GetChallengeStat( PaintChallengeType nType ) const;
	void ResetChallengeStats( void );

	CNetworkVarEmbedded( CPaintPlayerLocalData, m_PaintLocal );
	CHandle< CFunc_LiquidPortal > m_hSurroundingLiquidPortal;

private:
	void AddChallengeStat( PaintChallengeType nType, int nAmount );

	float m_flPaintSprayTime;
};

#endif // PAINT_PLAYER_H
