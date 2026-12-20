#include "cbase.h"
#include "narthex_core.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "materialsystem/materialsystemutil.h"
#include "tier0/memdbgon.h"

namespace
{
const Vector center( 0, 0, 704 );
const float tau = 2.0f * M_PI_F;

IMaterial *CoreMaterial( CMaterialReference &material, bool glow )
{
	if ( !material )
	{
		KeyValues *kv = new KeyValues( "UnlitGeneric" );
		kv->SetString( "$basetexture", "vgui/white" );
		kv->SetInt( "$vertexcolor", 1 );
		kv->SetInt( "$nocull", 1 );
		kv->SetInt( "$nofog", 1 );
		if ( glow )
		{
			kv->SetInt( "$vertexalpha", 1 );
			kv->SetInt( "$translucent", 1 );
			kv->SetInt( "$additive", 1 );
		}
		material.Init( glow ? "__punt_narthex_plasma" : "__punt_narthex_surface", kv );
	}
	return material;
}

class CoreMesh
{
public:
	CoreMesh( IMatRenderContext *context, IMaterial *material, int rows, int columns, int count = 1 )
	{
		mesh = context->GetDynamicMesh( false, NULL, NULL, material );
		builder.Begin( mesh, MATERIAL_TRIANGLES, count * (rows + 1) * (columns + 1), count * rows * columns * 6 );
		for ( int i = 0; i < count; ++i )
		for ( int row = 0; row < rows; ++row )
		for ( int col = 0; col < columns; ++col )
		{
			int a = (i * (rows + 1) + row) * (columns + 1) + col;
			int b = a + columns + 1;
			builder.FastIndex( a );
			builder.FastIndex( b );
			builder.FastIndex( a + 1 );
			builder.FastIndex( a + 1 );
			builder.FastIndex( b );
			builder.FastIndex( b + 1 );
		}
	}

	void Vertex( const Vector &pos, int r, int g, int b, float alpha = 1.0f )
	{
		builder.Position3fv( pos.Base() );
		builder.Color4ub( r, g, b, (int)(255 * clamp( alpha, 0.0f, 1.0f )) );
		builder.TexCoord2f( 0, 0.5f, 0.5f );
		builder.AdvanceVertex();
	}

	~CoreMesh()
	{
		builder.End();
		mesh->Draw();
	}
private:
	IMesh *mesh;
	CMeshBuilder builder;
};

// Lathed collars sit on the existing pedestals, clear of the rotating metal shields.
void DrawCollector( IMatRenderContext *context, IMaterial *material, bool upper )
{
	struct Step { float radius, height, shade; };
	static const Step profile[] = {
		{ 0, 40, 0.06f }, { 38, 40, 0.21f }, { 38, 55, 0.47f }, { 44, 58, 0.95f },
		{ 47, 58, 0.84f }, { 51, 53, 0.45f }, { 51, 42, 0.08f }, { 58, 42, 0.08f },
		{ 59, 52, 0.39f }, { 64, 56, 0.69f }, { 76, 56, 0.42f }, { 78, 53, 0.49f },
		{ 78, 48, 0.25f }, { 89, 46, 0.25f }, { 93, 49, 0.63f }, { 97, 49, 0.49f },
		{ 97, 40, 0.20f }, { 118, 40, 0.20f }, { 120, 44, 0.57f }, { 131, 43, 0.27f },
		{ 211, 13, 0.38f }, { 216, 11, 0.55f }, { 217, 8, 0.22f }, { 231, 8, 0.14f },
		{ 232, 10, 0.40f }, { 254, 10, 0.22f }, { 259, 8, 0.40f }, { 260, -3, 0.08f }
	};
	const int sides = 144;
	const int rings = ARRAYSIZE( profile ) - 1;
	CoreMesh mesh( context, material, rings, sides );
	for ( int i = 0; i <= rings; ++i )
	{
		const Step &p = profile[i];
		for ( int j = 0; j <= sides; ++j )
		{
			float x, y;
			SinCos( tau*j/sides, &y, &x );
			int segment = j % 6;
			bool vane = p.radius >= 97 && p.radius < 232 && segment >= 1 && segment <= 4;
			float rise = p.height + (vane ? (segment == 1 || segment == 4 ? 12 : 17) : 0);
			float z = upper ? 1048 - 0.39f*rise : 256 + rise;
			float radius = p.radius * (upper ? 0.88f : 1.0f);
			float value = p.shade * (0.74f + 0.15f*x + 0.10f*y);
			if ( vane )
				value *= segment == 1 ? 1.75f : segment == 4 ? 0.43f : 0.91f;
			if ( p.radius >= 58 && p.radius <= 78 && j % 4 == 0 )
				value *= 0.42f;
			mesh.Vertex( Vector( radius*x, radius*y, z ), int(141*value), int(188*value), int(179*value) );
		}
	}
}

void DrawPoleLight( IMatRenderContext *context, IMaterial *material, const Vector &eye, float t )
{
	const int segments = 48;
	const float profile[] = { 1, 0.81f, 0.36f, 0.17f, 0.078f, 0.035f, 0.012f, 0 };
	CoreMesh mesh( context, material, segments, ARRAYSIZE( profile )-1, 2 );
	for ( int k = 0; k < 2; ++k )
	{
		Vector pole( 0, 0, k ? 1020 : 318 );
		Vector forward = eye-pole, right, up;
		VectorNormalize( forward );
		VectorVectors( forward, right, up );
		for ( int j = 0; j <= segments; ++j )
		{
			float a = tau*j/segments;
			Vector dir = right*cosf( a ) + up*sinf( a );
			float pulse = 0.72f + 0.07f*sinf( 3*t + k + a*3 );
			for ( int i = 0; i < ARRAYSIZE( profile ); ++i )
				mesh.Vertex( pole + dir*(i*21.0f), 154, 255, 213, pulse*profile[i] );
		}
	}
}

void DrawHorizon( IMatRenderContext *context, IMaterial *material, const Vector &eye, float t )
{
	const int rows = 40, columns = 80;
	CoreMesh mesh( context, material, rows, columns );
	for ( int row = 0; row <= rows; ++row )
	{
		float z, r;
		SinCos( (row / (float)rows - 0.5f) * M_PI_F, &z, &r );
		for ( int col = 0; col <= columns; ++col )
		{
			float x, y;
			SinCos( tau * col / columns, &y, &x );
			Vector normal( r*x, r*y, z );
			Vector pos = center + normal * 260;
			Vector toEye = eye - pos;
			VectorNormalize( toEye );
			float f = 1.0f - clamp( DotProduct( normal, toEye ), 0.0f, 1.0f );
			float wave = sinf( 6*normal.x + 3*normal.y + 4*z - t );
			float eddy = sinf( 10*z + 3*normal.x + 1.8f*wave + t*0.68f );
			float veil = sinf( 16*z + 5*normal.y + 2.4f*eddy - t*0.84f );
			float haze = (0.50f + 0.23f*eddy + 0.13f*veil + 0.12f*wave);
			float light = (0.27f + 0.8f*f) * haze + 0.86f*f*f*f;
			mesh.Vertex( pos, 7 + int(52*light), 19 + int(85*light), 18 + int(74*light) );
		}
	}
}

// The pole locations follow the two emitters. Bend each field line around
// the coil, keeping it outside the surface as the lower end contracts.
Vector FieldPoint( float u, float angle, float t, float offset )
{
	const float s = sinf( M_PI_F*u );
	float z = -415.0f + 738.0f*u;
	float radius = 8 + 5*u + (287 + offset)*s*s;
	float around = sqrtf( MAX( 0.0f, 280*280 - z*z ) );
	float neck = z > 0 ? (323-z)*1.45f : (415+z)*0.82f;
	around = MAX( around, MIN( neck, 150.0f ) );
	radius = MAX( radius, around + 7*s );
	float ripple = sinf( 8*u + t*1.6f + angle ) + 0.45f*sinf( 16*u - t*2.7f + angle*3 );
	float phase = angle + 1.45f*(u - 0.5f) + 0.37f*ripple;
	radius += s * (11*ripple + 9*sinf( 3*angle + t + u*5 ));
	float x, y;
	SinCos( phase, &y, &x );
	return center + Vector( x*radius, y*radius, z );
}

void DrawField( IMatRenderContext *context, IMaterial *material, const Vector &eye, float t )
{
	const int strands = 12, segments = 56, steps = 8;
	const float profile[] = { 0, 0.045f, 0.18f, 0.53f, 1, 0.53f, 0.18f, 0.045f, 0 };
	CoreMesh mesh( context, material, segments, steps, strands );
	for ( int k = 0; k < strands; ++k )
	{
		const float angle = tau*k/strands + 0.23f*t + 0.20f*sinf( k*1.3f + 0.52f*t );
		const float offset = 29*sinf( k*5.7f + 0.75f*t );
		Vector a = FieldPoint( 0, angle, t, offset );
		Vector pos = a;
		for ( int j = 0; j <= segments; ++j )
		{
			float u = j/(float)segments;
			Vector b = FieldPoint( MIN( 1.0f, (j+1)/(float)segments ), angle, t, offset );
			Vector side = CrossProduct( b-a, eye-pos );
			VectorNormalize( side );
			Vector radial( pos.x, pos.y, 0 );
			VectorNormalize( radial );
			Vector toEye = eye - pos;
			VectorNormalize( toEye );
			float edge = 1.0f - fabsf( DotProduct( radial, toEye ) );
			float pole = 1.0f - sinf( M_PI_F*u );
			float pulse = 0.76f + 0.16f*sinf( 13*u + k*3 - 3*t ) + 0.08f*sinf( u*30 + 4*t + k );
			float width = (k % 3 == 0 ? 31 : 78) * (1.0f - 0.62f*pole) * pulse;
			float alpha = pulse * (0.012f + 0.19f*edge*edge + 0.16f*pole*pole);
			for ( int i = 0; i <= steps; ++i )
			{
				float v = 2.0f*i/steps - 1;
				mesh.Vertex( pos + side * (width*v), 175, 255, 214, alpha*profile[i] );
			}
			a = pos;
			pos = b;
		}
	}
}

void DrawCorona( IMatRenderContext *context, IMaterial *material, const Vector &eye, float t )
{
	Vector facing = eye-center;
	float distance = VectorNormalize( facing );
	Vector right, up;
	VectorVectors( facing, right, up );
	const int segments = 96, steps = 8;
	const float profile[] = { 0, 0.04f, 0.15f, 0.56f, 1.0f, 0.70f, 0.19f, 0.05f, 0 };
	CoreMesh mesh( context, material, segments, steps, 4 );
	for ( int k = 0; k < 4; ++k )
	{
		float radius = 277.0f + k*8;
		float axis = 264.0f / distance;
		float scale = sqrtf( MAX( 0.0f, 1.0f - axis*axis ) );
		Vector origin = center + facing * (264.0f*axis);
		for ( int j = 0; j <= segments; ++j )
		{
			float a = tau*j/segments;
			Vector dir = right*cosf( a ) + up*sinf( a );
			float wave = sinf( 3*a + k*2.0f + t*1.19f ) + 0.49f*sinf( 5*a - t*1.6f + k*4.9f );
			float swell = 0.76f + 0.23f*sinf( 2*a + k*3 - t*1.2f );
			float mid = radius + (k == 3 ? 39 : 19)*wave;
			float width = (k == 0 ? 156 : k == 1 ? 65 : k == 2 ? 38 : 20)*swell;
			for ( int i = 0; i <= steps; ++i )
			{
				float v = 2.0f*i/steps - 1;
				float r = mid + width*v;
				float light = (k == 0 ? 0.074f : k == 3 ? 0.178f : 0.295f)*swell;
				float front = sqrtf( MAX( 0.0f, 266*266 - r*r ) );
				mesh.Vertex( origin + dir*(r*scale) + facing*(front*0.86f),
					k == 0 ? 125 : 181, 255, 220, light*profile[i] );
			}
		}
	}
}
}

void DrawNarthexCore( IMatRenderContext *context, const Vector &eye )
{
	if ( V_stricmp( engine->GetLevelNameShort(), "punt_sp_finale" ) )
		return;
	const Vector mins( -480, -480, 244 ), maxs( 480, 480, 1040 );
	if ( engine->CullBox( mins, maxs ) || !engine->IsBoxVisible( mins, maxs ) ||
		 eye.DistToSqr( center ) < 310*310 )
		return;

	static CMaterialReference surface, plasma;
	IMaterial *body = CoreMaterial( surface, false );
	IMaterial *light = CoreMaterial( plasma, true );
	if ( IsErrorMaterial( body ) || IsErrorMaterial( light ) )
		return;

	context->MatrixMode( MATERIAL_MODEL );
	context->PushMatrix();
	context->LoadIdentity();
	float t = gpGlobals->curtime;
	DrawCollector( context, body, false );
	DrawCollector( context, body, true );
	DrawHorizon( context, body, eye, t );
	context->OverrideDepthEnable( true, false );
	DrawField( context, light, eye, t );
	DrawCorona( context, light, eye, t );
	DrawPoleLight( context, light, eye, t );
	context->OverrideDepthEnable( false, true );
	context->PopMatrix();
}
