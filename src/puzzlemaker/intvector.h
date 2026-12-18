//========= PuzzleMaker: integer voxel/grid vector ================================================
// Reconstructed (DWARF declarations, Ghidra/PDB code). Inline members have no out-of-line copy in
// the original build; bodies marked "inferred" were not visible in the binary (always inlined).
//=================================================================================================
#ifndef INTVECTOR_H
#define INTVECTOR_H
#pragma once

#include "puzzlemaker_internal.h"

class IntVector3D
{
private:
	int m_nX;
	int m_nY;
	int m_nZ;

public:
	IntVector3D();
	IntVector3D( const IntVector3D &other );
	IntVector3D( int x, int y, int z );
	IntVector3D( float x, float y, float z );	// rounds half away from zero

	static IntVector3D FromQVector3D( const QVector3D &v ) { return ApproximateQVector3D_Round( v ); }	// inferred
	QVector3D ToQVector3D() const { return QVector3D( (float)m_nX, (float)m_nY, (float)m_nZ ); }
	static IntVector3D ApproximateQVector3D_Round( const QVector3D &v );
	static IntVector3D ApproximateQVector3D_Truncate( const QVector3D &v );

	void Init( int x, int y, int z ) { m_nX = x; m_nY = y; m_nZ = z; }
	void Init( float x, float y, float z ) { m_nX = SnapFloat( x ); m_nY = SnapFloat( y ); m_nZ = SnapFloat( z ); }

	int x() const { return m_nX; }
	int y() const { return m_nY; }
	int z() const { return m_nZ; }
	void setX( int value ) { m_nX = value; }
	void setY( int value ) { m_nY = value; }
	void setZ( int value ) { m_nZ = value; }
	void setX( float value ) { m_nX = SnapFloat( value ); }
	void setY( float value ) { m_nY = SnapFloat( value ); }
	void setZ( float value ) { m_nZ = SnapFloat( value ); }

	bool isNull() const;
	int lengthSquared() const;
	void normalizeInPlace();
	float length() const { return sqrtf( (float)lengthSquared() ); }

	static int dotProduct( const IntVector3D &a, const IntVector3D &b );
	static const IntVector3D crossProduct( const IntVector3D &a, const IntVector3D &b );

	bool operator==( const IntVector3D &other ) const;
	bool operator!=( const IntVector3D &other ) const;
	// Component-wise: true only when every component compares true.
	bool operator<( const IntVector3D &other ) const;
	bool operator>( const IntVector3D &other ) const;
	bool operator<=( const IntVector3D &other ) const;
	bool operator>=( const IntVector3D &other ) const;

	IntVector3D &operator+=( const IntVector3D &other );
	IntVector3D &operator-=( const IntVector3D &other );
	IntVector3D &operator*=( int s );
	IntVector3D &operator/=( int s ) { m_nX /= s; m_nY /= s; m_nZ /= s; return *this; }	// inferred
	IntVector3D operator+( const IntVector3D &other ) const;
	IntVector3D operator-( const IntVector3D &other ) const;
	IntVector3D operator-() const;
	IntVector3D operator/( int s ) const { IntVector3D v( *this ); v /= s; return v; }	// inferred

	// Rounds half away from zero (as the original's float constructor and Init do).
	int SnapFloat( float f ) { return (int)( f < 0.0f ? f - 0.5f : f + 0.5f ); }

	IntVector3D &operator=( const QVector3D &v ) { Init( v.x(), v.y(), v.z() ); return *this; }	// inferred
	operator const QVector3D() const { return ToQVector3D(); }
	QVector3D operator+( const QVector3D &v ) const { return ToQVector3D() + v; }	// inferred
	QVector3D operator-( const QVector3D &v ) const { return ToQVector3D() - v; }	// inferred
	IntVector3D &operator+=( const QVector3D &v ) { return *this += IntVector3D( v.x(), v.y(), v.z() ); }	// inferred
	IntVector3D &operator-=( const QVector3D &v ) { return *this -= IntVector3D( v.x(), v.y(), v.z() ); }	// inferred
};

inline IntVector3D operator*( const IntVector3D &iv, const int s ) { IntVector3D v( iv ); v *= s; return v; }
inline IntVector3D operator*( const int s, const IntVector3D &iv ) { IntVector3D v( iv ); v *= s; return v; }
// Transforms a grid point by a matrix (rotation + translation) and snaps the result.
IntVector3D operator*( const QMatrix4x4 &m, const IntVector3D &iv );

#endif // INTVECTOR_H
