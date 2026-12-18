//============== Copyright © Valve Corporation, All rights reserved. =================//
//
// Entities which paint brushes that intersect with specified sphere
//
//=====================================================================================//
#ifndef PAINT_SPHERE_H
#define PAINT_SPHERE_H

#ifdef _WIN32
#pragma once
#endif

#include "paint_color_manager.h"

class CPaintSphere : public CPointEntity
{
public:
	DECLARE_CLASS( CPaintSphere, CPointEntity );
	DECLARE_DATADESC();
	// Map paint type numbers keep the retail meaning (4 = erase, 5 = stick); see paint_enum.h.
	virtual bool KeyValue( const char *szKeyName, const char *szValue )
	{
		if ( FStrEq( szKeyName, "paint_type" ) )
		{
			m_nPaintType = PaintPowerTypeFromMapValue( atoi( szValue ) );
			return true;
		}
		return BaseClass::KeyValue( szKeyName, szValue );
	}
	using BaseClass::KeyValue;

	CPaintSphere();

	void Paint( inputdata_t &inputdata );
private:
	PaintPowerType m_nPaintType;
	float m_flSphereRadius;
	float m_flAlphaPercent;
};

#endif
