//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
#include "cbase.h"

#include "vcollide_parse_private.h"

#include "tier1/strtools.h" 
#include "vphysics/constraints.h"
#include "vphysics/vehicles.h"
#include "vphysics/collision_set.h"
#include "filesystem_helpers.h"
#include "bspfile.h"
#include "utlbuffer.h"
#include <ctype.h>
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static void ReadVector( const char *pString, Vector& out )
{
	float x, y, z;
	sscanf( pString, "%f %f %f", &x, &y, &z );
	out[0] = x;
	out[1] = y;
	out[2] = z;
}

static void ReadAngles( const char *pString, QAngle& out )
{
	float x, y, z;
	sscanf( pString, "%f %f %f", &x, &y, &z );
	out[0] = x;
	out[1] = y;
	out[2] = z;
}

static void ReadVector4D( const char *pString, Vector4D& out )
{
	float x, y, z, w;
	sscanf( pString, "%f %f %f %f", &x, &y, &z, &w );
	out[0] = x;
	out[1] = y;
	out[2] = z;
	out[3] = w;
}

class CVPhysicsParse : public IVPhysicsKeyParser
{
public:
				~CVPhysicsParse() {}

				CVPhysicsParse( const char *pKeyData );
	void		NextBlock( void );

	const char *GetCurrentBlockName( void );
	bool		Finished( void );
	void		ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler );
	void		SkipBlock( void ) { ParseCustom(NULL, NULL); }

private:
	void		ParseVehicleAxle( vehicle_axleparams_t &axle );
	void		ParseVehicleWheel( vehicle_wheelparams_t &wheel );
	void		ParseVehicleSuspension( vehicle_suspensionparams_t &suspension );
	void		ParseVehicleBody( vehicle_bodyparams_t &body );
	void		ParseVehicleEngine( vehicle_engineparams_t &engine );
	void		ParseVehicleEngineBoost( vehicle_engineparams_t &engine );
	void		ParseVehicleSteering( vehicle_steeringparams_t &steering );

	const char *m_pText;
	char m_blockName[MAX_KEYVALUE];
};


CVPhysicsParse::CVPhysicsParse( const char *pKeyData )
{
	m_pText = pKeyData;
	NextBlock();
}

void CVPhysicsParse::NextBlock( void )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( !Q_strcmp(value, "{") )
		{
			V_strcpy_safe( m_blockName, key );
			return;
		}
	}
}


const char *CVPhysicsParse::GetCurrentBlockName( void )
{
	if ( m_pText )
		return m_blockName;

	return NULL;
}


bool CVPhysicsParse::Finished( void )
{
	if ( m_pText )
		return false;

	return true;
}


void CVPhysicsParse::ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	key[0] = 0;

	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pSolid );
	}
	else
	{
		memset( pSolid, 0, sizeof(*pSolid) );
	}
	
	// disable these until the ragdoll is created
	pSolid->params.enableCollisions = false;

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "index" ) )
		{
			pSolid->index = atoi(value);
		}
		else if ( !Q_stricmp( key, "name" ) )
		{
			Q_strncpy( pSolid->name, value, sizeof(pSolid->name) );
		}
		else if ( !Q_stricmp( key, "parent" ) )
		{
			Q_strncpy( pSolid->parent, value, sizeof(pSolid->parent) );
		}
		else if ( !Q_stricmp( key, "surfaceprop" ) )
		{
			Q_strncpy( pSolid->surfaceprop, value, sizeof(pSolid->surfaceprop) );
		}
		else if ( !Q_stricmp( key, "mass" ) )
		{
			pSolid->params.mass = atof(value);
		}
		else if ( !Q_stricmp( key, "massCenterOverride" ) )
		{
			ReadVector( value, pSolid->massCenterOverride );
			pSolid->params.massCenterOverride = &pSolid->massCenterOverride;
		}
		else if ( !Q_stricmp( key, "inertia" ) )
		{
			pSolid->params.inertia = atof(value);
		}
		else if ( !Q_stricmp( key, "damping" ) )
		{
			pSolid->params.damping = atof(value);
		}
		else if ( !Q_stricmp( key, "rotdamping" ) )
		{
			pSolid->params.rotdamping = atof(value);
		}
		else if ( !Q_stricmp( key, "volume" ) )
		{
			pSolid->params.volume = atof(value);
		}
		else if ( !Q_stricmp( key, "drag" ) )
		{
			pSolid->params.dragCoefficient = atof(value);
		}
		else if ( !Q_stricmp( key, "rollingdrag" ) )
		{
			//pSolid->params.rollingDrag = atof(value);
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pSolid, key, value );
			}
		}
	}
}

void CVPhysicsParse::ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pConstraint );
	}
	else
	{
		memset( pConstraint, 0, sizeof(*pConstraint) );
		pConstraint->childIndex = -1;
		pConstraint->parentIndex = -1;
	}

	// BUGBUG: xmin/xmax, ymin/ymax, zmin/zmax specify clockwise rotations.  
	// BUGBUG: HL rotations are counter-clockwise, so reverse these limits at some point!!!
	pConstraint->useClockwiseRotations = true;

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "parent" ) )
		{
			pConstraint->parentIndex = atoi( value );
		}
		else if ( !Q_stricmp( key, "child" ) )
		{
			pConstraint->childIndex = atoi( value );
		}
		else if ( !Q_stricmp( key, "xmin" ) )
		{
			pConstraint->axes[0].minRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "xmax" ) )
		{
			pConstraint->axes[0].maxRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "xfriction" ) )
		{
			pConstraint->axes[0].angularVelocity = 0;
			pConstraint->axes[0].torque = atof( value );
		}
		else if ( !Q_stricmp( key, "ymin" ) )
		{
			pConstraint->axes[1].minRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "ymax" ) )
		{
			pConstraint->axes[1].maxRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "yfriction" ) )
		{
			pConstraint->axes[1].angularVelocity = 0;
			pConstraint->axes[1].torque = atof( value );
		}
		else if ( !Q_stricmp( key, "zmin" ) )
		{
			pConstraint->axes[2].minRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "zmax" ) )
		{
			pConstraint->axes[2].maxRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "zfriction" ) )
		{
			pConstraint->axes[2].angularVelocity = 0;
			pConstraint->axes[2].torque = atof( value );
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pConstraint, key, value );
			}
		}
	}
}


void CVPhysicsParse::ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	pFluid->index = -1;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFluid );
	}
	else
	{
		memset( pFluid, 0, sizeof(*pFluid) );
		// HACKHACK: This is a reasonable default even though it is hardcoded
		strcpy( pFluid->surfaceprop, "water" );
	}

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "index" ) )
		{
			pFluid->index = atoi( value );
		}
		else if ( !Q_stricmp( key, "damping" ) )
		{
			pFluid->params.damping = atof( value );
		}
		else if ( !Q_stricmp( key, "surfaceplane" ) )
		{
			ReadVector4D( value, pFluid->params.surfacePlane );
		}
		else if ( !Q_stricmp( key, "currentvelocity" ) )
		{
			ReadVector( value, pFluid->params.currentVelocity );
		}
		else if ( !Q_stricmp( key, "contents" ) )
		{
			pFluid->params.contents = atoi( value );
		}
		else if ( !Q_stricmp( key, "surfaceprop" ) )
		{
			Q_strncpy( pFluid->surfaceprop, value, sizeof(pFluid->surfaceprop) );
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pFluid, key, value );
			}
		}
	}
}

void CVPhysicsParse::ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		int propIndex = physprops->GetSurfaceIndex( key );
		int tableIndex = atoi(value);
		if ( tableIndex < 128 )
		{
			table[tableIndex] = propIndex;
		}
	}
}

void CVPhysicsParse::ParseVehicleAxle( vehicle_axleparams_t &axle )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	memset( &axle, 0, sizeof(axle) );
	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;

		// parse subchunks
		if ( value[0] == '{' )
		{
			if ( !Q_stricmp( key, "wheel" ) )
			{
				ParseVehicleWheel( axle.wheels );
			}
			else if ( !Q_stricmp( key, "suspension" ) )
			{
				ParseVehicleSuspension( axle.suspension );
			}
			else
			{
				SkipBlock();
			}
		}
		else if ( !Q_stricmp( key, "offset" ) )
		{
			ReadVector( value, axle.offset );
		}
		else if ( !Q_stricmp( key, "wheeloffset" ) )
		{
			ReadVector( value, axle.wheelOffset );
		}
		else if ( !Q_stricmp( key, "torquefactor" ) )
		{
			axle.torqueFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "brakefactor" ) )
		{
			axle.brakeFactor = atof( value );
		}
	}
}

void CVPhysicsParse::ParseVehicleWheel( vehicle_wheelparams_t &wheel )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		
		if ( !Q_stricmp( key, "radius" ) )
		{
			wheel.radius = atof( value );
		}
		else if ( !Q_stricmp( key, "mass" ) )
		{
			wheel.mass = atof( value );
		}
		else if ( !Q_stricmp( key, "inertia" ) )
		{
			wheel.inertia = atof( value );
		}
		else if ( !Q_stricmp( key, "damping" ) )
		{
			wheel.damping = atof( value );
		}
		else if ( !Q_stricmp( key, "rotdamping" ) )
		{
			wheel.rotdamping = atof( value );
		}
		else if ( !Q_stricmp( key, "frictionscale" ) )
		{
			wheel.frictionScale = atof( value );
		}
		else if ( !Q_stricmp( key, "material" ) )
		{
			wheel.materialIndex = physprops->GetSurfaceIndex( value );
		}
		else if ( !Q_stricmp( key, "skidmaterial" ) )
		{
			wheel.skidMaterialIndex = physprops->GetSurfaceIndex( value );
		}
		else if ( !Q_stricmp( key, "brakematerial" ) )
		{
			wheel.brakeMaterialIndex = physprops->GetSurfaceIndex( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleSuspension( vehicle_suspensionparams_t &suspension )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		
		if ( !Q_stricmp( key, "springconstant" ) )
		{
			suspension.springConstant = atof( value );
		}
		else if ( !Q_stricmp( key, "springdamping" ) )
		{
			suspension.springDamping = atof( value );
		}
		else if ( !Q_stricmp( key, "stabilizerconstant" ) )
		{
			suspension.stabilizerConstant = atof( value );
		}
		else if ( !Q_stricmp( key, "springdampingcompression" ) )
		{
			suspension.springDampingCompression = atof( value );
		}
		else if ( !Q_stricmp( key, "maxbodyforce" ) )
		{
			suspension.maxBodyForce = atof( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleBody( vehicle_bodyparams_t &body )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		
		if ( !Q_stricmp( key, "massCenterOverride" ) )
		{
			ReadVector( value, body.massCenterOverride );
		}
		else if ( !Q_stricmp( key, "addgravity" ) )
		{
			body.addGravity = atof( value );
		}
		else if ( !Q_stricmp( key, "maxAngularVelocity" ) )
		{
			body.maxAngularVelocity = atof( value );
		}
		else if ( !Q_stricmp( key, "massOverride" ) )
		{
			body.massOverride = atof( value );
		}
		else if ( !Q_stricmp( key, "tiltforce" ) )
		{
			body.tiltForce = atof( value );
		}
		else if ( !Q_stricmp( key, "tiltforceheight" ) )
		{
			body.tiltForceHeight = atof( value );
		}
		else if ( !Q_stricmp( key, "countertorquefactor" ) )
		{
			body.counterTorqueFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "keepuprighttorque" ) )
		{
			body.keepUprightTorque = atof( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleEngineBoost( vehicle_engineparams_t &engine )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		// parse subchunks
		if ( !Q_stricmp( key, "force" ) )
		{
			engine.boostForce = atof( value );
		}
		else if ( !Q_stricmp( key, "duration" ) )
		{
			engine.boostDuration = atof( value );
		}
		else if ( !Q_stricmp( key, "delay" ) )
		{
			engine.boostDelay = atof( value );
		}
		else if ( !Q_stricmp( key, "maxspeed" ) )
		{
			engine.boostMaxSpeed = atof( value );
		}
		else if ( !Q_stricmp( key, "torqueboost" ) )
		{
			engine.torqueBoost = atoi( value ) != 0 ? true : false;
		}
	}
}

void CVPhysicsParse::ParseVehicleEngine( vehicle_engineparams_t &engine )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		// parse subchunks
		if ( value[0] == '{' )
		{
			if ( !Q_stricmp( key, "boost" ) )
			{
				ParseVehicleEngineBoost( engine );
			}
			else
			{
				SkipBlock();
			}
		}
		else if ( !Q_stricmp( key, "gear" ) )
		{
			engine.gearRatio[engine.gearCount] = atof( value );
			engine.gearCount++;
		}
		else if ( !Q_stricmp( key, "horsepower" ) )
		{
			engine.horsepower = atof( value );
		}
		else if ( !Q_stricmp( key, "maxSpeed" ) )
		{
			engine.maxSpeed = atof( value );
		}
		else if ( !Q_stricmp( key, "maxReverseSpeed" ) )
		{
			engine.maxRevSpeed = atof( value );
		}
		else if ( !Q_stricmp( key, "axleratio" ) )
		{
			engine.axleRatio = atof( value );
		}
		else if ( !Q_stricmp( key, "maxRPM" ) )
		{
			engine.maxRPM = atof( value );
		}
		else if ( !Q_stricmp( key, "throttleTime" ) )
		{
			engine.throttleTime = atof( value );
		}
		else if ( !Q_stricmp( key, "AutoTransmission" ) )
		{
			engine.isAutoTransmission = atoi( value ) != 0 ? true : false;
		}
		else if ( !Q_stricmp( key, "shiftUpRPM" ) )
		{
			engine.shiftUpRPM = atof( value );
		}
		else if ( !Q_stricmp( key, "shiftDownRPM" ) )
		{
			engine.shiftDownRPM = atof( value );
		}
		else if ( !Q_stricmp( key, "autobrakeSpeedGain" ) )
		{
			engine.autobrakeSpeedGain = atof( value );
		}
		else if ( !Q_stricmp( key, "autobrakeSpeedFactor" ) )
		{
			engine.autobrakeSpeedFactor = atof( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleSteering( vehicle_steeringparams_t &steering )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		// parse subchunks
		if ( !Q_stricmp( key, "degreesSlow" ) )
		{
			steering.degreesSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "degreesFast" ) )
		{
			steering.degreesFast = atof( value );
		}
		else if ( !Q_stricmp( key, "degreesBoost" ) )
		{
			steering.degreesBoost = atof( value );
		}
		else if ( !Q_stricmp( key, "fastcarspeed" ) )
		{
			steering.speedFast = atof( value );
		}
		else if ( !Q_stricmp( key, "slowcarspeed" ) )
		{
			steering.speedSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "slowsteeringrate" ) )
		{
			steering.steeringRateSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "faststeeringrate" ) )
		{
			steering.steeringRateFast = atof( value );
		}
		else if ( !Q_stricmp( key, "steeringRestRateSlow" ) )
		{
			steering.steeringRestRateSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "steeringRestRateFast" ) )
		{
			steering.steeringRestRateFast = atof( value );
		}
		else if ( !Q_stricmp( key, "throttleSteeringRestRateFactor" ) )
		{
			steering.throttleSteeringRestRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "boostSteeringRestRateFactor" ) )
		{
			steering.boostSteeringRestRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "boostSteeringRateFactor" ) )
		{
			steering.boostSteeringRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "steeringExponent" ) )
		{
			steering.steeringExponent = atof( value );
		}
		else if ( !Q_stricmp( key, "turnThrottleReduceSlow" ) )
		{
			steering.turnThrottleReduceSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "turnThrottleReduceFast" ) )
		{
			steering.turnThrottleReduceFast = atof( value );
		}
		else if ( !Q_stricmp( key, "brakeSteeringRateFactor" ) )
		{
			steering.brakeSteeringRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "powerSlideAccel" ) )
		{
			steering.powerSlideAccel = atof( value );
		}
		else if ( !Q_stricmp( key, "skidallowed" ) )
		{
			steering.isSkidAllowed = atoi( value ) != 0 ? true : false;
		}
		else if ( !Q_stricmp( key, "dustcloud" ) )
		{
			steering.dustCloud = atoi( value ) != 0 ? true : false;
		}
	}
}

void CVPhysicsParse::ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pVehicle );
	}
	else
	{
		memset( pVehicle, 0, sizeof(*pVehicle) );
	}

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		// parse subchunks
		if ( value[0] == '{' )
		{
			if ( !Q_stricmp( key, "axle" ) )
			{
				ParseVehicleAxle( pVehicle->axles[pVehicle->axleCount] );
				pVehicle->axleCount++;
			}
			else if ( !Q_stricmp( key, "body" ) )
			{
				ParseVehicleBody( pVehicle->body );
			}
			else if ( !Q_stricmp( key, "engine" ) )
			{
				ParseVehicleEngine( pVehicle->engine );
			}
			else if ( !Q_stricmp( key, "steering" ) )
			{
				ParseVehicleSteering( pVehicle->steering );
			}
			else
			{
				SkipBlock();
			}
		}
		else if ( !Q_stricmp( key, "wheelsperaxle" ) )
		{
			pVehicle->wheelsPerAxle = atoi( value );
		}
	}
}

void CVPhysicsParse::ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	int indent = 0;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pCustom );
	}

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );

		if ( m_pText )
		{
			if ( key[0] == '{' )
			{
				indent++;
			}
			else if ( value[0] == '{' )
			{
				// They've got a named block here
				// Increase our indent, and let them parse the key
				indent++;
				if ( unknownKeyHandler )
				{
					unknownKeyHandler->ParseKeyValue( pCustom, key, value );
				}
			}
			else if ( key[0] == '}' )
			{
				indent--;
				if ( indent < 0 )
				{
					NextBlock();
					return;
				}
			}
			else
			{
				if ( unknownKeyHandler )
				{
					unknownKeyHandler->ParseKeyValue( pCustom, key, value );
				}
			}
		}
	}
}

void CVPhysicsParse::ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	key[0] = 0;

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "selfcollisions" ) )
		{
			// self collisions are off
			pRules->bSelfCollisions = false;
		}
		else if ( !Q_stricmp( key, "collisionpair" ) )
		{
			if ( pRules->bSelfCollisions )
			{
				char szToken[256];
				const char *pStr = nexttoken( szToken, value, ',' );
				int index0 = atoi( szToken );
				nexttoken( szToken, pStr, ',' );
				int index1 = atoi( szToken );
				pRules->pCollisionSet->EnableCollisions( index0, index1 );
			}
			else
			{
				Assert(0);
			}
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pRules, key, value );
			}
		}
	}
}

void CVPhysicsParse::ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFriction );
	}
	else
	{
		Q_memset( pFriction, 0, sizeof(*pFriction) );
	}

	key[0] = 0;

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "animfrictionmin" ) )
		{
			pFriction->minFriction = atof( value );
		}
		else if ( !Q_stricmp( key, "animfrictionmax" ) )
		{
			pFriction->maxFriction = atof( value );
		}
		else if ( !Q_stricmp( key, "animfrictiontimein" ) )
		{
			pFriction->timeIn = atof( value );
		}
		else if ( !Q_stricmp( key, "animfrictiontimeout" ) )
		{
			pFriction->timeOut = atof( value );
		}
		else if ( !Q_stricmp( key, "animfrictiontimehold" ) )
		{
			pFriction->timeHold = atof( value );
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pFriction, key, value );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Packed binary keyvalue parser & packer
//-----------------------------------------------------------------------------

#define PACKED_KV_ID	0x100

enum
{
	KV_KEYVALUE = 0,
	KV_OPENBLOCK = 1,
	KV_CLOSEBLOCK = 2,
};

enum
{
	PARSE_NONE = 0,
	PARSE_INT = 1,
	PARSE_FLOAT = 2,
	PARSE_VECTOR = 3,
	PARSE_STRING = 4,
	PARSE_INTPAIR = 5,
	PARSE_VECTOR4D = 6,
};

enum
{
	FPARSE_IGNORE = 1 << 0,
	FPARSE_CUSTOM = 1 << 1,
};

struct int_pair_t
{
	short index0;
	short index1;
};

struct kventry_t
{
	unsigned short type;
	unsigned short blockIndex;
	unsigned short key;
	unsigned short value;
};

struct packedkv_t
{
	unsigned int id;
	unsigned short keyCount;
	unsigned short stringCount;
	unsigned short heapSize;
	unsigned short heapOffset;

	kventry_t *KeyTable() { return (kventry_t *)(this + 1); }
	unsigned short *StringOffsetTable() { return (unsigned short *)(KeyTable() + keyCount); }
	const char *StringDataTable() { return (const char *)(StringOffsetTable() + stringCount); }
	const char *String( int index ) { return StringDataTable() + StringOffsetTable()[index]; }
	unsigned char *HeapOffset( int offset ) { return ((unsigned char *)this) + heapOffset + offset; }
};

struct parsefield_t
{
	const char *pName;
	int offset;
	int type;
	int flags;
	int fieldSize;
	void (*updateFunc)( void *pData );
};

struct parseblock_t
{
	const char *pBlockName;
	parsefield_t *pFields;
	int fieldCount;
};

void SetMassCenterPointer( void *pData )
{
	solid_t *pSolid = (solid_t *)pData;
	pSolid->params.massCenterOverride = &pSolid->massCenterOverride;
}

parsefield_t g_SolidBlock[] =
{
	{ "index",              offsetof(solid_t, index),                  PARSE_INT,    0,             sizeof(int),    NULL },
	{ "contents",           offsetof(solid_t, contents),               PARSE_INT,    0,             sizeof(int),    NULL },
	{ "name",               offsetof(solid_t, name),                   PARSE_STRING, 0,             512,            NULL },
	{ "parent",             offsetof(solid_t, parent),                 PARSE_STRING, 0,             512,            NULL },
	{ "mass",               offsetof(solid_t, params.mass),            PARSE_FLOAT,  0,             sizeof(float),  NULL },
	{ "surfaceprop",        offsetof(solid_t, surfaceprop),            PARSE_STRING, 0,             512,            NULL },
	{ "massCenterOverride", offsetof(solid_t, massCenterOverride),     PARSE_VECTOR, 0,             sizeof(Vector), SetMassCenterPointer },
	{ "damping",            offsetof(solid_t, params.damping),         PARSE_FLOAT,  0,             sizeof(float),  NULL },
	{ "rotdamping",         offsetof(solid_t, params.rotdamping),      PARSE_FLOAT,  0,             sizeof(float),  NULL },
	{ "drag",               offsetof(solid_t, params.dragCoefficient), PARSE_FLOAT,  0,             sizeof(float),  NULL },
	{ "rollingdrag",        0,                                         PARSE_FLOAT,  FPARSE_IGNORE, 0,              NULL },
	{ "inertia",            offsetof(solid_t, params.inertia),         PARSE_FLOAT,  0,             sizeof(float),  NULL },
	{ "rotInertiaLimit",    offsetof(solid_t, params.rotInertiaLimit), PARSE_FLOAT,  0,             sizeof(float),  NULL },
	{ "volume",             offsetof(solid_t, params.volume),          PARSE_FLOAT,  0,             sizeof(float),  NULL },
};

parsefield_t g_FluidBlock[] =
{
	{ "index",           offsetof(fluid_t, index),                  PARSE_INT,      0, sizeof(int),      NULL },
	{ "surfaceprop",     offsetof(fluid_t, surfaceprop),            PARSE_STRING,   0, 512,              NULL },
	{ "damping",         offsetof(fluid_t, params.damping),         PARSE_FLOAT,    0, sizeof(float),    NULL },
	{ "surfaceplane",    offsetof(fluid_t, params.surfacePlane),    PARSE_VECTOR4D, 0, sizeof(Vector4D), NULL },
	{ "currentvelocity", offsetof(fluid_t, params.currentVelocity), PARSE_VECTOR,   0, sizeof(Vector),   NULL },
	{ "contents",        offsetof(fluid_t, params.contents),        PARSE_INT,      0, sizeof(int),      NULL },
};

parsefield_t g_RagdollConstraintBlock[] =
{
	{ "parent",    offsetof(constraint_ragdollparams_t, parentIndex),         PARSE_INT,   0, sizeof(int),   NULL },
	{ "child",     offsetof(constraint_ragdollparams_t, childIndex),          PARSE_INT,   0, sizeof(int),   NULL },
	{ "xmin",      offsetof(constraint_ragdollparams_t, axes[0].minRotation), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "xmax",      offsetof(constraint_ragdollparams_t, axes[0].maxRotation), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "xfriction", offsetof(constraint_ragdollparams_t, axes[0].torque),      PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "ymin",      offsetof(constraint_ragdollparams_t, axes[1].minRotation), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "ymax",      offsetof(constraint_ragdollparams_t, axes[1].maxRotation), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "yfriction", offsetof(constraint_ragdollparams_t, axes[1].torque),      PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "zmin",      offsetof(constraint_ragdollparams_t, axes[2].minRotation), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "zmax",      offsetof(constraint_ragdollparams_t, axes[2].maxRotation), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "zfriction", offsetof(constraint_ragdollparams_t, axes[2].torque),      PARSE_FLOAT, 0, sizeof(float), NULL },
};

parsefield_t g_RagdollAnimatedFrictionBlock[] =
{
	{ "animfrictionmin",      offsetof(ragdollanimatedfriction_t, minFriction), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "animfrictionmax",      offsetof(ragdollanimatedfriction_t, maxFriction), PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "animfrictiontimein",   offsetof(ragdollanimatedfriction_t, timeIn),      PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "animfrictiontimeout",  offsetof(ragdollanimatedfriction_t, timeOut),     PARSE_FLOAT, 0, sizeof(float), NULL },
	{ "animfrictiontimehold", offsetof(ragdollanimatedfriction_t, timeHold),    PARSE_FLOAT, 0, sizeof(float), NULL },
};

struct collision_rules_t : public IVPhysicsKeyHandler
{
	collision_rules_t( ragdollcollisionrules_t *pRulesIn, IVPhysicsKeyHandler *pHandlerIn )
		: pRules(pRulesIn), pKeyHandler(pHandlerIn) {}

	int_pair_t collisionpair;
	int selfcollisions;
	ragdollcollisionrules_t *pRules;
	IVPhysicsKeyHandler *pKeyHandler;

	virtual void ParseKeyValue( void *pData, const char *pKey, const char *pValue )
	{
		pKeyHandler->ParseKeyValue( pRules, pKey, pValue );
	}
	virtual void SetDefaults( void *pData ) {}
};

void SetSelfCollisions( void *pData )
{
	collision_rules_t *pRules = (collision_rules_t *)pData;
	if ( pRules->pRules )
	{
		pRules->pRules->bSelfCollisions = pRules->selfcollisions;
	}
}

void SetCollisionPair( void *pData )
{
	collision_rules_t *pRules = (collision_rules_t *)pData;
	if ( pRules->pRules && pRules->pRules->bSelfCollisions )
	{
		pRules->pRules->pCollisionSet->EnableCollisions( pRules->collisionpair.index0, pRules->collisionpair.index1 );
	}
}

parsefield_t g_CollisionRulesBlock[] =
{
	{ "selfcollisions", offsetof(collision_rules_t, selfcollisions), PARSE_INT,     0, sizeof(int),        SetSelfCollisions },
	{ "collisionpair",  offsetof(collision_rules_t, collisionpair),  PARSE_INTPAIR, 0, sizeof(int_pair_t), SetCollisionPair },
};

parseblock_t g_ParseBlocks[] =
{
	{ "solid",             g_SolidBlock,                   ARRAYSIZE(g_SolidBlock) },
	{ "fluid",             g_FluidBlock,                   ARRAYSIZE(g_FluidBlock) },
	{ "ragdollconstraint", g_RagdollConstraintBlock,       ARRAYSIZE(g_RagdollConstraintBlock) },
	{ "animatedfriction",  g_RagdollAnimatedFrictionBlock, ARRAYSIZE(g_RagdollAnimatedFrictionBlock) },
	{ "collisionrules",    g_CollisionRulesBlock,          ARRAYSIZE(g_CollisionRulesBlock) },
	{ "staticsolid",       g_SolidBlock,                   ARRAYSIZE(g_SolidBlock) },
};

class CStringTable
{
public:
	int AddString( const char *pString );
	unsigned int GetStringSize() { return stringData.Count(); }
	int GetStringCount() { return stringOffset.Count(); }
	void CopyData( packedkv_t *pPacked )
	{
		pPacked->stringCount = stringOffset.Count();
		Q_memcpy( pPacked->StringOffsetTable(), stringOffset.Base(), sizeof(unsigned short) * stringOffset.Count() );
		Q_memcpy( (char *)pPacked->StringDataTable(), stringData.Base(), stringData.Count() );
	}

	CUtlVector<unsigned short> stringOffset;
	CUtlVector<char> stringData;
};

int CStringTable::AddString( const char *pString )
{
	for ( int i = 0; i < stringOffset.Count(); i++ )
	{
		int offset = stringOffset[i];
		if ( !Q_stricmp( stringData.Base() + offset, pString ) )
			return i;
	}

	int len = Q_strlen( pString ) + 1;
	int offset = stringData.Count();
	stringOffset.AddToTail( offset );
	stringData.AddMultipleToTail( len );
	char *pOut = &stringData[offset];
	for ( int i = 0; i < len; i++ )
	{
		*pOut++ = tolower( pString[i] );
	}
	return stringOffset.Count() - 1;
}

static int StoreField( parsefield_t *pField, const char *pValue, unsigned int *pOut )
{
	if ( pField->flags & ( FPARSE_IGNORE | FPARSE_CUSTOM ) )
		return 0;

	switch ( pField->type )
	{
	case PARSE_INT:
		*(int *)pOut = atoi( pValue );
		return 1;
	case PARSE_FLOAT:
		*(float *)pOut = atof( pValue );
		return 1;
	case PARSE_VECTOR:
		{
			Vector tmp;
			ReadVector( pValue, tmp );
			*(Vector *)pOut = tmp;
			return 3;
		}
	case PARSE_VECTOR4D:
		{
			Vector4D tmp;
			ReadVector4D( pValue, tmp );
			*(Vector4D *)pOut = tmp;
			return 4;
		}
	case PARSE_INTPAIR:
		{
			char szToken[256];
			const char *pStr = nexttoken( szToken, pValue, ',' );
			int index0 = atoi( szToken );
			nexttoken( szToken, pStr, ',' );
			int index1 = atoi( szToken );
			int_pair_t *pPair = (int_pair_t *)pOut;
			pPair->index0 = index0;
			pPair->index1 = index1;
			return 1;
		}
	case PARSE_STRING:
	default:
		break;
	}
	return 0;
}

class CVPhysicsPackedParser : public IVPhysicsKeyParser
{
public:
				CVPhysicsPackedParser( const char *pKeyData );
				~CVPhysicsPackedParser() {}

	const char *GetCurrentBlockName( void );
	bool		Finished( void );
	void		ParseFields( unsigned char *pBase, parsefield_t *pFields, int fieldCount, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler );
	void		SkipBlock( void );

private:
	const char *ValueString( kventry_t &keyEntry )
	{
		return m_pStrings + m_pStringOffset[keyEntry.value];
	}
	int ValueInt( kventry_t &keyEntry )
	{
		return *(int *)m_pPacked->HeapOffset( keyEntry.value );
	}
	float ValueFloat( kventry_t &keyEntry )
	{
		return *(float *)m_pPacked->HeapOffset( keyEntry.value );
	}
	int_pair_t ValueIntPair( kventry_t &keyEntry )
	{
		return *(int_pair_t *)m_pPacked->HeapOffset( keyEntry.value );
	}
	Vector ValueVector( kventry_t &keyEntry )
	{
		return *(Vector *)m_pPacked->HeapOffset( keyEntry.value );
	}
	Vector4D ValueVector4D( kventry_t &keyEntry )
	{
		return *(Vector4D *)m_pPacked->HeapOffset( keyEntry.value );
	}
	const char *KeyString( kventry_t &keyEntry )
	{
		if ( keyEntry.blockIndex >= ARRAYSIZE(g_ParseBlocks) )
			return m_pStrings + m_pStringOffset[keyEntry.key];

		if ( keyEntry.type == KV_KEYVALUE )
			return g_ParseBlocks[keyEntry.blockIndex].pFields[keyEntry.key].pName;
		return g_ParseBlocks[keyEntry.blockIndex].pBlockName;
	}
	void NextBlock( void );

	packedkv_t		*m_pPacked;
	kventry_t		*m_pKeys;
	unsigned short	*m_pStringOffset;
	const char		*m_pStrings;
	int				m_iCurrentKey;
	int				m_iCurrentBlock;
};

void CVPhysicsPackedParser::ParseFields( unsigned char *pBase, parsefield_t *pFields, int fieldCount, IVPhysicsKeyHandler *unknownKeyHandler )
{
	for ( int i = m_iCurrentKey; i < m_pPacked->keyCount; i++ )
	{
		if ( m_pKeys[i].type == KV_KEYVALUE )
		{
			if ( m_pKeys[i].blockIndex < ARRAYSIZE(g_ParseBlocks) )
			{
				parsefield_t *pField = &g_ParseBlocks[m_pKeys[i].blockIndex].pFields[m_pKeys[i].key];
				if ( !( pField->flags & ( FPARSE_IGNORE | FPARSE_CUSTOM ) ) )
				{
					switch ( pField->type )
					{
					case PARSE_INT:
						*(int *)( pBase + pField->offset ) = ValueInt( m_pKeys[i] );
						break;
					case PARSE_FLOAT:
						*(float *)( pBase + pField->offset ) = ValueFloat( m_pKeys[i] );
						break;
					case PARSE_STRING:
						Q_strncpy( (char *)( pBase + pField->offset ), ValueString( m_pKeys[i] ), pField->fieldSize );
						break;
					case PARSE_VECTOR:
						{
							Vector tmp = ValueVector( m_pKeys[i] );
							*(Vector *)( pBase + pField->offset ) = tmp;
						}
						break;
					case PARSE_VECTOR4D:
						*(Vector4D *)( pBase + pField->offset ) = ValueVector4D( m_pKeys[i] );
						break;
					case PARSE_INTPAIR:
						{
							int_pair_t tmp = ValueIntPair( m_pKeys[i] );
							*(int_pair_t *)( pBase + pField->offset ) = tmp;
						}
						break;
					default:
						Assert(0);
						break;
					}
					continue;
				}
			}
			const char *pKey = KeyString( m_pKeys[i] );
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pBase, pKey, ValueString( m_pKeys[i] ) );
			}
		}
		else if ( m_pKeys[i].type == KV_CLOSEBLOCK )
		{
			m_iCurrentKey = i + 1;
			NextBlock();
			return;
		}
	}
}

CVPhysicsPackedParser::CVPhysicsPackedParser( const char *pKeyData )
{
	m_pPacked = (packedkv_t *)pKeyData;
	m_pKeys = m_pPacked->KeyTable();
	m_pStringOffset = m_pPacked->StringOffsetTable();
	m_pStrings = m_pPacked->StringDataTable();
	m_iCurrentKey = 0;
	if ( m_pPacked->id != PACKED_KV_ID )
	{
		Error( "Bad packed vcollide!\n" );
	}
	NextBlock();
}

void CVPhysicsPackedParser::NextBlock( void )
{
	while ( m_iCurrentKey < m_pPacked->keyCount )
	{
		if ( m_pKeys[m_iCurrentKey].type == KV_OPENBLOCK )
		{
			m_iCurrentBlock = m_iCurrentKey;
			m_iCurrentKey++;
			return;
		}
		m_iCurrentKey++;
	}
}

const char *CVPhysicsPackedParser::GetCurrentBlockName( void )
{
	return KeyString( m_pKeys[m_iCurrentBlock] );
}

bool CVPhysicsPackedParser::Finished( void )
{
	return ( m_iCurrentKey >= m_pPacked->keyCount ) ? true : false;
}

void CVPhysicsPackedParser::ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pSolid );
	}
	else
	{
		memset( pSolid, 0, sizeof(*pSolid) );
	}
	// disable these until the ragdoll is created
	pSolid->params.enableCollisions = false;
	ParseFields( (unsigned char *)pSolid, g_SolidBlock, ARRAYSIZE(g_SolidBlock), unknownKeyHandler );
}

void CVPhysicsPackedParser::ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFluid );
	}
	else
	{
		memset( pFluid, 0, sizeof(*pFluid) );
	}
	ParseFields( (unsigned char *)pFluid, g_FluidBlock, ARRAYSIZE(g_FluidBlock), unknownKeyHandler );
}

void CVPhysicsPackedParser::ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pConstraint );
	}
	else
	{
		memset( pConstraint, 0, sizeof(*pConstraint) );
		pConstraint->childIndex = -1;
		pConstraint->parentIndex = -1;
	}
	pConstraint->useClockwiseRotations = true;
	ParseFields( (unsigned char *)pConstraint, g_RagdollConstraintBlock, ARRAYSIZE(g_RagdollConstraintBlock), unknownKeyHandler );
}

void CVPhysicsPackedParser::ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler )
{
	for ( int i = m_iCurrentKey; i < m_pPacked->keyCount; i++ )
	{
		if ( m_pKeys[i].type == KV_KEYVALUE )
		{
			int propIndex = physprops->GetSurfaceIndex( KeyString( m_pKeys[i] ) );
			int tableIndex = atoi( ValueString( m_pKeys[i] ) );
			if ( tableIndex < 128 )
			{
				table[tableIndex] = propIndex;
			}
		}
		else if ( m_pKeys[i].type == KV_CLOSEBLOCK )
		{
			m_iCurrentKey = i + 1;
			NextBlock();
			return;
		}
	}
}

static const char *CreateStringFromValue( packedkv_t *pPacked, kventry_t &keyEntry, int parseType, char *pOut, int outSize )
{
	switch ( parseType )
	{
	case PARSE_INT:
		{
			int val = *(int *)pPacked->HeapOffset( keyEntry.value );
			Q_snprintf( pOut, outSize, "%d", val );
			return pOut;
		}
	case PARSE_FLOAT:
		{
			float val = *(float *)pPacked->HeapOffset( keyEntry.value );
			Q_snprintf( pOut, outSize, "%f", val );
			return pOut;
		}
	case PARSE_INTPAIR:
		{
			int_pair_t val = *(int_pair_t *)pPacked->HeapOffset( keyEntry.value );
			Q_snprintf( pOut, outSize, "%d,%d", val.index0, val.index1 );
			return pOut;
		}
	case PARSE_VECTOR:
		{
			Vector test = *(Vector *)pPacked->HeapOffset( keyEntry.value );
			Q_snprintf( pOut, outSize, "%f %f %f ", test.x, test.y, test.z );
			return pOut;
		}
	case PARSE_VECTOR4D:
		{
			Vector4D test = *(Vector4D *)pPacked->HeapOffset( keyEntry.value );
			Q_snprintf( pOut, outSize, "%f %f %f %f ", test.x, test.y, test.z, test.w );
			return pOut;
		}
	default:
		return pPacked->String( keyEntry.value );
	}
}

void CVPhysicsPackedParser::ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pCustom );
	}

	int indent = 0;
	for ( int i = m_iCurrentKey; i < m_pPacked->keyCount; i++ )
	{
		if ( m_pKeys[i].type == KV_KEYVALUE )
		{
			if ( unknownKeyHandler )
			{
				const char *pValue = NULL;
				char tmpStr[512];
				if ( m_pKeys[i].blockIndex < ARRAYSIZE(g_ParseBlocks) )
				{
					parsefield_t *pField = &g_ParseBlocks[m_pKeys[i].blockIndex].pFields[m_pKeys[i].key];
					if ( !( pField->flags & ( FPARSE_IGNORE | FPARSE_CUSTOM ) ) )
					{
						pValue = CreateStringFromValue( m_pPacked, m_pKeys[i], pField->type, tmpStr, sizeof(tmpStr) );
					}
				}
				if ( !pValue )
				{
					pValue = ValueString( m_pKeys[i] );
				}
				unknownKeyHandler->ParseKeyValue( pCustom, KeyString( m_pKeys[i] ), pValue );
			}
		}
		else if ( m_pKeys[i].type == KV_OPENBLOCK )
		{
			indent++;
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pCustom, KeyString( m_pKeys[i] ), "{" );
			}
		}
		else if ( m_pKeys[i].type == KV_CLOSEBLOCK )
		{
			indent--;
			if ( indent < 0 )
			{
				m_iCurrentKey = i + 1;
				NextBlock();
				return;
			}
		}
	}
	m_iCurrentKey = m_pPacked->keyCount;
}

void CVPhysicsPackedParser::ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler )
{
	Assert(0);
}

void CVPhysicsPackedParser::ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pRules );
	}
	collision_rules_t tmp( pRules, unknownKeyHandler );
	ParseFields( (unsigned char *)&tmp, g_CollisionRulesBlock, ARRAYSIZE(g_CollisionRulesBlock), &tmp );
}

void CVPhysicsPackedParser::ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFriction );
	}
	else
	{
		Q_memset( pFriction, 0, sizeof(*pFriction) );
	}
	ParseFields( (unsigned char *)pFriction, g_RagdollAnimatedFrictionBlock, ARRAYSIZE(g_RagdollAnimatedFrictionBlock), unknownKeyHandler );
}

void CVPhysicsPackedParser::SkipBlock( void )
{
	NextBlock();
}

IVPhysicsKeyParser *CreateVPhysicsKeyParser( const char *pKeyData, bool bIsPacked )
{
	if ( bIsPacked )
	{
		return new CVPhysicsPackedParser( pKeyData );
	}
	return new CVPhysicsParse( pKeyData );
}

void DestroyVPhysicsKeyParser( IVPhysicsKeyParser *pParser )
{
	delete pParser;
}

//-----------------------------------------------------------------------------
// Helper functions for parsing script file
//-----------------------------------------------------------------------------

const char *ParseKeyvalue( const char *pBuffer, char *key, char *value )
{
	char com_token[MAX_KEYVALUE];
	pBuffer = ParseFile( pBuffer, com_token, NULL );
	if ( Q_strlen( com_token ) < MAX_KEYVALUE )
	{
		Q_strncpy( key, com_token, MAX_KEYVALUE );
		Q_strlower( key );
	}
	// no value on a close brace
	if ( !Q_strcmp( key, "}" ) )
	{
		value[0] = 0;
		return pBuffer;
	}

	pBuffer = ParseFile( pBuffer, com_token, NULL );
	if ( Q_strlen( com_token ) < MAX_KEYVALUE )
	{
		Q_strncpy( value, com_token, MAX_KEYVALUE );
		Q_strlower( value );
	}

	return pBuffer;
}

static unsigned short FindBlock( const char *pBlockName )
{
	for ( int i = 0; i < ARRAYSIZE(g_ParseBlocks); i++ )
	{
		if ( !Q_stricmp( pBlockName, g_ParseBlocks[i].pBlockName ) )
			return i;
	}
	return 0xFFFF;
}

const char *PackVCollideText( const char *pTextIn, int textSize, int *pSizeOut )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	key[0] = 0;
	int subBlock = 0;
	CUtlVector<kventry_t> list;
	CStringTable table;
	CUtlVector<unsigned int> heap;
	int blockIndex[16];
	blockIndex[0] = 0xFFFF;

	while ( pTextIn )
	{
		pTextIn = ParseKeyvalue( pTextIn, key, value );
		kventry_t entry;
		if ( key[0] == '}' )
		{
			entry.type = KV_CLOSEBLOCK;
			entry.blockIndex = blockIndex[subBlock];
			entry.key = 0;
			entry.value = 0;
			list.AddToTail( entry );
			subBlock--;
			if ( subBlock < 0 )
				break;
		}
		else if ( value[0] == '{' )
		{
			subBlock++;
			Assert( subBlock < ARRAYSIZE(blockIndex) );
			entry.type = KV_OPENBLOCK;
			blockIndex[subBlock] = FindBlock( key );
			entry.key = 0;
			entry.value = 0;
			entry.blockIndex = blockIndex[subBlock];
			if ( entry.blockIndex == 0xFFFF )
			{
				entry.key = table.AddString( key );
			}
			list.AddToTail( entry );
		}
		else if ( key[0] != 0 )
		{
			entry.type = KV_KEYVALUE;
			int block = blockIndex[subBlock];
			entry.blockIndex = 0xFFFF;
			if ( block < ARRAYSIZE(g_ParseBlocks) )
			{
				for ( int i = 0; i < g_ParseBlocks[block].fieldCount; i++ )
				{
					if ( !Q_stricmp( key, g_ParseBlocks[block].pFields[i].pName ) )
					{
						entry.blockIndex = block;
						entry.key = i;
						unsigned int storage[4];
						int storageSize = StoreField( &g_ParseBlocks[block].pFields[i], value, storage );
						if ( storageSize > 0 )
						{
							int index = -1;
							if ( storageSize == 1 )
							{
								index = heap.Find( storage[0] );
							}
							if ( index < 0 )
							{
								index = heap.AddToTail( storage[0] );
								for ( int k = 1; k < storageSize; k++ )
								{
									heap.AddToTail( storage[k] );
								}
							}
							entry.value = index * sizeof(unsigned int);
						}
						else
						{
							entry.value = table.AddString( value );
						}
						break;
					}
				}
			}
			if ( entry.blockIndex == 0xFFFF )
			{
				entry.key = table.AddString( key );
				entry.value = table.AddString( value );
			}
			list.AddToTail( entry );
		}
	}

	int packedSize = sizeof(packedkv_t) + list.Count() * sizeof(kventry_t) + table.GetStringCount() * sizeof(unsigned short) + table.GetStringSize();
	if ( packedSize & 3 )
	{
		packedSize += 4 - ( packedSize & 3 );
	}
	unsigned short heapOffset = packedSize;
	unsigned short heapSize = heap.Count() * sizeof(unsigned int);
	packedSize += heapSize;

	packedkv_t *pPacked = (packedkv_t *)new char[packedSize];
	pPacked->id = PACKED_KV_ID;
	pPacked->keyCount = list.Count();
	Q_memcpy( pPacked->KeyTable(), list.Base(), list.Count() * sizeof(kventry_t) );
	table.CopyData( pPacked );
	pPacked->heapSize = heapSize;
	pPacked->heapOffset = heapOffset;
	Q_memcpy( pPacked->HeapOffset(0), heap.Base(), heapSize );
	*pSizeOut = packedSize;
	return (const char *)pPacked;
}
