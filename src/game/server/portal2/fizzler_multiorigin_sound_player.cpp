//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: An entity which plays a multi-origin sound from all members of the fizzler
//			autolist.
//
// $NoKeywords: $
//======================================================================================//

#include "cbase.h"

#include "fizzler_multiorigin_sound_player.h"
#include "soundenvelope.h"
#include "trigger_portal_cleanser.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

BEGIN_DATADESC( FizzlerMultiOriginSoundPlayer )
	DEFINE_SOUNDPATCH( m_pSound ),
	DEFINE_FIELD( m_bMuted, FIELD_BOOLEAN ),
	DEFINE_THINKFUNC( RemoveThink )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( FizzlerMultiOriginSoundPlayer, DT_FizzlerMultiOriginSoundPlayer )
END_SEND_TABLE()

LINK_ENTITY_TO_CLASS( fizzler_multiorigin_sound_player, FizzlerMultiOriginSoundPlayer );

FizzlerMultiOriginSoundPlayer::FizzlerMultiOriginSoundPlayer()
	: m_pSound( NULL ), m_bMuted( false )
{
}

FizzlerMultiOriginSoundPlayer::~FizzlerMultiOriginSoundPlayer()
{
	if( m_pSound )
	{
		CSoundEnvelopeController& controller = CSoundEnvelopeController::GetController();
		controller.Shutdown( m_pSound );
		controller.SoundDestroy( m_pSound );
	}
}

FizzlerMultiOriginSoundPlayer* FizzlerMultiOriginSoundPlayer::Create( IRecipientFilter& filter, const char* soundName )
{
	FizzlerMultiOriginSoundPlayer* pFizzlerSoundPlayer = assert_cast<FizzlerMultiOriginSoundPlayer*>( CreateEntityByName( "fizzler_multiorigin_sound_player" ) );
	if( pFizzlerSoundPlayer )
	{
		pFizzlerSoundPlayer->Spawn();
		CSoundEnvelopeController& controller = CSoundEnvelopeController::GetController();
		pFizzlerSoundPlayer->m_pSound = controller.SoundCreate( filter, pFizzlerSoundPlayer->entindex(), soundName );
		controller.Play( pFizzlerSoundPlayer->m_pSound, VOL_NORM, PITCH_NORM );
	}

	return pFizzlerSoundPlayer;
}

void FizzlerMultiOriginSoundPlayer::Spawn()
{
	BaseClass::Spawn();

	SetThink( &FizzlerMultiOriginSoundPlayer::RemoveThink );
	SetNextThink( gpGlobals->curtime );
}

int FizzlerMultiOriginSoundPlayer::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

void FizzlerMultiOriginSoundPlayer::RemoveThink()
{
	const CUtlVector< ITriggerPortalCleanserAutoList * > &fields = CTriggerPortalCleanser::AutoList();
	if ( !fields.Count() )
	{
		UTIL_Remove( this );
		return;
	}

	bool audible = false;
	FOR_EACH_VEC( fields, i )
	{
		CTriggerPortalCleanser *field = static_cast<CTriggerPortalCleanser *>( fields[i] );
		if ( !field->IsFieldAudible() )
			continue;
		if ( gpGlobals->maxClients == 1 )
		{
			Vector mins, maxs;
			field->CollisionProp()->WorldSpaceAABB( &mins, &maxs );
			if ( !UTIL_FindClientInPVS( mins, maxs ) )
				continue;
		}
		SetAbsOrigin( field->GetAbsOrigin() );
		audible = true;
		break;
	}
	const bool shouldMute = !audible;
	if ( m_pSound && m_bMuted != shouldMute )
	{
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		if ( audible )
			controller.Play( m_pSound, VOL_NORM, PITCH_NORM );
		else
			controller.Shutdown( m_pSound );
		m_bMuted = shouldMute;
	}
	SetNextThink( gpGlobals->curtime );
}
