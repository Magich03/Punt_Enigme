#ifndef IPUNCTUALLIGHT_H
#define IPUNCTUALLIGHT_H
#pragma once

#include "mathlib/vector4d.h"

enum { MAX_PUNCTUAL_LIGHTS = 6, PUNCTUAL_LIGHT_CONSTANTS = MAX_PUNCTUAL_LIGHTS * 6 };

struct PunctualLightDesc_t
{
	Vector4D vLightPosition_flInvRadius;
	Vector4D vLightDirection;
	Vector4D vLightColor;
	Vector4D vLightFalloffParams;
	Vector4D vSpotLightInnerOuterConeCosines;
	Vector4D vLightShadowIndex_vLightParams;
};
COMPILE_TIME_ASSERT( sizeof( PunctualLightDesc_t ) == 96 );

struct PunctualLightingState_t
{
	PunctualLightDesc_t m_Lights[MAX_PUNCTUAL_LIGHTS];
	PunctualLightingState_t() { memset( m_Lights, 0, sizeof( m_Lights ) ); }
};

// Created, updated and released on the main thread. Render contexts copy the state.
class IPunctualLight
{
public:
	virtual void InitPoint( const Vector &position, const Vector &color, float radius, float linearFalloff, float quadraticFalloff ) = 0;
	virtual void InitSpot( const Vector &position, const Vector &color, const Vector &direction, float radius,
		float outerAngle, float innerAngle, float linearFalloff, float quadraticFalloff ) = 0;
	virtual void SetPosition( const Vector &position ) = 0;
	virtual void SetRadius( float radius ) = 0;
	virtual void SetInnerCone( float angle ) = 0;
	virtual void SetOuterCone( float angle ) = 0;
	virtual void SetDirection( const Vector &direction ) = 0;
	virtual void SetColor( const Vector &color ) = 0;
	virtual void SetLinearFalloff( float falloff ) = 0;
	virtual void SetQuadraticFalloff( float falloff ) = 0;
	virtual void SetDiffuseEnabled( bool enabled ) = 0;
	virtual void SetSpecularEnabled( bool enabled ) = 0;
protected:
	~IPunctualLight() {}
};

class IPunctualLightsMgr
{
public:
	virtual IPunctualLight *CreateLight() = 0;
	virtual bool DestroyLight( IPunctualLight *light ) = 0;
	virtual bool IsFull() const = 0;
protected:
	~IPunctualLightsMgr() {}
};

#endif
