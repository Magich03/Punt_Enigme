//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: a line occluder of the Fog of War (one horizontal slice of a tri soup).
//
// Rebuilt from the CodeView type records in lib/public/fow.lib (tools/codeview_types.py): the
// layout (32 bytes) and the member functions match the compiled library, which implements them.
//
//=====================================================================================//

#ifndef FOW_LINEOCCLUDER_H
#define FOW_LINEOCCLUDER_H
#if defined( COMPILER_MSVC )
#pragma once
#endif

#include "mathlib/vector2d.h"
#include "fow_2dplane.h"

class CFoW;
class CFoW_Viewer;

class CFoW_LineOccluder
{
public:
	CFoW_LineOccluder( float bx, float by, float ex, float ey, Vector2D &vNormal, int nSliceNum );
	CFoW_LineOccluder( Vector2D &vStart, Vector2D &vEnd, CFOW_2DPlane &Plane, int nSliceNum );

	Vector2D	&GetStart( );
	Vector2D	&GetEnd( );
	Vector2D	GetPlaneNormal( );
	float		GetPlaneDistance( );
	int			GetSliceNum( );

	void		ObstructViewer( CFoW *pFoW, CFoW_Viewer *pViewer );

private:
	Vector2D		m_vStart;
	Vector2D		m_vEnd;
	CFOW_2DPlane	m_Plane;
	int				m_nSliceNum;
};

#endif // FOW_LINEOCCLUDER_H
