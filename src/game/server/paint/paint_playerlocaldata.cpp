#include "cbase.h"
#include "paint_playerlocaldata.h"

#include "tier0/memdbgon.h"

BEGIN_SEND_TABLE_NOBASE( CPaintPlayerLocalData, DT_PaintLocal )
	SendPropArray3( SENDINFO_ARRAY3( m_nChallengeStat ), SendPropInt( SENDINFO_ARRAY( m_nChallengeStat ) ) ),
	SendPropFloat( SENDINFO( m_flLevelStartTime ), 0, SPROP_NOSCALE ),
END_SEND_TABLE()

BEGIN_SIMPLE_DATADESC( CPaintPlayerLocalData )
	DEFINE_ARRAY( m_nChallengeStat, FIELD_INTEGER, PAINT_CHALLENGE_TOTAL ),
	DEFINE_FIELD( m_flLevelStartTime, FIELD_TIME ),
END_DATADESC()

CPaintPlayerLocalData::CPaintPlayerLocalData()
{
	Reset( 0.0f );
}

void CPaintPlayerLocalData::Reset( float flStartTime )
{
	for ( int i = 0; i < PAINT_CHALLENGE_TOTAL; ++i )
	{
		m_nChallengeStat.Set( i, 0 );
	}
	m_flLevelStartTime = flStartTime;
}
