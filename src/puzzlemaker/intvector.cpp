//========= PuzzleMaker: integer voxel/grid vector ================================================
// Reconstructed from Client.dll/Client.pdb (Ghidra) with declarations from client.so.dbg (DWARF).
// Replaces intvector.obj of puzzlemaker_lib (tools/puzzlemaker/archive_contract.py --check).
//=================================================================================================
#include "cbase.h"
#include "intvector.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IntVector3D::IntVector3D() : m_nX( 0 ), m_nY( 0 ), m_nZ( 0 )
{
}

IntVector3D::IntVector3D( const IntVector3D &other ) : m_nX( other.m_nX ), m_nY( other.m_nY ), m_nZ( other.m_nZ )
{
}

IntVector3D::IntVector3D( int x, int y, int z ) : m_nX( x ), m_nY( y ), m_nZ( z )
{
}

IntVector3D::IntVector3D( float x, float y, float z )
{
	Init( x, y, z );
}

IntVector3D IntVector3D::ApproximateQVector3D_Round( const QVector3D &v )
{
	return IntVector3D( v.x(), v.y(), v.z() );
}

IntVector3D IntVector3D::ApproximateQVector3D_Truncate( const QVector3D &v )
{
	return IntVector3D( floorf( v.x() ), floorf( v.y() ), floorf( v.z() ) );
}

bool IntVector3D::isNull() const
{
	return m_nX == 0 && m_nY == 0 && m_nZ == 0;
}

int IntVector3D::lengthSquared() const
{
	return m_nX * m_nX + m_nY * m_nY + m_nZ * m_nZ;
}

// Reduces every non-zero component to its sign (grid directions).
void IntVector3D::normalizeInPlace()
{
	if ( isNull() )
		return;
	if ( m_nX != 0 )
		m_nX = m_nX > 0 ? 1 : -1;
	if ( m_nY != 0 )
		m_nY = m_nY > 0 ? 1 : -1;
	if ( m_nZ != 0 )
		m_nZ = m_nZ > 0 ? 1 : -1;
}

int IntVector3D::dotProduct( const IntVector3D &a, const IntVector3D &b )
{
	return a.m_nX * b.m_nX + a.m_nY * b.m_nY + a.m_nZ * b.m_nZ;
}

const IntVector3D IntVector3D::crossProduct( const IntVector3D &a, const IntVector3D &b )
{
	return IntVector3D( a.m_nY * b.m_nZ - a.m_nZ * b.m_nY,
						a.m_nZ * b.m_nX - a.m_nX * b.m_nZ,
						a.m_nX * b.m_nY - a.m_nY * b.m_nX );
}

bool IntVector3D::operator==( const IntVector3D &other ) const
{
	return m_nX == other.m_nX && m_nY == other.m_nY && m_nZ == other.m_nZ;
}

bool IntVector3D::operator!=( const IntVector3D &other ) const
{
	return m_nX != other.m_nX || m_nY != other.m_nY || m_nZ != other.m_nZ;
}

bool IntVector3D::operator<( const IntVector3D &other ) const
{
	return m_nX < other.m_nX && m_nY < other.m_nY && m_nZ < other.m_nZ;
}

bool IntVector3D::operator>( const IntVector3D &other ) const
{
	return m_nX > other.m_nX && m_nY > other.m_nY && m_nZ > other.m_nZ;
}

bool IntVector3D::operator<=( const IntVector3D &other ) const
{
	return m_nX <= other.m_nX && m_nY <= other.m_nY && m_nZ <= other.m_nZ;
}

bool IntVector3D::operator>=( const IntVector3D &other ) const
{
	return m_nX >= other.m_nX && m_nY >= other.m_nY && m_nZ >= other.m_nZ;
}

IntVector3D &IntVector3D::operator+=( const IntVector3D &other )
{
	m_nX += other.m_nX;
	m_nY += other.m_nY;
	m_nZ += other.m_nZ;
	return *this;
}

IntVector3D &IntVector3D::operator-=( const IntVector3D &other )
{
	m_nX -= other.m_nX;
	m_nY -= other.m_nY;
	m_nZ -= other.m_nZ;
	return *this;
}

IntVector3D &IntVector3D::operator*=( int s )
{
	m_nX *= s;
	m_nY *= s;
	m_nZ *= s;
	return *this;
}

IntVector3D IntVector3D::operator+( const IntVector3D &other ) const
{
	return IntVector3D( m_nX + other.m_nX, m_nY + other.m_nY, m_nZ + other.m_nZ );
}

IntVector3D IntVector3D::operator-( const IntVector3D &other ) const
{
	return IntVector3D( m_nX - other.m_nX, m_nY - other.m_nY, m_nZ - other.m_nZ );
}

IntVector3D IntVector3D::operator-() const
{
	return IntVector3D( -m_nX, -m_nY, -m_nZ );
}

IntVector3D operator*( const QMatrix4x4 &m, const IntVector3D &iv )
{
	const float x = (float)iv.x(), y = (float)iv.y(), z = (float)iv.z();
	return IntVector3D( m.m[0][0] * x + m.m[0][1] * y + m.m[0][2] * z + m.m[0][3],
						m.m[1][0] * x + m.m[1][1] * y + m.m[1][2] * z + m.m[1][3],
						m.m[2][0] * x + m.m[2][1] * y + m.m[2][2] * z + m.m[2][3] );
}
