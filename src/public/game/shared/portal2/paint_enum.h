#ifndef PAINT_ENUM_H
#define PAINT_ENUM_H

//=============================================================================
// Paint Power Type Constants
// Note: This ordering is currently used for priority when determining the
//		 active paint power, so keep that in mind when modifying it.
//=============================================================================
enum PaintPowerType
{
	BOUNCE_POWER,
	REFLECT_POWER,
	SPEED_POWER,

	// Add new powers here
	PORTAL_POWER,
	STICK_POWER,		// adhesion gel, cut from retail (2010 beta); NO_POWER is 5 here (4 in retail)


	NO_POWER,
	PAINT_POWER_TYPE_COUNT = NO_POWER,		// Note: Do not change this. We almost always
	PAINT_POWER_TYPE_COUNT_PLUS_NO_POWER,	// just want the actual number of powers, but		
	// in PaintPowerUser the array of deactivating		
	// powers has an extra slot, so we don't have to		
	// branch to queue up the active power for
	// deactivation (the active power can be NO_POWER).
	INVALID_PAINT_POWER
};

//=============================================================================
// Paint type numbers used by maps and entity I/O (PaintType keyvalues,
// ChangePaintType/SetPaint inputs) keep the retail meaning: 0 bounce,
// 1 reflect, 2 speed, 3 portal, 4 erase. Cut-content builds add 5 = stick.
//=============================================================================
inline PaintPowerType PaintPowerTypeFromMapValue( int nValue )
{
	if ( nValue == 4 )
		return NO_POWER;
	if ( nValue == 5 )
		return STICK_POWER;
	return ( nValue >= 0 && nValue <= NO_POWER ) ? static_cast< PaintPowerType >( nValue ) : NO_POWER;
}

#endif // PAINT_ENUM_H
