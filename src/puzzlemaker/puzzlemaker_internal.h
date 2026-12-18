//========= PuzzleMaker (Perpetual Testing Initiative editor) =====================================
//
// Reconstructed from the Portal 2 dev build (client.so.dbg DWARF for declarations, Client.pdb +
// Ghidra for code; see tools/puzzlemaker and README "Editing PuzzleMaker").
//
// This header grows as source files are reconstructed. Every type here must keep the exact layout
// of the original (the objects still taken from Valve's archive share these classes), and a
// function may only get an inline body here if the original has no out-of-line copy of it
// (tools/puzzlemaker/archive_contract.py lists what each archive object defines).
//
//=================================================================================================
#ifndef PUZZLEMAKER_INTERNAL_H
#define PUZZLEMAKER_INTERNAL_H
#pragma once

#include "mathlib/vector.h"
#include "mathlib/vmatrix.h"

// The editor was written against Qt; Valve's port keeps the Qt names on top of Source types.
class QVector3D : public Vector
{
public:
	QVector3D() : Vector( 0.0f, 0.0f, 0.0f ) {}
	QVector3D( float x, float y, float z ) : Vector( x, y, z ) {}
	QVector3D( const QVector3D &other ) : Vector( other ) {}
	QVector3D( const Vector &other ) : Vector( other ) {}
	void setX( float value ) { Vector::x = value; }
	void setY( float value ) { Vector::y = value; }
	void setZ( float value ) { Vector::z = value; }
	float x() const { return Vector::x; }
	float y() const { return Vector::y; }
	float z() const { return Vector::z; }
	void normalize() { VectorNormalize( *this ); }
	QVector3D normalized() const { QVector3D v( *this ); v.normalize(); return v; }
	float lengthSquared() const { return LengthSqr(); }
	float length() const { return Length(); }
	static QVector3D crossProduct( const QVector3D &a, const QVector3D &b ) { return QVector3D( a.Cross( b ) ); }
	static float dotProduct( const QVector3D &a, const QVector3D &b ) { return a.Dot( b ); }
};

class QVector4D;

// Row-major like VMatrix; only declared here (its out-of-line members live in archive objects
// until their source file is reconstructed).
class QMatrix4x4 : public VMatrix
{
public:
	QMatrix4x4();
	void setToIdentity();
	QVector3D operator*( const QVector3D & ) const;
	const float *constData() const;
	void setColumn( int, const QVector3D & );
	void translate( const QVector3D & );
	void translate( float, float, float );
	void rotate( float, const QVector3D & );
};

#endif // PUZZLEMAKER_INTERNAL_H
