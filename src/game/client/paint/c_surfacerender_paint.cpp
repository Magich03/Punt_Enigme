#include "cbase.h"

#include "c_surfacerender.h"
#include "blobulator/iblob_renderer.h"
#include "view.h"
#include "viewrender.h"

#include "tier0/memdbgon.h"

#ifdef USE_BLOBULATOR

ConVar r_surface_draw_isosurface( "r_surface_draw_isosurface", "1", FCVAR_NONE, "Draws the surface as an isosurface" );
ConVar r_surface_blr_render_radius( "r_surface_blr_render_radius", "1.3", FCVAR_NONE, "Set render radius (how far from particle center surface will be)" );
ConVar r_surface_blr_cutoff_radius( "r_surface_blr_cutoff_radius", "3.3", FCVAR_NONE, "Set cutoff radius (how far field extends from each particle)" );

CUtlVector< ImpParticleWithFourInterpolants, CUtlMemoryAligned< ImpParticleWithFourInterpolants, 16 > > g_SurfaceRenderParticles;
const QAngle g_SurfaceRenderAnglesAngles( 0.0f, 0.0f, 0.0f );

static ImpParticleList s_SurfaceDrawParticles;

void Surface_SafeLightCubeUpdate( const Vector &vecRenderOrigin, Vector4D *cachedCubeColours )
{
	Vector boxColors[6];
	engine->ComputeLightingCube( vecRenderOrigin, false, boxColors );

	bool invalidOrigin = enginetrace->PointOutsideWorld( vecRenderOrigin );

	for ( int i = 0; i < 6; i++ )
	{
		if ( !IsFinite( boxColors[i].x ) || !IsFinite( boxColors[i].y ) || !IsFinite( boxColors[i].z ) )
		{
			DevWarning( "Isosurface lighting cube with infinite values!\n%s",
						invalidOrigin ? "(lighting origin is !OUTSIDE! the world)\n" : "" );
			return;
		}
	}

	for ( int i = 0; i < 6; i++ )
	{
		cachedCubeColours[i].AsVector3D() = Lerp( clamp( 2.0f * gpGlobals->frametime, 0.0f, 1.0f ), cachedCubeColours[i].AsVector3D(), boxColors[i] );
	}

	for ( int i = 0; i < 6; i++ )
	{
		if ( !IsFinite( cachedCubeColours[i].x ) || !IsFinite( cachedCubeColours[i].y ) || !IsFinite( cachedCubeColours[i].z ) ||
			 ( cachedCubeColours[i].x < -0.01f ) || ( cachedCubeColours[i].y < -0.01f ) || ( cachedCubeColours[i].z < -0.01f ) )
		{
			memset( cachedCubeColours, 0, sizeof( Vector4D ) * 6 );
			return;
		}
	}
}

static void Surface_CullOutOfViewParticles( void )
{
	int iParticlesRemoved = 0;

	for ( int i = 0; i < g_SurfaceRenderParticles.Count() - iParticlesRemoved; ++i )
	{
		ImpParticleWithFourInterpolants *imp_particle = &g_SurfaceRenderParticles[ i ];
		Vector vCenter( imp_particle->center[ 0 ], imp_particle->center[ 1 ], imp_particle->center[ 2 ] );

		if ( R_CullSphere( view->GetFrustum(), 5, &vCenter, imp_particle->scale * 24.0f ) )
		{
			*imp_particle = g_SurfaceRenderParticles[ g_SurfaceRenderParticles.Count() - iParticlesRemoved - 1 ];
			++iParticlesRemoved;
			--i;
		}
	}

	if ( iParticlesRemoved )
	{
		g_SurfaceRenderParticles.SetCountNonDestructively( g_SurfaceRenderParticles.Count() - iParticlesRemoved );
	}
}

void Surface_Draw( IClientRenderable *pClientRenderable, const Vector &vecRenderOrigin, IMaterial *pMaterial, float flCubeWidth, bool bSurfaceNoParticleCull )
{
	if ( !bSurfaceNoParticleCull )
	{
		Surface_CullOutOfViewParticles();
	}

	int nCount = g_SurfaceRenderParticles.Count();
	if ( nCount <= 0 || !pMaterial )
		return;

	s_SurfaceDrawParticles.SetCount( nCount );
	for ( int i = 0; i < nCount; ++i )
	{
		s_SurfaceDrawParticles[i] = g_SurfaceRenderParticles[i];
	}

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( pMaterial, pClientRenderable );

	Blobulator::BlobRenderInfo_t blobRenderInfo;
	blobRenderInfo.m_flCubeWidth = flCubeWidth;
	blobRenderInfo.m_flCutoffRadius = r_surface_blr_cutoff_radius.GetFloat();
	blobRenderInfo.m_flRenderRadius = r_surface_blr_render_radius.GetFloat();
	blobRenderInfo.m_flViewScale = 1.0f;
	blobRenderInfo.m_nViewID = CurrentViewID();

	Blobulator::RenderBlob( r_surface_draw_isosurface.GetBool(), pRenderContext, pMaterial, blobRenderInfo, NULL, 0, s_SurfaceDrawParticles.Base(), nCount );
}

#endif
