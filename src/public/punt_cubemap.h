#ifndef PUNT_CUBEMAP_H
#define PUNT_CUBEMAP_H

#include "mathlib/vector.h"
#include "materialsystem/imaterialsystem.h"

inline bool PuntCubemapContainsPoint( int type, const float *data, int count, const Vector &point )
{
	if ( type == CUBEMAP_PARALLAX_BOX && count == 12 )
	{
		for ( int i = 0; i < count; i += 4 )
		{
			const float local = DotProduct( point, Vector( data[i], data[i + 1], data[i + 2] ) ) + data[i + 3];
			if ( local < 0.0f || local > 1.0f )
				return false;
		}
		return true;
	}
	if ( type == CUBEMAP_PARALLAX_PLANAR && count > 0 && count % 4 == 0 )
	{
		for ( int i = 0; i < count; i += 4 )
		{
			if ( DotProduct( point, Vector( data[i], data[i + 1], data[i + 2] ) ) <= data[i + 3] )
				return false;
		}
		return true;
	}
	if ( type == CUBEMAP_PARALLAX_MESH && count > 0 && count % 12 == 0 )
	{
		int hits = 0;
		for ( int i = 0; i < count; i += 12 )
		{
			if ( data[i + 3] == 2.0f )
				continue;
			const Vector a( data[i], data[i + 1], data[i + 2] );
			const Vector ab = Vector( data[i + 4], data[i + 5], data[i + 6] ) - a;
			const Vector ac = Vector( data[i + 8], data[i + 9], data[i + 10] ) - a;
			const Vector delta = point - a;
			const float det = ab.y * ac.z - ab.z * ac.y;
			if ( fabsf( det ) < 1e-7f )
				continue;
			const float u = ( delta.y * ac.z - delta.z * ac.y ) / det;
			const float v = ( ab.y * delta.z - ab.z * delta.y ) / det;
			if ( u >= 0.0f && v >= 0.0f && u + v <= 1.0f && a.x + u * ab.x + v * ac.x >= point.x )
				++hits;
		}
		return ( hits & 1 ) != 0;
	}
	return false;
}

#endif
