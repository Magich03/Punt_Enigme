//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Client side implementation of CBaseCombatWeapon.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_combatweaponworldclone.h"
#include "clientalphaproperty.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef PUNT
// where the world model of the gun sits relative to the hand (forward, left, up) and how it is turned
static ConVar punt_w_gun_x( "punt_w_gun_x", "4", FCVAR_CHEAT );
static ConVar punt_w_gun_y( "punt_w_gun_y", "0", FCVAR_CHEAT );
static ConVar punt_w_gun_z( "punt_w_gun_z", "1", FCVAR_CHEAT );
static ConVar punt_w_gun_pitch( "punt_w_gun_pitch", "0", FCVAR_CHEAT );
static ConVar punt_w_gun_yaw( "punt_w_gun_yaw", "90", FCVAR_CHEAT );
static ConVar punt_w_gun_roll( "punt_w_gun_roll", "0", FCVAR_CHEAT );
#endif


C_CombatWeaponClone::C_CombatWeaponClone( CBaseCombatWeapon *pWeaponParent ) 
: m_pWeaponParent( pWeaponParent ) 
{
	InitializeAsClientEntity( m_pWeaponParent->GetWorldModel(), false );
}

C_CombatWeaponClone::~C_CombatWeaponClone( void )
{
	m_pWeaponParent->NotifyWorldModelCloneReleased();
}

IClientModelRenderable*	C_CombatWeaponClone::GetClientModelRenderable()
{
	if ( !m_bReadyToDraw )
		return 0;

	if ( m_pWeaponParent->IsFirstPersonSpectated() || !m_pWeaponParent->GetClientModelRenderable() ) //weapons have some first-person spectating logic that this hooks into
		return NULL;

	UpdateClone();
	return BaseClass::GetClientModelRenderable();
}

int C_CombatWeaponClone::DrawModel( int flags, const RenderableInstance_t &instance )
{
	UpdateClone();
	VPROF_INCREMENT_COUNTER("PORTAL GUN", 1);

	return BaseClass::DrawModel( flags, instance );
}

bool C_CombatWeaponClone::ShouldSuppressForSplitScreenPlayer( int nSlot )
{
	if ( BaseClass::ShouldSuppressForSplitScreenPlayer( nSlot ) )
		return true;

	// this keeps us from drawing in the main viewmodel view
	C_BasePlayer *pOwner = ToBasePlayer( m_pWeaponParent->GetOwner() );
	if ( pOwner && C_BasePlayer::IsLocalPlayer( pOwner ) )
	{
		if  ( pOwner->ShouldSuppressForSplitScreenPlayer( nSlot ) )
			return true;
	}

	return false;
}

bool C_CombatWeaponClone::ShouldDraw( void )
{						  
	// this keeps us from drawing in the main viewmodel view
	C_BasePlayer *pOwner = ToBasePlayer( m_pWeaponParent->GetOwner() );
	if ( pOwner && C_BasePlayer::IsLocalPlayer( pOwner ) )
	{
		if  ( !pOwner->ShouldDraw() )
			return false;
	}

	return m_pWeaponParent->ShouldDrawThisOrWorldModelClone() && m_pWeaponParent->GetOwner() && !m_pWeaponParent->IsDormant() && BaseClass::ShouldDraw();
}

bool C_CombatWeaponClone::SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )
{
	UpdateClone();
	int iBoneIndex = m_nWeaponBoneIndex;
	m_nWeaponBoneIndex = -1; //need to make sure we don't override GetRenderOrigin() and GetRenderAngles() if we need to compute bone transforms
	bool bRet = BaseClass::SetupBones( pBoneToWorldOut, nMaxBones, boneMask, currentTime );
	m_nWeaponBoneIndex = iBoneIndex;
	return bRet;
}

//----------------------------------------------------------------------------
// Sets stencil for both fast- and slow- path rendering
//----------------------------------------------------------------------------
bool C_CombatWeaponClone::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	return m_pWeaponParent->ComputeStencilState( pStencilState );
}

void C_CombatWeaponClone::UpdateClone( void )
{
	if( m_nLastUpdatedWorldModelClone != gpGlobals->tickcount )
	{
		m_nLastUpdatedWorldModelClone = gpGlobals->tickcount;

		//SetParent( m_pWeaponParent );
		SetParent( m_pWeaponParent->GetMoveParent(), m_pWeaponParent->GetParentAttachment() );
		SetLocalOrigin( m_pWeaponParent->GetLocalOrigin() );
		SetLocalAngles( m_pWeaponParent->GetLocalAngles() );
		SetCycle( m_pWeaponParent->GetCycle() );
		SetEffects( m_pWeaponParent->GetEffects() );
		m_flAnimTime = m_pWeaponParent->m_flAnimTime;
		SetBody( m_pWeaponParent->GetBody() );
		SetSkin( m_pWeaponParent->GetSkin() );
		SetPlaybackRate( m_pWeaponParent->GetPlaybackRate() );

		if( GetModelIndex() != m_pWeaponParent->GetWorldModelIndex() )
		{
			SetModelIndex( m_pWeaponParent->GetWorldModelIndex() );
			m_nWeaponBoneIndex = LookupBone( "weapon_bone" );
		}

		CStudioHdr *pStudioHdr = GetModelPtr();
		if ( pStudioHdr && m_pWeaponParent->GetSequence() >= pStudioHdr->GetNumSeq() )
		{
			SetSequence( 0 );
		}
		else
		{
			SetSequence( m_pWeaponParent->GetSequence() );
		}

		CClientAlphaProperty *pAlphaProp = AlphaProp();
		CClientAlphaProperty *pParentAlphaProp = m_pWeaponParent->AlphaProp();

		pAlphaProp->SetAlphaModulation( pParentAlphaProp->GetAlphaModulation() );
		pAlphaProp->SetFade( pParentAlphaProp->GetGlobalFadeScale(), pParentAlphaProp->GetMinFadeDist(), pParentAlphaProp->GetMaxFadeDist() );

		if( m_nWeaponBoneIndex >= 0 )
		{
			GetBonePosition( m_nWeaponBoneIndex, m_vWeaponBonePosition, m_qWeaponBoneAngle );
		}
	}
}

#ifdef PUNT
// w_puntgun shares no bone with Daniel, so bone merging leaves it at the carrier's feet.
// Put it in his right hand, pointing where he looks. Only the co-op partner sees this.
bool C_CombatWeaponClone::UpdateCarriedInHand( void )
{
	C_BasePlayer *pOwner = ToBasePlayer( m_pWeaponParent->GetOwner() );
	const int nHand = pOwner ? pOwner->LookupBone( "daniel_arm_r_hand" ) : -1;
	if ( nHand < 0 )
		return false;

	QAngle angHand;
	pOwner->GetBonePosition( nHand, m_vCarriedOrigin, angHand );

	Vector vecForward, vecRight, vecUp;
	AngleVectors( pOwner->EyeAngles(), &vecForward, &vecRight, &vecUp );
	m_vCarriedOrigin += vecForward * punt_w_gun_x.GetFloat() - vecRight * punt_w_gun_y.GetFloat() + vecUp * punt_w_gun_z.GetFloat();

	matrix3x4_t matEye, matOffset, matGun;
	AngleMatrix( pOwner->EyeAngles(), matEye );
	AngleMatrix( QAngle( punt_w_gun_pitch.GetFloat(), punt_w_gun_yaw.GetFloat(), punt_w_gun_roll.GetFloat() ), matOffset );
	ConcatTransforms( matEye, matOffset, matGun );
	MatrixAngles( matGun, m_angCarriedAngles );
	return true;
}
#endif

const Vector& C_CombatWeaponClone::GetRenderOrigin( void )
{
#ifdef PUNT
	if ( UpdateCarriedInHand() )
		return m_vCarriedOrigin;
#endif
	if( m_nWeaponBoneIndex >= 0 )
	{
		return m_vWeaponBonePosition;
	}
	return BaseClass::GetRenderOrigin();
}

const QAngle& C_CombatWeaponClone::GetRenderAngles( void )
{
#ifdef PUNT
	if ( UpdateCarriedInHand() )
		return m_angCarriedAngles;
#endif
	if( m_nWeaponBoneIndex >= 0 )
	{
		return m_qWeaponBoneAngle;
	}
	return BaseClass::GetRenderAngles();
}

CBaseCombatWeapon *C_CombatWeaponClone::MyCombatWeaponPointer( void ) 
{ 
	return m_pWeaponParent; 
}