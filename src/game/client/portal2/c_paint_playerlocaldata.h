#ifndef C_PAINT_PLAYERLOCALDATA_H
#define C_PAINT_PLAYERLOCALDATA_H
#ifdef _WIN32
#pragma once
#endif

#include "dt_recv.h"
#include "paint_shareddefs.h"

EXTERN_RECV_TABLE( DT_PaintLocal );

class C_PaintPlayerLocalData
{
public:
	DECLARE_CLASS_NOBASE( C_PaintPlayerLocalData );
	DECLARE_EMBEDDED_NETWORKVAR();

	C_PaintPlayerLocalData();

	int		m_nChallengeStat[ PAINT_CHALLENGE_TOTAL ];
	float	m_flLevelStartTime;

	Vector	m_Up;
	bool	m_PaintPowerHudInfoValidity[ PAINT_POWER_TYPE_COUNT ];
	Vector	m_PaintPowerHudInfoPosition[ PAINT_POWER_TYPE_COUNT ];
	Vector	m_PaintPowerHudInfoNormal[ PAINT_POWER_TYPE_COUNT ];
};

#endif // C_PAINT_PLAYERLOCALDATA_H
