//========= Portal 2 cut content switches =====================================//
//
// Valve shipped Portal 2 with several development tunables replaced by
// hard-coded values (marked "FIXME: Bring this back for DLC2").
//
// This build always includes the cut content: these names are real console
// variables again instead of Valve's hard-coded retail constants.
//
//=============================================================================//
#ifndef PORTAL_CUT_CONTENT_H
#define PORTAL_CUT_CONTENT_H
#ifdef _WIN32
#pragma once
#endif


#include "convar.h"

// Defined in weapon_paintgun_shared.cpp (built into both client and server).
extern ConVar cut_paintgun_blobs_per_second;
extern ConVar cut_paintgun_max_ammo;
extern ConVar cut_paintgun_ammo_type;
extern ConVar cut_sv_can_carry_both_guns;
extern ConVar cut_sv_can_swap_guns;
extern ConVar cut_sv_can_swap_guns_anytime;

#define paintgun_blobs_per_second	( cut_paintgun_blobs_per_second.GetFloat() )
#define paintgun_max_ammo			( cut_paintgun_max_ammo.GetInt() )
#define paintgun_ammo_type			( cut_paintgun_ammo_type.GetInt() )
#define sv_can_carry_both_guns		( cut_sv_can_carry_both_guns.GetBool() )
#define sv_can_swap_guns			( cut_sv_can_swap_guns.GetBool() )
#define sv_can_swap_guns_anytime	( cut_sv_can_swap_guns_anytime.GetBool() )


#endif // PORTAL_CUT_CONTENT_H
