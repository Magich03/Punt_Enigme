#include "cbase.h"
#include "paint_player_shared.h"

#ifdef CLIENT_DLL
#include "c_paint_player.h"
#else
#include "paint_player.h"
#endif

#include "tier0/memdbgon.h"

CPaint_Player *ToPaintPlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return dynamic_cast< CPaint_Player * >( pEntity );
}

const char *GetPaintChallengeName( PaintChallengeType nType )
{
	switch ( nType )
	{
	case PAINT_CHALLENGE_PAINT:
		return "paint";
	case PAINT_CHALLENGE_STEPS:
		return "steps";
	case PAINT_CHALLENGE_TIME:
		return "time";
	default:
		return "none";
	}
}

int GetPaintChallengeValue( const CPaint_Player *pPlayer, PaintChallengeType nType )
{
	if ( !pPlayer || nType <= PAINT_CHALLENGE_NONE || nType >= PAINT_CHALLENGE_TOTAL )
		return 0;

	return pPlayer->GetChallengeStat( nType );
}
