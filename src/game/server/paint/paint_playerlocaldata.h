#ifndef PAINT_PLAYERLOCALDATA_H
#define PAINT_PLAYERLOCALDATA_H
#ifdef _WIN32
#pragma once
#endif

#include "networkvar.h"
#include "paint_shareddefs.h"

class CPaintPlayerLocalData
{
public:
	DECLARE_SIMPLE_DATADESC();
	DECLARE_CLASS_NOBASE( CPaintPlayerLocalData );
	DECLARE_EMBEDDED_NETWORKVAR();

	CPaintPlayerLocalData();

	void Reset( float flStartTime );

	CNetworkArray( int, m_nChallengeStat, PAINT_CHALLENGE_TOTAL );
	CNetworkVar( float, m_flLevelStartTime );
};

EXTERN_SEND_TABLE( DT_PaintLocal );

#endif // PAINT_PLAYERLOCALDATA_H
