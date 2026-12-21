#ifndef PUNT_BOX_H
#define PUNT_BOX_H
#ifdef _WIN32
#pragma once
#endif

#include "baseanimating.h"

#define PUNT_BOX_MODEL	"models/props_gameplay/puntbox.mdl"

enum PuntBoxType_t
{
	PUNTBOX_TYPE_NORMAL = 0,
	PUNTBOX_TYPE_FLIP,
	PUNTBOX_TYPE_PAUSE,
	PUNTBOX_TYPE_BOMB,
	PUNTBOX_TYPE_VAPOR,
	PUNTBOX_TYPE_INVERSION,
	PUNTBOX_TYPE_LUNCH,

	PUNTBOX_TYPE_COUNT
};

enum PuntBoxSkin_t
{
	PUNTBOX_SKIN_NORMAL = 0,
	PUNTBOX_SKIN_FLIP_INACTIVE,
	PUNTBOX_SKIN_FLIP_ACTIVE,
	PUNTBOX_SKIN_PAUSE_INACTIVE,
	PUNTBOX_SKIN_PAUSE_ACTIVE,
	PUNTBOX_SKIN_BOMB,
	PUNTBOX_SKIN_CORRUPTED,
	PUNTBOX_SKIN_VAPOR_INACTIVE,
	PUNTBOX_SKIN_VAPOR_ACTIVE,
	PUNTBOX_SKIN_LUNCH_INACTIVE,
	PUNTBOX_SKIN_LUNCH_ACTIVE,
	PUNTBOX_SKIN_INVERSION_INACTIVE,
	PUNTBOX_SKIN_INVERSION_ACTIVE,
};

void PuntBoxDropper_OnSpawnedObjectPickup( CBaseEntity *pDropper, CBaseEntity *pActivator );
void PuntBoxDropper_OnSpawnedObjectDrop( CBaseEntity *pDropper, CBaseEntity *pActivator );

bool PuntGravity_IsFlipped();
void PuntGravity_SetFlipped( bool bFlipped );
bool PuntInversion_IsActive();
void PuntInversion_SetActive( bool bActive );
ISaveRestoreBlockHandler *GetPuntSaveRestoreBlockHandler();

class CPuntBox : public CBaseAnimating
{
	friend class CPropBoxDropper;
public:
	DECLARE_CLASS( CPuntBox, CBaseAnimating );
	DECLARE_DATADESC();

	CPuntBox();

	virtual void Spawn();
	virtual void Precache();
	virtual int ObjectCaps();
	virtual int DrawDebugTextOverlays();
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual bool CreateVPhysics();
	virtual void OnPuntActivate();
	void OnPuntActivate( CBasePlayer *pPlayer );
	virtual void UpdateOnRemove();

	virtual void ConvertToBomb();

	int GetBoxType() const { return m_intBoxType; }
	bool IsToggled() const { return m_bisToggled; }
	bool IsDissolving() const { return m_bDissolving; }
	void SetBoxType( int nType );

	void ActivateCube();
	void DeactivateCube();
	void DissolveCube();
	void KillCube();

	void OnPhysGunPickup( CBasePlayer *pPlayer );
	void OnPhysGunDrop( CBasePlayer *pPlayer );

	void InputActivate( inputdata_t &inputdata ) { ActivateCube(); }
	void InputDeactivate( inputdata_t &inputdata ) { DeactivateCube(); }
	void InputDissolve( inputdata_t &inputdata );
	void InputSilentDissolve( inputdata_t &inputdata ) {}
	void InputEnablePunting( inputdata_t &inputdata );
	void InputDisablePunting( inputdata_t &inputdata );
	void InputIncrementCubeType( inputdata_t &inputdata );
	void InputKill( inputdata_t &inputdata ) { KillCube(); }
	void InputMakeCubeNormal( inputdata_t &inputdata ) { MakeCubeNormal(); }
	void InputMakeCubeFlip( inputdata_t &inputdata ) { MakeCubeFlip(); }
	void InputMakeCubePause( inputdata_t &inputdata ) { MakeCubePause(); }
	void InputMakeCubeBomb( inputdata_t &inputdata ) { MakeCubeBomb(); }
	void InputMakeCubeVapor( inputdata_t &inputdata ) { MakeCubeVapor(); }
	void InputMakeCubeLunch( inputdata_t &inputdata ) { MakeCubeLunch(); }
	void InputMakeCubeInversion( inputdata_t &inputdata ) { MakeCubeInversion(); }
	void InputSpeakState( inputdata_t &inputdata );

	void PuntboxThink();

	void MakeCubeNormal();
	void MakeCubeFlip();
	void MakeCubePause();
	void MakeCubeBomb();
	void MakeCubeVapor();
	void MakeCubeLunch();
	void MakeCubeInversion();

private:
	void ActivateVapor();
	void DeactivateVapor();
	void ToggleInversion( bool bOn );
	void ClearInversion();
	void ReleaseFlipGravity();
	void ResetFlipGravity();
	int CountActiveFlipCubes();
	void SetSkin( int nSkin ) { if ( m_nSkin != nSkin ) m_nSkin = nSkin; }
	void HitEffect( const char *pszParticle );
	static void WakeAllPuntPhysics();

	int			m_intBoxType;
	bool		m_bisToggled;
	int			m_nFlipCount;
	bool		m_bReady;
	bool		m_bDissolving;

	COutputEvent	m_OnPlayerUse;
	COutputEvent	m_OnLaserPunt;
	COutputEvent	m_OffLaserPunt;
	COutputEvent	m_OnPhysGunPunt;
	COutputEvent	m_OffPhysGunPunt;
	COutputEvent	m_OnPlayerPickup;
	COutputEvent	m_OnPhysGunPickup;
	COutputEvent	m_OnPhysGunDrop;
	COutputEvent	m_OnExplode;
	COutputEvent	m_OnFizzled;

	CHandle<CBaseAnimating>	m_hBomb;

};

#endif
