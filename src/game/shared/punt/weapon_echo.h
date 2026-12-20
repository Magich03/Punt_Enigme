#ifndef WEAPON_ECHO_H
#define WEAPON_ECHO_H
#ifdef _WIN32
#pragma once
#endif

#include "basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CWeaponECHO C_WeaponECHO
#else
#include "portal_grabcontroller_shared.h"
class CSoundPatch;
#endif

class CWeaponECHO : public CBaseCombatWeapon
{
public:
	DECLARE_CLASS( CWeaponECHO, CBaseCombatWeapon );
	DECLARE_NETWORKCLASS();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CWeaponECHO();

#ifndef CLIENT_DLL
	virtual void Precache();
	virtual void Spawn();
	virtual void UpdateOnRemove();
	virtual void OnRestore();

	virtual bool Deploy();
	virtual void ItemPreFrame();
	virtual void ItemPostFrame();
	virtual void WeaponIdle();
	virtual void PrimaryAttack();
	virtual void SecondaryAttack();
	virtual const char *GetShootSound( int iIndex ) const;

	void Enable();
	void Disable();
	bool PickupObject( CBaseEntity *pEntity );
	bool IsHoldingObject();
	CBaseEntity *GetHeldObject() { return m_grabController.GetAttached(); }
	void UpdateHeldObject();
	bool DetachObject( bool bClearVelocity );
	bool TraceCleansers( const trace_t &tr, const Vector &vecDir, trace_t &trOut, bool bNoEffect );

private:
	void EchoThink();
	void HandleButtons();
	void CreateBeam( const Vector &vecMuzzle, const Vector &vecEnd );
	void RecoilPlayer( CBasePlayer *pPlayer, const Vector &vecForward );
	void PuntFlash( CBasePlayer *pPlayer );
	void DryFire( WeaponSound_t nSound );

	CGrabController m_grabController;
	CSoundPatch *m_pHoldLoop;
	bool m_bPulledFromFrozen;
	bool m_bSecondaryLatched;	// per gun: two players can hold attack2 at the same time
	float m_flRemoveTime;
#endif
};

#endif
