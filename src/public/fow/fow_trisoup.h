//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: a collection of triangles that the Fog of War cuts into line occluders per slice.
//
// Rebuilt from the CodeView type records in lib/public/fow.lib (tools/codeview_types.py): the
// layout (20 bytes) and the member functions match the compiled library, which implements them.
//
//=====================================================================================//

#ifndef FOW_TRISOUP_H
#define FOW_TRISOUP_H
#if defined( COMPILER_MSVC )
#pragma once
#endif

#include "utlvector.h"
#include "mathlib/vector.h"

class CFoW;
class CFoW_LineOccluder;

class CFoW_TriSoupCollection
{
public:
	CFoW_TriSoupCollection( unsigned nID );
	~CFoW_TriSoupCollection( );

	void				Clear( );
	void				AddTri( CFoW *pFoW, Vector &vPointA, Vector &vPointB, Vector &vPointC );
	void				RepopulateOccluders( CFoW *pFoW );

	int					GetNumOccluders( );
	CFoW_LineOccluder	*GetOccluder( int nIndex );

private:
	int					HorizontalSplitTri( Vector *pInVerts, int nNumInVerts, Vector *pOutVerts, float flBottomZ, float flTopZ );

	CUtlVector< CFoW_LineOccluder * >	m_Occluders;
};

#endif // FOW_TRISOUP_H
