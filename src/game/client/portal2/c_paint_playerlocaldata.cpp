#include "cbase.h"
#include "c_paint_playerlocaldata.h"

#include "tier0/memdbgon.h"

BEGIN_RECV_TABLE_NOBASE( C_PaintPlayerLocalData, DT_PaintLocal )
	RecvPropArray3( RECVINFO_ARRAY( m_nChallengeStat ), RecvPropInt( RECVINFO( m_nChallengeStat[0] ) ) ),
	RecvPropFloat( RECVINFO( m_flLevelStartTime ) ),
END_RECV_TABLE()

C_PaintPlayerLocalData::C_PaintPlayerLocalData()
{
	for ( int i = 0; i < PAINT_CHALLENGE_TOTAL; ++i )
	{
		m_nChallengeStat[i] = 0;
	}
	m_flLevelStartTime = 0.0f;
	m_Up.Init( 0.0f, 0.0f, 1.0f );
	for ( int i = 0; i < PAINT_POWER_TYPE_COUNT; ++i )
	{
		m_PaintPowerHudInfoValidity[i] = false;
		m_PaintPowerHudInfoPosition[i].Init();
		m_PaintPowerHudInfoNormal[i].Init();
	}
}
