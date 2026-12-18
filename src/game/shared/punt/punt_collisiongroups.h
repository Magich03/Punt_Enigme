#ifndef PUNT_COLLISIONGROUPS_H
#define PUNT_COLLISIONGROUPS_H
#ifdef _WIN32
#pragma once
#endif

#include "const.h"
#include "hl2_shareddefs.h"

enum PuntCollisionGroup_t
{
	PUNT_COLLISION_GROUP_PUNTABLE = HL2COLLISION_GROUP_COMBINE_BALL_NPC + 1,
	PUNT_COLLISION_GROUP_SEMIPUNTABLE,
	PUNT_COLLISION_GROUP_UNPUNTABLE,
	PUNT_COLLISION_GROUP_BOMBBOX,
	PUNT_COLLISION_GROUP_GRATE,
	PUNT_COLLISION_GROUP_VAPOR,
	PUNT_COLLISION_GROUP_EMITTER,
	PUNT_COLLISION_GROUP_PHYSICSPROP,
	PUNT_COLLISION_GROUP_ECHO,
	PUNT_COLLISION_GROUP_LASER,
	PUNT_COLLISION_GROUP_NOPUNT_VOLUME,

	PUNT_LAST_COLLISION_GROUP
};

inline int PuntCollisionGroupFrom2023( int nGroup )
{
	if ( nGroup == 1 )
		return PUNT_COLLISION_GROUP_ECHO;
	if ( nGroup == 2 )
		return PUNT_COLLISION_GROUP_LASER;
	if ( nGroup >= 3 && nGroup <= 22 )
		return nGroup - 2;
	if ( nGroup == 23 )
		return COLLISION_GROUP_DEBRIS_BLOCK_PROJECTILE;
	if ( nGroup >= 24 && nGroup <= 31 )
		return PUNT_COLLISION_GROUP_PUNTABLE + ( nGroup - 24 );
	return COLLISION_GROUP_NONE;
}

inline int PuntShouldCollide( int collisionGroup0, int collisionGroup1 )
{
	// A no-punt volume intercepts the ECHO trace but leaves movement and lasers alone.
	if ( collisionGroup0 == PUNT_COLLISION_GROUP_NOPUNT_VOLUME )
		return collisionGroup1 == PUNT_COLLISION_GROUP_ECHO;
	if ( collisionGroup1 == PUNT_COLLISION_GROUP_NOPUNT_VOLUME )
		return collisionGroup0 == PUNT_COLLISION_GROUP_ECHO;

	int lo = collisionGroup0, hi = collisionGroup1;
	if ( lo > hi )
	{
		int t = lo; lo = hi; hi = t;
	}
	if ( lo == PUNT_COLLISION_GROUP_ECHO || hi == PUNT_COLLISION_GROUP_ECHO )
	{
		int other = ( lo == PUNT_COLLISION_GROUP_ECHO ) ? hi : lo;
		if ( other == PUNT_COLLISION_GROUP_GRATE || other == PUNT_COLLISION_GROUP_VAPOR )
			return 0;
	}
	if ( lo == PUNT_COLLISION_GROUP_LASER || hi == PUNT_COLLISION_GROUP_LASER )
	{
		int other = ( lo == PUNT_COLLISION_GROUP_LASER ) ? hi : lo;
		if ( other == PUNT_COLLISION_GROUP_VAPOR || other == PUNT_COLLISION_GROUP_EMITTER )
			return 0;
	}
	if ( lo == PUNT_COLLISION_GROUP_ECHO || hi == PUNT_COLLISION_GROUP_ECHO ||
		 lo == PUNT_COLLISION_GROUP_LASER || hi == PUNT_COLLISION_GROUP_LASER )
	{
		int other = ( hi == PUNT_COLLISION_GROUP_ECHO || hi == PUNT_COLLISION_GROUP_LASER ) ? lo : hi;
		if ( other == COLLISION_GROUP_DEBRIS || other == COLLISION_GROUP_DEBRIS_TRIGGER )
			return 1;
		if ( other == COLLISION_GROUP_INTERACTIVE )
			return 0;
	}
	if ( lo == PUNT_COLLISION_GROUP_VAPOR || hi == PUNT_COLLISION_GROUP_VAPOR )
	{
		int other = ( lo == PUNT_COLLISION_GROUP_VAPOR ) ? hi : lo;
		switch ( other )
		{
		case PUNT_COLLISION_GROUP_PUNTABLE:
			return 1;
		case PUNT_COLLISION_GROUP_VAPOR:
		case PUNT_COLLISION_GROUP_PHYSICSPROP:
		case PUNT_COLLISION_GROUP_SEMIPUNTABLE:
		case PUNT_COLLISION_GROUP_BOMBBOX:
		case PUNT_COLLISION_GROUP_GRATE:
		case COLLISION_GROUP_PLAYER:
		case COLLISION_GROUP_PLAYER_MOVEMENT:
			return 0;
		}
	}
	return -1;
}

#endif
