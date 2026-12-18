//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: a 2D plane (line) used by the Fog of War line occluders.
//
// Rebuilt from the CodeView type records in lib/public/fow.lib (tools/codeview_types.py): the
// layout (12 bytes) and the member functions match the compiled library, which implements them.
//
//=====================================================================================//

#ifndef FOW_2DPLANE_H
#define FOW_2DPLANE_H
#if defined( COMPILER_MSVC )
#pragma once
#endif

#include "mathlib/vector2d.h"

class CFOW_2DPlane
{
public:
	CFOW_2DPlane( );
	CFOW_2DPlane( float flDistance, Vector2D &vNormal );
	CFOW_2DPlane( float x1, float y1, Vector2D &vNormal );
	CFOW_2DPlane( float x1, float y1, float x2, float y2 );

	void		Init( float x1, float y1, Vector2D &vNormal );
	void		Init( float x1, float y1, float x2, float y2 );

	Vector2D	&GetNormal( );
	float		GetDistance( );

	bool		PointInFront( float x, float y );
	float		DistanceFrom( float x, float y );
	float		DistanceFromLineStart( float x1, float y1, float x2, float y2 );
	float		DistanceFromRay( float x1, float y1, float x2, float y2 );

private:
	Vector2D	m_vNormal;
	float		m_flDistance;
};

#endif // FOW_2DPLANE_H
