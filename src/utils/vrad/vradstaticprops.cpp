//========= Copyright � 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Revision: $
// $NoKeywords: $
//
// This file contains code to allow us to associate client data with bsp leaves.
//
//=============================================================================//

#include "vrad.h"
#include "mathlib/vector.h"
#include "utlbuffer.h"
#include "utlvector.h"
#include "gamebspfile.h"
#include "prop_lightmap.h"
#include "bsptreedata.h"
#include "vphysics_interface.h"
#include "studio.h"
#include "optimize.h"
#include "bsplib.h"
#include "cmodel.h"
#include "physdll.h"
#include "phyfile.h"
#include "collisionutils.h"
#include "tier1/keyvalues.h"
#include "pacifier.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/hardwareverts.h"
#include "byteswap.h"
#include "mpivrad.h"
#include "vtf/vtf.h"
#include "tier1/utldict.h"
#include "tier1/utlsymbol.h"
#include "tier3/tier3.h"

#if defined(MPI)
#include "messbuf.h"
#include "vmpi.h"
#include "vmpi_distribute_work.h"
#endif

#define ALIGN_TO_POW2(x,y) (((x)+(y-1))&~(y-1))

int g_numVradStaticPropsLightingStreams = 1;
extern bool g_bFullPropBounce;
extern bool g_bDumpPropLightmaps;
extern bool g_bDumpBumpStaticProps;

static void DumpPuntPropData( const char *name, void *data, int length )
{
	char path[MAX_PATH];
	if ( V_snprintf( path, sizeof( path ), "%s.%s.%s", source, g_bHDR ? "hdr" : "ldr", name ) >= sizeof( path ) - 1 )
		Error( "Prop diagnostic filename too long for %s\n", name );
	SaveFile( path, data, length );
	Msg( "PUNT prop diagnostic: %s (%d bytes)\n", path, length );
}

static int GetStaticPropLightingStreams()
{
	return BSPVersionIsPunt( g_BSPWriteVersion ) ? 3 : g_numVradStaticPropsLightingStreams;
}

static const TableVector g_localUpBumpBasis[NUM_BUMP_VECTS] = 
{
	// old
// 	{	OO_SQRT_2_OVER_3, 0.0f, OO_SQRT_3 },
// 	{  -OO_SQRT_6, OO_SQRT_2, OO_SQRT_3 },
// 	{  -OO_SQRT_6, -OO_SQRT_2, OO_SQRT_3 }

	// new-UP
	{	0.0f, OO_SQRT_2_OVER_3, OO_SQRT_3 },
	{  -OO_SQRT_2, -OO_SQRT_6, OO_SQRT_3 },
	{   OO_SQRT_2, -OO_SQRT_6, OO_SQRT_3 }
};

void GetStaticPropBumpNormals( const Vector& sVect, const Vector& tVect, const Vector& flatNormal, 
							   const Vector& phongNormal, Vector bumpNormals[NUM_BUMP_VECTS] )
{
	Vector tmpNormal;
	bool leftHanded;
	int i;

	assert( NUM_BUMP_VECTS == 3 );

	// Are we left or right handed?
	CrossProduct( sVect, tVect, tmpNormal );
	if( DotProduct( flatNormal, tmpNormal ) < 0.0f )
	{
		leftHanded = true;
	}
	else
	{
		leftHanded = false;
	}

	// Build a basis for the face around the phong normal
	matrix3x4_t smoothBasis;
	CrossProduct( phongNormal.Base(), sVect.Base(), smoothBasis[1] );
	VectorNormalize( smoothBasis[1] );
	CrossProduct( smoothBasis[1], phongNormal.Base(), smoothBasis[0] );
	VectorNormalize( smoothBasis[0] );
	VectorCopy( phongNormal.Base(), smoothBasis[2] );

	if( leftHanded )
	{
		VectorNegate( smoothBasis[1] );
	}

	// move the g_localUpBumpBasis into world space to create bumpNormals
	for( i = 0; i < 3; i++ )
	{
		VectorIRotate( g_localUpBumpBasis[i], smoothBasis, bumpNormals[i] );
	}
}

// identifies a vertex embedded in solid
// lighting will be copied from nearest valid neighbor
struct badVertex_t
{
	int		m_ColorVertex;
	Vector	m_Position;
	Vector	m_Normals[ NUM_BUMP_VECTS + 1 ];
};

// a final colored vertex
struct colorVertex_t
{
	Vector	m_Colors[ NUM_BUMP_VECTS + 1 ];
	Vector	m_SunWeights;
	Vector	m_Position;
	bool	m_bValid;
};

class CComputeStaticPropLightingResults
{
public:
	~CComputeStaticPropLightingResults()
	{
		m_ColorVertsArrays.PurgeAndDeleteElements();
	}
	
	CUtlVector< CUtlVector<colorVertex_t>* > m_ColorVertsArrays;
};

void NormalizeVertexBumpedLighting( Vector const *pColorNormal, Vector *pColorBumps )
{
	const Vector &linearUnbumped = *( ( const Vector * )pColorNormal );
	Vector linearBump1 = *( ( const Vector * )(pColorBumps + 0) );
	Vector linearBump2 = *( ( const Vector * )(pColorBumps + 1) );
	Vector linearBump3 = *( ( const Vector * )(pColorBumps + 2) );

	const float flNormalizationFactor = 1.0f / 3.0f;

	// find a scale factor which makes the average of the 3 bumped mapped vectors match the
	// straight up vector (if possible), so that flat bumpmapped areas match non-bumpmapped
	// areas.
	Vector bumpAverage = linearBump1;
	bumpAverage += linearBump2;
	bumpAverage += linearBump3;
	bumpAverage *= flNormalizationFactor;

	Vector correctionScale;

	if( *( int * )&bumpAverage[0] != 0 &&
		*( int * )&bumpAverage[1] != 0 &&
		*( int * )&bumpAverage[2] != 0 )
	{
		// fast path when we know that we don't have to worry about divide by zero.
		VectorDivide( linearUnbumped, bumpAverage, correctionScale );
	}
	else
	{
		correctionScale.Init( 0.0f, 0.0f, 0.0f );
		if( bumpAverage[0] != 0.0f )
		{
			correctionScale[0] = linearUnbumped[0] / bumpAverage[0];
		}
		if( bumpAverage[1] != 0.0f )
		{
			correctionScale[1] = linearUnbumped[1] / bumpAverage[1];
		}
		if( bumpAverage[2] != 0.0f )
		{
			correctionScale[2] = linearUnbumped[2] / bumpAverage[2];
		}
	}
	linearBump1 *= correctionScale;
	linearBump2 *= correctionScale;
	linearBump3 *= correctionScale;

	*((Vector *) (pColorBumps + 0)) = linearBump1;
	*((Vector *) (pColorBumps + 1)) = linearBump2;
	*((Vector *) (pColorBumps + 2)) = linearBump3;
}

//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
CUtlSymbolTable g_ForcedTextureShadowsModels;

// DON'T USE THIS FROM WITHIN A THREAD.  THERE IS A THREAD CONTEXT CREATED 
// INSIDE PropTested_t.  USE THAT INSTEAD.
IPhysicsCollision *s_pPhysCollision = NULL;

//-----------------------------------------------------------------------------
// Vrad's static prop manager
//-----------------------------------------------------------------------------

class CVradStaticPropMgr : public IVradStaticPropMgr
{
public:
	// constructor, destructor
	CVradStaticPropMgr();
	virtual ~CVradStaticPropMgr();

	// methods of IStaticPropMgr
	void Init();
	void Shutdown();

	// iterate all the instanced static props and compute their vertex lighting
	void ComputeLighting( int iThread );

private:
#if defined(MPI)
	// VMPI stuff.
	static void VMPI_ProcessStaticProp_Static( int iThread, uint64 iStaticProp, MessageBuffer *pBuf );
	static void VMPI_ReceiveStaticPropResults_Static( uint64 iStaticProp, MessageBuffer *pBuf, int iWorker );
	void VMPI_ProcessStaticProp( int iThread, int iStaticProp, MessageBuffer *pBuf );
	void VMPI_ReceiveStaticPropResults( int iStaticProp, MessageBuffer *pBuf, int iWorker );
#endif
	// local thread version
	static void ThreadComputeStaticPropLighting( int iThread, void *pUserData );
	void ComputeLightingForProp( int iThread, int iStaticProp );
	static void ThreadComputePropLightmaps( int iThread, void *pUserData );
	void ComputePropLightmap( int iThread, int iStaticProp );
	void SerializePropLightmaps();

	// Methods associated with unserializing static props
	void UnserializeModelDict( CUtlBuffer& buf, int nNameSize );
	void UnserializeModels( CUtlBuffer& buf, bool bPunt );
	void UnserializeStaticProps();

	// Creates a collision model
	void CreateCollisionModel( char const* pModelName );

private:
	// Unique static prop models
	struct StaticPropDict_t
	{
		vcollide_t		m_loadedModel;
		CPhysCollide*	m_pModel;
		Vector			m_Mins;			// Bounding box is in local coordinates
		Vector			m_Maxs;
		studiohdr_t*	m_pStudioHdr;
		CUtlBuffer		m_VtxBuf;
		CUtlVector<int>	m_textureShadowIndex;	// each texture has an index if this model casts texture shadows
		CUtlVector<int>	m_triangleMaterialIndex;// each triangle has an index if this model casts texture shadows
	};

	struct MeshData_t
	{
		CUtlVector<Vector>	m_VertColorData;
		CUtlVector<byte>	m_VertexSun;
		int					m_numVerts;
		int					m_nLod;
	};

	// A static prop instance
	struct CStaticProp
	{
		Vector					m_Origin;
		QAngle					m_Angles;
		Vector					m_mins;
		Vector					m_maxs;
		Vector					m_LightingOrigin;
		int						m_ModelIdx;
		BSPTreeDataHandle_t		m_Handle;
		CUtlVector<MeshData_t>	m_MeshData;
		CUtlBuffer					m_PropLightmap;
		int                     m_Flags;
		bool					m_bLightingOriginValid;
	};

	// Enumeration context
	struct EnumContext_t
	{
		PropTested_t* m_pPropTested;
		Ray_t const* m_pRay;
	};

	// The list of all static props
	CUtlVector <StaticPropDict_t>	m_StaticPropDict;
	CUtlVector <CStaticProp>		m_StaticProps;

	bool m_bIgnoreStaticPropTrace;

	void ComputeLighting( CStaticProp &prop, int iThread, int prop_index, CComputeStaticPropLightingResults *pResults );
	void ApplyLightingToStaticProp( CStaticProp &prop, const CComputeStaticPropLightingResults *pResults );

	bool SerializeLighting();
	void AddPolysForRayTrace();
	void BuildTriList( CStaticProp &prop );
};


//-----------------------------------------------------------------------------
// Expose IVradStaticPropMgr to vrad
//-----------------------------------------------------------------------------

static CVradStaticPropMgr	g_StaticPropMgr;
IVradStaticPropMgr* StaticPropMgr()
{
	return &g_StaticPropMgr;
}


//-----------------------------------------------------------------------------
// constructor, destructor
//-----------------------------------------------------------------------------

CVradStaticPropMgr::CVradStaticPropMgr()
{
	// set to ignore static prop traces
	m_bIgnoreStaticPropTrace = false;
}

CVradStaticPropMgr::~CVradStaticPropMgr()
{
}

//-----------------------------------------------------------------------------
// Makes sure the studio model is a static prop
//-----------------------------------------------------------------------------

bool IsStaticProp( studiohdr_t* pHdr )
{
	if (!(pHdr->flags & STUDIOHDR_FLAGS_STATIC_PROP))
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Load a file into a Utlbuf
//-----------------------------------------------------------------------------
static bool LoadFile( char const* pFileName, CUtlBuffer& buf )
{
	if ( ReadFileFromPak( GetPakFile(), pFileName, false, buf ) )
		return true;

	if ( !g_pFullFileSystem )
		return false;

	return g_pFullFileSystem->ReadFile( pFileName, NULL, buf );
}


//-----------------------------------------------------------------------------
// Constructs the file name from the model name
//-----------------------------------------------------------------------------
static char const* ConstructFileName( char const* pModelName )
{
	static char buf[1024];
	sprintf( buf, "%s%s", gamedir, pModelName );
	return buf;
}


//-----------------------------------------------------------------------------
// Computes a convex hull from a studio mesh
//-----------------------------------------------------------------------------
static CPhysConvex* ComputeConvexHull( mstudiomesh_t* pMesh, studiohdr_t *pStudioHdr  )
{
	const mstudio_meshvertexdata_t *vertData = pMesh->GetVertexData( (void *)pStudioHdr );
	Assert( vertData ); // This can only return NULL on X360 for now

	// Generate a list of all verts in the mesh
	Vector** ppVerts = (Vector**)_alloca(pMesh->numvertices * sizeof(Vector*) );
	for (int i = 0; i < pMesh->numvertices; ++i)
	{
		ppVerts[i] = vertData->Position(i);
	}

	// Generate a convex hull from the verts
	return s_pPhysCollision->ConvexFromVerts( ppVerts, pMesh->numvertices );
}


//-----------------------------------------------------------------------------
// Computes a convex hull from the studio model
//-----------------------------------------------------------------------------
CPhysCollide* ComputeConvexHull( studiohdr_t* pStudioHdr )
{
	CUtlVector<CPhysConvex*>	convexHulls;

	for (int body = 0; body < pStudioHdr->numbodyparts; ++body )
	{
		mstudiobodyparts_t *pBodyPart = pStudioHdr->pBodypart( body );
		for( int model = 0; model < pBodyPart->nummodels; ++model )
		{
			mstudiomodel_t *pStudioModel = pBodyPart->pModel( model );
			for( int mesh = 0; mesh < pStudioModel->nummeshes; ++mesh )
			{
				// Make a convex hull for each mesh
				// NOTE: This won't work unless the model has been compiled
				// with $staticprop
				mstudiomesh_t *pStudioMesh = pStudioModel->pMesh( mesh );
				convexHulls.AddToTail( ComputeConvexHull( pStudioMesh, pStudioHdr ) );
			}
		}
	}

	// Convert an array of convex elements to a compiled collision model
	// (this deletes the convex elements)
	return s_pPhysCollision->ConvertConvexToCollide( convexHulls.Base(), convexHulls.Count() );
}


//-----------------------------------------------------------------------------
// Load studio model vertex data from a file...
//-----------------------------------------------------------------------------

bool LoadStudioModel( char const* pModelName, CUtlBuffer& buf )
{
	// No luck, gotta build it	
	// Construct the file name...
	if (!LoadFile( pModelName, buf ))
	{
		Warning("Error! Unable to load model \"%s\"\n", pModelName );
		return false;
	}

	// Check that it's valid
	if (strncmp ((const char *) buf.PeekGet(), "IDST", 4) &&
		strncmp ((const char *) buf.PeekGet(), "IDAG", 4))
	{
		Warning("Error! Invalid model file \"%s\"\n", pModelName );
		return false;
	}

	if ( buf.TellPut() - buf.TellGet() < (int)sizeof( studiohdr_t ) )
		return false;

	studiohdr_t* pHdr = (studiohdr_t*)buf.PeekGet();

	if ( !Studio_ConvertPuntV51( pHdr, buf.TellPut() - buf.TellGet() ) )
		return false;

	Studio_ConvertStudioHdrToNewVersion( pHdr );

	if (pHdr->version != STUDIO_VERSION)
	{
		Warning("Error! Invalid model version \"%s\"\n", pModelName );
		return false;
	}

	if (!IsStaticProp(pHdr))
	{
		Warning("Error! To use model \"%s\"\n"
			"      as a static prop, it must be compiled with $staticprop!\n", pModelName );
		return false;
	}

	// ensure reset
	pHdr->SetToolVertexBase( NULL );

	return true;
}

bool LoadStudioCollisionModel( char const* pModelName, CUtlBuffer& buf )
{
	char tmp[1024];
	Q_strncpy( tmp, pModelName, sizeof( tmp ) );
	Q_SetExtension( tmp, ".phy", sizeof( tmp ) );
	// No luck, gotta build it	
	if (!LoadFile( tmp, buf ))
	{
		// this is not an error, the model simply has no PHY file
		return false;
	}

	phyheader_t *header = (phyheader_t *)buf.PeekGet();

	if ( header->size != sizeof(*header) || header->solidCount <= 0 )
		return false;

	return true;
}

bool LoadVTXFile( char const* pModelName, const studiohdr_t *pStudioHdr, CUtlBuffer& buf )
{
	char	filename[MAX_PATH];

	// construct filename
	Q_StripExtension( pModelName, filename, sizeof( filename ) );
	strcat( filename, ".dx90.vtx" );

	if ( !LoadFile( filename, buf ) )
	{
		Warning( "Error! Unable to load file \"%s\"\n", filename );
		return false;
	}

	OptimizedModel::FileHeader_t* pVtxHdr = (OptimizedModel::FileHeader_t *)buf.Base();

	// Check that it's valid
	if ( pVtxHdr->version != OPTIMIZED_MODEL_FILE_VERSION )
	{
		Warning( "Error! Invalid VTX file version: %d, expected %d \"%s\"\n", pVtxHdr->version, OPTIMIZED_MODEL_FILE_VERSION, filename );
		return false;
	}
	if ( pVtxHdr->checkSum != pStudioHdr->checksum )
	{
		Warning( "Error! Invalid VTX file checksum: %d, expected %d \"%s\"\n", pVtxHdr->checkSum, pStudioHdr->checksum, filename );
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Gets a vertex position from a strip index
//-----------------------------------------------------------------------------
inline static Vector* PositionFromIndex( const mstudio_meshvertexdata_t *vertData, mstudiomesh_t* pMesh, OptimizedModel::StripGroupHeader_t* pStripGroup, int i )
{
	OptimizedModel::Vertex_t* pVert = pStripGroup->pVertex( i );
	return vertData->Position( pVert->origMeshVertID );
}


//-----------------------------------------------------------------------------
// Purpose: Writes a glview text file containing the collision surface in question
// Input  : *pCollide - 
//			*pFilename - 
//-----------------------------------------------------------------------------
void DumpCollideToGlView( vcollide_t *pCollide, const char *pFilename )
{
	if ( !pCollide )
		return;

	Msg("Writing %s...\n", pFilename );

	FILE *fp = fopen( pFilename, "w" );
	for (int i = 0; i < pCollide->solidCount; ++i)
	{
		Vector *outVerts;
		int vertCount = s_pPhysCollision->CreateDebugMesh( pCollide->solids[i], &outVerts );
		int triCount = vertCount / 3;
		int vert = 0;

		unsigned char r = (i & 1) * 64 + 64;
		unsigned char g = (i & 2) * 64 + 64;
		unsigned char b = (i & 4) * 64 + 64;

		float fr = r / 255.0f;
		float fg = g / 255.0f;
		float fb = b / 255.0f;

		for ( int i = 0; i < triCount; i++ )
		{
			fprintf( fp, "3\n" );
			fprintf( fp, "%6.3f %6.3f %6.3f %.2f %.3f %.3f\n", 
				outVerts[vert].x, outVerts[vert].y, outVerts[vert].z, fr, fg, fb );
			vert++;
			fprintf( fp, "%6.3f %6.3f %6.3f %.2f %.3f %.3f\n", 
				outVerts[vert].x, outVerts[vert].y, outVerts[vert].z, fr, fg, fb );
			vert++;
			fprintf( fp, "%6.3f %6.3f %6.3f %.2f %.3f %.3f\n", 
				outVerts[vert].x, outVerts[vert].y, outVerts[vert].z, fr, fg, fb );
			vert++;
		}
		s_pPhysCollision->DestroyDebugMesh( vertCount, outVerts );
	}
	fclose( fp );
}


static bool PointInTriangle( const Vector2D &p, const Vector2D &v0, const Vector2D &v1, const Vector2D &v2 )
{
	float coords[3];
	GetBarycentricCoords2D( v0, v1, v2, p, coords );
	for ( int i = 0; i < 3; i++ )
	{
		if ( coords[i] < 0.0f || coords[i] > 1.0f )
			return false;
	}
	float sum = coords[0] + coords[1] + coords[2];
	if ( sum > 1.0f )
		return false;
	return true;
}

bool LoadFileIntoBuffer( CUtlBuffer &buf, const char *pFilename )
{
	FileHandle_t fileHandle = g_pFileSystem->Open( pFilename, "rb" );
	if ( !fileHandle )
		return false;

	// Get the file size
	int texSize = g_pFileSystem->Size( fileHandle );
	buf.EnsureCapacity( texSize );
	int nBytesRead = g_pFileSystem->Read( buf.Base(), texSize, fileHandle );
	g_pFileSystem->Close( fileHandle );
	buf.SeekPut( CUtlBuffer::SEEK_HEAD, nBytesRead );
	buf.SeekGet( CUtlBuffer::SEEK_HEAD, 0 );
	return true;
}

// keeps a list of all textures that cast shadows via alpha channel
class CShadowTextureList
{
public:
	// This loads a vtf and converts it to RGB8888 format
	unsigned char *LoadVTFRGB8888( const char *pName, int *pWidth, int *pHeight, bool *pClampU, bool *pClampV )
	{
		char szPath[MAX_PATH];
		Q_strncpy( szPath, "materials/", sizeof( szPath ) );
		Q_strncat( szPath, pName, sizeof( szPath ), COPY_ALL_CHARACTERS );
		Q_strncat( szPath, ".vtf", sizeof( szPath ), COPY_ALL_CHARACTERS );
		Q_FixSlashes( szPath, CORRECT_PATH_SEPARATOR );

		CUtlBuffer buf;
		if ( !LoadFileIntoBuffer( buf, szPath ) )
			return NULL;
		IVTFTexture *pTex = CreateVTFTexture();
		if (!pTex->Unserialize( buf ))
			return NULL;
		Msg("Loaded alpha texture %s\n", szPath );
		unsigned char *pSrcImage = pTex->ImageData( 0, 0, 0, 0, 0, 0 );
		int iWidth = pTex->Width();
		int iHeight = pTex->Height();
		ImageFormat dstFormat = IMAGE_FORMAT_RGBA8888;
		ImageFormat srcFormat = pTex->Format();
		*pClampU = (pTex->Flags() & TEXTUREFLAGS_CLAMPS) ? true : false;
		*pClampV = (pTex->Flags() & TEXTUREFLAGS_CLAMPT) ? true : false;
		unsigned char *pDstImage = new unsigned char[ImageLoader::GetMemRequired( iWidth, iHeight, 1, dstFormat, false )];

		if( !ImageLoader::ConvertImageFormat( pSrcImage, srcFormat, 
			pDstImage, dstFormat, iWidth, iHeight, 0, 0 ) )
		{
			delete[] pDstImage;
			return NULL;
		}

		*pWidth = iWidth;
		*pHeight = iHeight;
		return pDstImage;
	}

	// Checks the database for the material and loads if necessary
	// returns true if found and pIndex will be the index, -1 if no alpha shadows
	bool FindOrLoadIfValid( const char *pMaterialName, int *pIndex )
	{
		*pIndex = -1;
		int index = m_Textures.Find(pMaterialName);
		bool bFound = false;
		if ( index != m_Textures.InvalidIndex() )
		{
			bFound = true;
			*pIndex = index;
		}
		else
		{
			KeyValues *pVMT = new KeyValues("vmt");
			CUtlBuffer buf(0,0,CUtlBuffer::TEXT_BUFFER);
			LoadFileIntoBuffer( buf, pMaterialName );
			if ( pVMT->LoadFromBuffer( pMaterialName, buf ) )
			{
				bFound = true;
				if ( pVMT->FindKey("$translucent") || pVMT->FindKey("$alphatest") )
				{
					KeyValues *pBaseTexture = pVMT->FindKey("$basetexture");
					if ( pBaseTexture )
					{
						const char *pBaseTextureName = pBaseTexture->GetString();
						if ( pBaseTextureName )
						{
							int w, h;
							bool bClampU = false;
							bool bClampV = false;
							unsigned char *pImageBits = LoadVTFRGB8888( pBaseTextureName, &w, &h, &bClampU, &bClampV );
							if ( pImageBits )
							{
								int index = m_Textures.Insert( pMaterialName );
								m_Textures[index].InitFromRGB8888( w, h, pImageBits );
								*pIndex = index;
								if ( pVMT->FindKey("$nocull") )
								{
									// UNDONE: Support this? Do we need to emit two triangles?
									m_Textures[index].allowBackface = true;
								}
								m_Textures[index].clampU = bClampU;
								m_Textures[index].clampV = bClampV;
								delete[] pImageBits;
							}
						}
					}
				}

			}
			pVMT->deleteThis();
		}

		return bFound;
	}


	// iterate the textures for the model and load each one into the database
	// this is used on models marked to cast texture shadows
	void LoadAllTexturesForModel( studiohdr_t *pHdr, int *pTextureList )
	{
		for ( int i = 0; i < pHdr->numtextures; i++ )
		{
			int textureIndex = -1;
			// try to add each texture to the transparent shadow manager
			char szPath[MAX_PATH];

			// iterate quietly through all specified directories until a valid material is found
			for ( int j = 0; j < pHdr->numcdtextures; j++ )
			{
				Q_strncpy( szPath, "materials/", sizeof( szPath ) );
				Q_strncat( szPath, pHdr->pCdtexture( j ), sizeof( szPath ) );
				const char *textureName = pHdr->pTexture( i )->pszName();
				Q_strncat( szPath, textureName, sizeof( szPath ), COPY_ALL_CHARACTERS );
				Q_strncat( szPath, ".vmt", sizeof( szPath ), COPY_ALL_CHARACTERS );
				Q_FixSlashes( szPath, CORRECT_PATH_SEPARATOR );
				if ( FindOrLoadIfValid( szPath, &textureIndex ) )
					break;
			}

			pTextureList[i] = textureIndex;
		}
	}
	
	int AddMaterialEntry( int shadowTextureIndex, const Vector2D &t0, const Vector2D &t1, const Vector2D &t2 )
	{
		int index = m_MaterialEntries.AddToTail();
		m_MaterialEntries[index].textureIndex = shadowTextureIndex;
		m_MaterialEntries[index].uv[0] = t0;
		m_MaterialEntries[index].uv[1] = t1;
		m_MaterialEntries[index].uv[2] = t2;
		return index;
	}

	// HACKHACK: Compute the average coverage for this triangle by sampling the AABB of its texture space
	float ComputeCoverageForTriangle( int shadowTextureIndex, const Vector2D &t0, const Vector2D &t1, const Vector2D &t2 )
	{
		float umin = min(t0.x, t1.x);
		umin = min(umin, t2.x);
		float umax = max(t0.x, t1.x);
		umax = max(umax, t2.x);

		float vmin = min(t0.y, t1.y);
		vmin = min(vmin, t2.y);
		float vmax = max(t0.y, t1.y);
		vmax = max(vmax, t2.y);

		// UNDONE: Do something about tiling
		umin = clamp(umin, 0, 1);
		umax = clamp(umax, 0, 1);
		vmin = clamp(vmin, 0, 1);
		vmax = clamp(vmax, 0, 1);
		Assert(umin>=0.0f && umax <= 1.0f);
		Assert(vmin>=0.0f && vmax <= 1.0f);
		const alphatexture_t &tex = m_Textures.Element(shadowTextureIndex);
		int u0 = umin * (tex.width-1);
		int u1 = umax * (tex.width-1);
		int v0 = vmin * (tex.height-1);
		int v1 = vmax * (tex.height-1);

		int total = 0;
		int count = 0;
		for ( int v = v0; v <= v1; v++ )
		{
			int row = (v * tex.width);
			for ( int u = u0; u <= u1; u++ )
			{
				total += tex.pAlphaTexels[row + u];
				count++;
			}
		}
		if ( count )
		{
			float coverage = float(total) / (count * 255.0f);
			return coverage;
		}
		return 1.0f;
	}
	
	int SampleMaterial( int materialIndex, const Vector &coords, bool bBackface )
	{
		const materialentry_t &mat = m_MaterialEntries[materialIndex];
		const alphatexture_t &tex = m_Textures.Element(m_MaterialEntries[materialIndex].textureIndex);
		if ( bBackface && !tex.allowBackface )
			return 0;
		Vector2D uv = coords.x * mat.uv[0] + coords.y * mat.uv[1] + coords.z * mat.uv[2];
		// bilinear filtered sample
		float ou = uv[0] * tex.width;
		float ov = uv[1] * tex.height;
		int u = floor( ou );
		int v = floor( ov );
		int u1 = u+1;
		int v1 = v+1;
		u &= (tex.width-1);
		u1 &= (tex.width-1);
		v &= (tex.height-1);
		v1 &= (tex.height-1);
		float lerpU = ou - u;
		float lerpV = ov - v;
		int x = (tex.pAlphaTexels[v * tex.width + u] * (1-lerpU)) + (lerpU*tex.pAlphaTexels[v * tex.width + u1]);
		int y = (tex.pAlphaTexels[v1 * tex.width + u] * (1-lerpU)) + (lerpU*tex.pAlphaTexels[v1 * tex.width + u1]);
		return int( x * (1-lerpV) + (y*lerpV) );
	}

	void GetMapping( int shadowTextureIndex, int *pWidth, int *pHeight )
	{
		*pWidth = m_Textures[shadowTextureIndex].width;
		*pHeight = m_Textures[shadowTextureIndex].height;
	}

	struct alphatexture_t 
	{
		short width;
		short height;
		bool allowBackface;
		bool clampU;
		bool clampV;
		unsigned char *pAlphaTexels;

		void InitFromRGB8888( int w, int h, unsigned char *pTexels )
		{
			width = w;
			height = h;
			pAlphaTexels = new unsigned char[w*h];
			for ( int i = 0; i < h; i++ )
			{
				for ( int j = 0; j < w; j++ )
				{
					int index = (i*w) + j;
					pAlphaTexels[index] = pTexels[index*4 + 3];
				}
			}
		}
	};
	struct materialentry_t
	{
		int textureIndex;
		Vector2D uv[3];
	};
	// this is the list of textures we've loaded
	// only load each one once
	CUtlDict< alphatexture_t, unsigned short > m_Textures;
	CUtlVector<materialentry_t> m_MaterialEntries;
};

// global to keep the shadow-casting texture list and their alpha bits
CShadowTextureList g_ShadowTextureList;

float ComputeCoverageFromTexture( float b0, float b1, float b2, int32 hitID )
{
	const float alphaScale = 1.0f / 255.0f;
	// UNDONE: Pass ray down to determine backfacing?
	//Vector normal( tri.m_flNx, tri.m_flNy, tri.m_flNz );
	//bool bBackface = DotProduct(delta, tri.N) > 0 ? true : false;
	Vector coords(b0,b1,b2);
	return alphaScale * g_ShadowTextureList.SampleMaterial( g_RtEnv.GetTriangleMaterial(hitID), coords, false );
}

// this is here to strip models/ or .mdl or whatnot
void CleanModelName( const char *pModelName, char *pOutput, int outLen )
{
	// strip off leading models/ if it exists
	const char *pModelDir = "models/";
	int modelLen = Q_strlen(pModelDir);

	if ( !Q_strnicmp(pModelName, pModelDir, modelLen ) )
	{
		pModelName += modelLen;
	}
	Q_strncpy( pOutput, pModelName, outLen );

	// truncate any .mdl extension
	char *dot = strchr(pOutput,'.');
	if ( dot )
	{
		*dot = 0;
	}
}

int LoadShadowTexture( const char *pMaterialName )
{
	int textureIndex = -1;
	// try to add each texture to the transparent shadow manager
	char szPath[MAX_PATH];

	Q_strncpy( szPath, "materials/", sizeof( szPath ) );
	Q_strncat( szPath, pMaterialName, sizeof( szPath ), COPY_ALL_CHARACTERS );
	Q_strncat( szPath, ".vmt", sizeof( szPath ), COPY_ALL_CHARACTERS );
	Q_FixSlashes( szPath, CORRECT_PATH_SEPARATOR );
	g_ShadowTextureList.FindOrLoadIfValid( szPath, &textureIndex );
	return textureIndex;
}

int AddShadowTextureTriangle( int shadowTextureIndex, const Vector2D &t0, const Vector2D &t1, const Vector2D &t2 )
{
	return g_ShadowTextureList.AddMaterialEntry(shadowTextureIndex, t0, t1, t2 );
}

float ComputeCoverageForTriangle( int shadowTextureIndex, const Vector2D &t0, const Vector2D &t1, const Vector2D &t2 )
{
	return g_ShadowTextureList.ComputeCoverageForTriangle(shadowTextureIndex, t0, t1, t2 );
}

void GetShadowTextureMapping( int shadowTextureIndex, int *pWidth, int *pHeight )
{
	g_ShadowTextureList.GetMapping( shadowTextureIndex, pWidth, pHeight );
}

void ForceTextureShadowsOnModel( const char *pModelName )
{
	char buf[1024];
	CleanModelName( pModelName, buf, sizeof(buf) );
	if ( !g_ForcedTextureShadowsModels.Find(buf).IsValid())
	{
		g_ForcedTextureShadowsModels.AddString(buf);
	}
}

bool IsModelTextureShadowsForced( const char *pModelName )
{
	char buf[1024];
	CleanModelName( pModelName, buf, sizeof(buf) );
	return g_ForcedTextureShadowsModels.Find(buf).IsValid();
}


//-----------------------------------------------------------------------------
// Creates a collision model (based on the render geometry!)
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::CreateCollisionModel( char const* pModelName )
{
	CUtlBuffer buf;
	CUtlBuffer bufvtx;
	CUtlBuffer bufphy;

	int i = m_StaticPropDict.AddToTail();
	m_StaticPropDict[i].m_pModel = NULL;
	m_StaticPropDict[i].m_pStudioHdr = NULL;

	if ( !LoadStudioModel( pModelName, buf ) )
	{
		VectorCopy( vec3_origin, m_StaticPropDict[i].m_Mins );
		VectorCopy( vec3_origin, m_StaticPropDict[i].m_Maxs );
		return;
	}

	studiohdr_t* pHdr = (studiohdr_t*)buf.Base();

	VectorCopy( pHdr->hull_min, m_StaticPropDict[i].m_Mins );
	VectorCopy( pHdr->hull_max, m_StaticPropDict[i].m_Maxs );

	if ( LoadStudioCollisionModel( pModelName, bufphy ) )
	{
		phyheader_t header;
		bufphy.Get( &header, sizeof(header) );

		vcollide_t *pCollide = &m_StaticPropDict[i].m_loadedModel;
		s_pPhysCollision->VCollideLoad( pCollide, header.solidCount, (const char *)bufphy.PeekGet(), bufphy.TellPut() - bufphy.TellGet() );
		m_StaticPropDict[i].m_pModel = m_StaticPropDict[i].m_loadedModel.solids[0];

		/*
		static int propNum = 0;
		char tmp[128];
		sprintf( tmp, "staticprop%03d.txt", propNum );
		DumpCollideToGlView( pCollide, tmp );
		++propNum;
		*/
	}
	else
	{
		// mark this as unused
		m_StaticPropDict[i].m_loadedModel.solidCount = 0;

		// CPhysCollide* pPhys = CreatePhysCollide( pHdr, pVtxHdr );
		m_StaticPropDict[i].m_pModel = ComputeConvexHull( pHdr );
	}

	// clone it
	m_StaticPropDict[i].m_pStudioHdr = (studiohdr_t *)malloc( buf.Size() );
	memcpy( m_StaticPropDict[i].m_pStudioHdr, (studiohdr_t*)buf.Base(), buf.Size() );

	if ( !LoadVTXFile( pModelName, m_StaticPropDict[i].m_pStudioHdr, m_StaticPropDict[i].m_VtxBuf ) )
	{
		// failed, leave state identified as disabled
		m_StaticPropDict[i].m_VtxBuf.Purge();
	}

	if ( g_bTextureShadows )
	{
		if ( (pHdr->flags & STUDIOHDR_FLAGS_CAST_TEXTURE_SHADOWS) || IsModelTextureShadowsForced(pModelName) )
		{
			m_StaticPropDict[i].m_textureShadowIndex.RemoveAll();
			m_StaticPropDict[i].m_triangleMaterialIndex.RemoveAll();
			m_StaticPropDict[i].m_textureShadowIndex.AddMultipleToTail( pHdr->numtextures );
			g_ShadowTextureList.LoadAllTexturesForModel( pHdr, m_StaticPropDict[i].m_textureShadowIndex.Base() );
		}
	}
}


//-----------------------------------------------------------------------------
// Unserialize static prop model dictionary
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::UnserializeModelDict( CUtlBuffer& buf, int nNameSize )
{
	const int nCount = buf.GetInt();
	if ( !buf.IsValid() || nCount < 0 || nCount > buf.GetBytesRemaining() / nNameSize )
		Error( "Invalid static prop model dictionary\n" );
	for ( int i = 0; i < nCount; ++i )
	{
		char name[STATIC_PROP_NAME_LENGTH_PUNT + 1];
		buf.Get( name, nNameSize );
		name[nNameSize] = 0;
		CreateCollisionModel( name );
	}
}

void CVradStaticPropMgr::UnserializeModels( CUtlBuffer& buf, bool bPunt )
{
	const int nCount = buf.GetInt();
	const int nRecordSize = bPunt ? sizeof( StaticPropLumpPuntV12_t ) : sizeof( StaticPropLump_t );
	if ( !buf.IsValid() || nCount < 0 || nCount > buf.GetBytesRemaining() / nRecordSize )
		Error( "Invalid static prop instance data\n" );
	m_StaticProps.AddMultipleToTail( nCount );
	for ( int i = 0; i < nCount; ++i )
	{
		CStaticProp &prop = m_StaticProps[i];
		if ( bPunt )
		{
			StaticPropLumpPuntV12_t lump;
			buf.Get( &lump, sizeof( lump ) );
			prop.m_Origin = lump.m_Origin;
			prop.m_Angles = lump.m_Angles;
			prop.m_LightingOrigin = lump.m_LightingOrigin;
			prop.m_ModelIdx = lump.m_PropType;
			prop.m_Flags = lump.m_Flags;
		}
		else
		{
			StaticPropLump_t lump;
			buf.Get( &lump, sizeof( lump ) );
			prop.m_Origin = lump.m_Origin;
			prop.m_Angles = lump.m_Angles;
			prop.m_LightingOrigin = lump.m_LightingOrigin;
			prop.m_ModelIdx = lump.m_PropType;
			prop.m_Flags = lump.m_Flags;
		}
		if ( !m_StaticPropDict.IsValidIndex( prop.m_ModelIdx ) )
			Error( "Invalid static prop model index %d\n", prop.m_ModelIdx );
		prop.m_bLightingOriginValid = ( prop.m_Flags & STATIC_PROP_USE_LIGHTING_ORIGIN ) != 0;
		prop.m_Handle = TREEDATA_INVALID_HANDLE;
	}
}

//-----------------------------------------------------------------------------
// Unserialize static props
//-----------------------------------------------------------------------------

void CVradStaticPropMgr::UnserializeStaticProps()
{
	// Unserialize static props, insert them into the appropriate leaves
	GameLumpHandle_t handle = g_GameLumps.GetGameLumpHandle( GAMELUMP_STATIC_PROPS );
	int size = g_GameLumps.GameLumpSize( handle );
	if (!size)
		return;

	const int nLumpVersion = g_GameLumps.GetGameLumpVersion( handle );
	const bool bPunt = nLumpVersion == GAMELUMP_STATIC_PROPS_PUNT_VERSION;
	if ( !bPunt && nLumpVersion != GAMELUMP_STATIC_PROPS_VERSION )
	{
		Error( "Cannot load the static props... encountered a stale map version. Re-vbsp the map." );
	}

	if ( g_GameLumps.GetGameLump( handle ) )
	{
		CUtlBuffer buf( g_GameLumps.GetGameLump(handle), size, CUtlBuffer::READ_ONLY );
		UnserializeModelDict( buf, bPunt ? STATIC_PROP_NAME_LENGTH_PUNT : STATIC_PROP_NAME_LENGTH );

		// Skip the leaf list data
		const int nLeafCount = buf.GetInt();
		if ( !buf.IsValid() || nLeafCount < 0 || nLeafCount > buf.GetBytesRemaining() / (int)sizeof( StaticPropLeafLump_t ) )
			Error( "Invalid static prop leaf list\n" );
		buf.SeekGet( CUtlBuffer::SEEK_CURRENT, nLeafCount * sizeof( StaticPropLeafLump_t ) );

		UnserializeModels( buf, bPunt );
	}
}

//-----------------------------------------------------------------------------
// Level init, shutdown
//-----------------------------------------------------------------------------

void CVradStaticPropMgr::Init()
{
	CreateInterfaceFn physicsFactory = GetPhysicsFactory();
	if ( !physicsFactory )
		Error( "Unable to load vphysics DLL." );
		
	s_pPhysCollision = (IPhysicsCollision *)physicsFactory( VPHYSICS_COLLISION_INTERFACE_VERSION, NULL );
	if( !s_pPhysCollision )
	{
		Error( "Unable to get '%s' for physics interface.", VPHYSICS_COLLISION_INTERFACE_VERSION );
		return;
	}

	// Read in static props that have been compiled into the bsp file
	UnserializeStaticProps();
}

void CVradStaticPropMgr::Shutdown()
{

	// Remove all static prop model data
	for (int i = m_StaticPropDict.Count(); --i >= 0; )
	{
		studiohdr_t *pStudioHdr = m_StaticPropDict[i].m_pStudioHdr;
		if ( pStudioHdr )
		{
			if ( pStudioHdr->GetToolVertexBase() )
			{
				free( pStudioHdr->GetToolVertexBase() );
			}
			free( pStudioHdr );
		}
	}

	m_StaticProps.Purge();
	m_StaticPropDict.Purge();
}

void ComputeLightmapColor( dface_t* pFace, Vector &color )
{
	texinfo_t* pTex = &texinfo[pFace->texinfo];
	if ( pTex->flags & SURF_SKY )
	{
		// sky ambient already accounted for in direct component
		return;
	}
}

bool PositionInSolid( Vector &position )
{
	int ndxLeaf = PointLeafnum( position );
	if ( dleafs[ndxLeaf].contents & CONTENTS_SOLID )
	{
		// position embedded in solid
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Trace from a vertex to each direct light source, accumulating its contribution.
//-----------------------------------------------------------------------------
void ComputeDirectLightingAtPoint( Vector &position, Vector *normals, Vector *outColors, int numNormals, int iThread,
								   int static_prop_id_to_skip=-1, int nLFlags = 0, float *pSunContribution = NULL,
								   Vector *pVertexSunWeights = NULL )
{
	SSE_sampleLightOutput_t	sampleOutput;

	for ( int k = 0; k < numNormals; ++ k )
	{
		outColors[k].Init();
	}

	// Iterate over all direct lights and accumulate their contribution
	int cluster = ClusterFromPoint( position );
	for ( directlight_t *dl = activelights; dl != NULL; dl = dl->next )
	{
		if ( dl->light.style )
		{
			// skip lights with style
			continue;
		}

		// is this lights cluster visible?
		if ( !PVSCheck( dl->pvs, cluster ) )
			continue;

		// push the vertex towards the light to avoid surface acne
		Vector adjusted_pos = position;
		float flEpsilon = 0.0;

		const float flFudgeFactor = 4.0;

		if  (dl->light.type != emit_skyambient)
		{
			// push towards the light
			Vector fudge;
			if ( dl->light.type == emit_skylight )
				fudge = -( dl->light.normal);
			else
			{
				fudge = dl->light.origin-position;
				VectorNormalize( fudge );
			}
			fudge *= flFudgeFactor;
			adjusted_pos += fudge;
		}
		else 
		{
			// push out along normal
			adjusted_pos += flFudgeFactor * normals[0];
//			flEpsilon = 1.0;
		}

		FourVectors adjusted_pos4;
		adjusted_pos4.DuplicateVector( adjusted_pos );

		FourVectors normal4;
		switch( numNormals )
		{
		case 4:
			normal4.LoadAndSwizzle( normals[0], normals[1], normals[2], normals[3] );
			break;
		case 3:
			normal4.LoadAndSwizzle( normals[0], normals[1], normals[2], normals[0] );
			break;
		default:
			normal4.DuplicateVector( normals[0] );
			break;
		}

		GatherSampleLightSSE( sampleOutput, dl, -1, adjusted_pos4, &normal4,
			1, // numNormals, really it's number of FourVectors passed
			iThread, nLFlags | GATHERLFLAGS_FORCE_FAST,
			static_prop_id_to_skip, flEpsilon );
		
        CUtlMemoryAligned<float, 16> flFalloffF, flDot0F;
        flFalloffF.EnsureCapacity(4);
        flDot0F.EnsureCapacity(4);
        _mm_store_ps( flFalloffF.Base(), sampleOutput.m_flFalloff );
        _mm_store_ps( flDot0F.Base(), sampleOutput.m_flDot[0] );

		if ( ( pSunContribution || pVertexSunWeights ) && dl->light.type == emit_skylight && !dl->m_bSkyLightIsDirectionalLight )
		{
			if ( pSunContribution )
			{
				for ( int k = 0; k < numNormals; ++k )
					pSunContribution[k] += flDot0F[k];
			}
			if ( pVertexSunWeights )
			{
				const Vector projected( flDot0F[1], flDot0F[2], flDot0F[3] );
				const float flSum = projected.x + projected.y + projected.z;
				if ( flSum > 0.0f )
				{
					VectorMA( *pVertexSunWeights, flDot0F[0] / flSum, projected, *pVertexSunWeights );
				}
			}
			continue;
		}

		for ( int k = 0; k < numNormals; ++ k )
		{
			VectorMA( outColors[k],
				flFalloffF[k] * flDot0F[k],
				dl->light.intensity,
				outColors[k] );
		}
	}
}

//-----------------------------------------------------------------------------
// Takes the results from a ComputeLighting call and applies it to the static prop in question.
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::ApplyLightingToStaticProp( CStaticProp &prop, const CComputeStaticPropLightingResults *pResults )
{
	if ( pResults->m_ColorVertsArrays.Count() == 0 )
		return;

	StaticPropDict_t &dict = m_StaticPropDict[prop.m_ModelIdx];
	studiohdr_t	*pStudioHdr = dict.m_pStudioHdr;
	OptimizedModel::FileHeader_t *pVtxHdr = (OptimizedModel::FileHeader_t *)dict.m_VtxBuf.Base();
	Assert( pStudioHdr && pVtxHdr );

	const int numVertexLightComponents = GetStaticPropLightingStreams();
	const bool bStoreSun = BSPVersionIsPunt( g_BSPWriteVersion ) && numVertexLightComponents == 3;
	int iCurColorVertsArray = 0;
	for ( int bodyID = 0; bodyID < pStudioHdr->numbodyparts; ++bodyID )
	{
		OptimizedModel::BodyPartHeader_t* pVtxBodyPart = pVtxHdr->pBodyPart( bodyID );
		mstudiobodyparts_t *pBodyPart = pStudioHdr->pBodypart( bodyID );

		for ( int modelID = 0; modelID < pBodyPart->nummodels; ++modelID )
		{
			OptimizedModel::ModelHeader_t* pVtxModel = pVtxBodyPart->pModel( modelID );
			mstudiomodel_t *pStudioModel = pBodyPart->pModel( modelID );

			const CUtlVector<colorVertex_t> &colorVerts = *pResults->m_ColorVertsArrays[iCurColorVertsArray++];
			
			for ( int nLod = 0; nLod < pVtxHdr->numLODs; nLod++ )
			{
				OptimizedModel::ModelLODHeader_t *pVtxLOD = pVtxModel->pLOD( nLod );

				for ( int nMesh = 0; nMesh < pStudioModel->nummeshes; ++nMesh )
				{
					mstudiomesh_t* pMesh = pStudioModel->pMesh( nMesh );
					OptimizedModel::MeshHeader_t* pVtxMesh = pVtxLOD->pMesh( nMesh );

					for ( int nGroup = 0; nGroup < pVtxMesh->numStripGroups; ++nGroup )
					{
						OptimizedModel::StripGroupHeader_t* pStripGroup = pVtxMesh->pStripGroup( nGroup );
						int nMeshIdx = prop.m_MeshData.AddToTail();
						prop.m_MeshData[nMeshIdx].m_VertColorData.AddMultipleToTail( pStripGroup->numVerts * numVertexLightComponents );
						if ( bStoreSun )
							prop.m_MeshData[nMeshIdx].m_VertexSun.SetCount( pStripGroup->numVerts * numVertexLightComponents );
						prop.m_MeshData[nMeshIdx].m_numVerts = pStripGroup->numVerts;
						prop.m_MeshData[nMeshIdx].m_nLod = nLod;

						for ( int nVertex = 0; nVertex < pStripGroup->numVerts; ++nVertex )
						{
							int nIndex = pMesh->vertexoffset + pStripGroup->pVertex( nVertex )->origMeshVertID;

							Assert( nIndex < pStudioModel->numvertices );
							
							if ( numVertexLightComponents <= 1 )
							{
								prop.m_MeshData[nMeshIdx].m_VertColorData[nVertex] = colorVerts[nIndex].m_Colors[0];
							}
							else for ( int k = 0 ; k < numVertexLightComponents; ++ k )
							{
								const int sample = nVertex * numVertexLightComponents + k;
								prop.m_MeshData[nMeshIdx].m_VertColorData[sample] = colorVerts[nIndex].m_Colors[k + 1];
								if ( bStoreSun )
								{
									const Vector &weights = colorVerts[nIndex].m_SunWeights;
									const float flTotal = weights.x + weights.y + weights.z;
									const float flSun = clamp( weights[k] / MAX( flTotal, 1.0f ), 0.0f, 1.0f );
									prop.m_MeshData[nMeshIdx].m_VertexSun[sample] = (byte)( flSun * 255.0f + 0.5f );
								}
							}
						}
					}
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Trace rays from each unique vertex, accumulating direct and indirect
// sources at each ray termination. Use the winding data to distribute the unique vertexes
// into the rendering layout.
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::ComputeLighting( CStaticProp &prop, int iThread, int prop_index, CComputeStaticPropLightingResults *pResults )
{
	CUtlVector<badVertex_t>		badVerts;

	StaticPropDict_t &dict = m_StaticPropDict[prop.m_ModelIdx];
	studiohdr_t	*pStudioHdr = dict.m_pStudioHdr;
	OptimizedModel::FileHeader_t *pVtxHdr = (OptimizedModel::FileHeader_t *)dict.m_VtxBuf.Base();
	if ( !pStudioHdr || !pVtxHdr )
	{
		// must have model and its verts for lighting computation
		// game will fallback to fullbright
		return;
	}

	const bool bStoreSun = BSPVersionIsPunt( g_BSPWriteVersion );
	int nGatherFlags = ( prop.m_Flags & STATIC_PROP_IGNORE_NORMALS ) ? GATHERLFLAGS_IGNORE_NORMALS : 0;
	nGatherFlags |= ( prop.m_Flags & STATIC_PROP_NO_PER_VERTEX_LIGHTING ) ? GATHERLFLAGS_NO_OCCLUSION : 0;

#if defined(MPI)
	VMPI_SetCurrentStage( "ComputeLighting" );
#endif
	
	for ( int bodyID = 0; bodyID < pStudioHdr->numbodyparts; ++bodyID )
	{
		mstudiobodyparts_t *pBodyPart = pStudioHdr->pBodypart( bodyID );

		for ( int modelID = 0; modelID < pBodyPart->nummodels; ++modelID )
		{
			mstudiomodel_t *pStudioModel = pBodyPart->pModel( modelID );
			int numSampleNormals = ( GetStaticPropLightingStreams() > 1 ) ? (NUM_BUMP_VECTS + 1) : 1;

			// light all unique vertexes
			CUtlVector<colorVertex_t> *pColorVertsArray = new CUtlVector<colorVertex_t>;
			pResults->m_ColorVertsArrays.AddToTail( pColorVertsArray );
			
			CUtlVector<colorVertex_t> &colorVerts = *pColorVertsArray; 
			colorVerts.EnsureCount( pStudioModel->numvertices );
			memset( colorVerts.Base(), 0, colorVerts.Count() * sizeof(colorVertex_t) );

			int numVertexes = 0;
			for ( int meshID = 0; meshID < pStudioModel->nummeshes; ++meshID )
			{
				mstudiomesh_t *pStudioMesh = pStudioModel->pMesh( meshID );
				const mstudio_meshvertexdata_t *vertData = pStudioMesh->GetVertexData((void *)pStudioHdr);
				Assert( vertData ); // This can only return NULL on X360 for now
				for ( int vertexID = 0; vertexID < pStudioMesh->numvertices; ++vertexID )
				{
					Vector sampleNormals[ NUM_BUMP_VECTS + 1 ];
					Vector samplePosition;
					// transform position and normal into world coordinate system
					matrix3x4_t	matrix;
					AngleMatrix( prop.m_Angles, prop.m_Origin, matrix );
					VectorTransform( *vertData->Position( vertexID ), matrix, samplePosition );
					AngleMatrix( prop.m_Angles, matrix );
					VectorTransform( *vertData->Normal( vertexID ), matrix, sampleNormals[0] );

					if( numSampleNormals > 1 )
					{
						Vector *bumpVects = &sampleNormals[1];
						Vector4D *vecTangentS = vertData->HasTangentData() ? vertData->TangentS( vertexID ) : NULL;
						if ( !vecTangentS )
						{
							sampleNormals[1] = sampleNormals[0];
							sampleNormals[2] = sampleNormals[0];
							sampleNormals[3] = sampleNormals[0];
						}
						else
						{
							Vector vecTexS;
							VectorTransform( vecTangentS->AsVector3D(), matrix, vecTexS );

							Vector vecTexT;
							CrossProduct( sampleNormals[0], vecTexS, vecTexT );
							vecTexT.NormalizeInPlace();

							// recompute S-vector to have S, T, N as an orthonormal basis for hl2 vectors
							CrossProduct( vecTexT, sampleNormals[0], vecTexS );
							
							// respect the flip-factor for T-vector
							vecTexT *= vecTangentS->w;

							GetStaticPropBumpNormals(
								vecTexS, vecTexT,
								sampleNormals[0], 
								sampleNormals[0],
								bumpVects );
						}

//			// Test code: use vertex normal instead of hl2-basis-vectors
// 			sampleNormals[1] = sampleNormals[0];
// 			sampleNormals[2] = sampleNormals[0];
// 			sampleNormals[3] = sampleNormals[0];
					}

// 					// Test code: emit hl2-basis-vectors as colors
// 					if ( 1 ) for ( int k = 0; k < numSampleNormals; ++ k )
// 					{
// 						colorVerts[numVertexes].m_Colors[k] = ( sampleNormals[k] + Vector(1.0,1.0,1.0) ) * 50.0f;
// 					} else

					if ( !g_bSkipPropSolidTest && PositionInSolid( samplePosition ) )
					{
						// vertex is in solid, add to the bad list, and recover later
						badVertex_t badVertex;
						badVertex.m_ColorVertex = numVertexes;
						badVertex.m_Position = samplePosition;
						memcpy( badVertex.m_Normals, sampleNormals, sizeof( badVertex.m_Normals ) );
						badVerts.AddToTail( badVertex );			
					}
					else
					{
						Vector direct_pos=samplePosition;
						int skip_prop = -1;
						if ( g_bDisablePropSelfShadowing || ( prop.m_Flags & STATIC_PROP_NO_SELF_SHADOWING ) )
						{
							skip_prop = prop_index;
						}

						Vector directColors[ NUM_BUMP_VECTS + 1 ];
						memset( directColors, 0, sizeof( directColors ) );
						ComputeDirectLightingAtPoint( direct_pos,
													  sampleNormals, directColors, numSampleNormals,
													  iThread,
													  skip_prop, nGatherFlags, NULL,
													  bStoreSun ? &colorVerts[numVertexes].m_SunWeights : NULL );
						Vector indirectColors[ NUM_BUMP_VECTS + 1 ];
						memset( indirectColors, 0, sizeof( indirectColors ) );

						if (g_bShowStaticPropNormals)
						{
							directColors[0] = sampleNormals[0];
							directColors[0] += Vector(1.0,1.0,1.0);
							directColors[0] *= 50.0;
							directColors[1] = directColors[0];
							directColors[2] = directColors[0];
							directColors[3] = directColors[0];
						}
						else
						{
							if (numbounce >= 1)
							{
								ComputeIndirectLightingAtPoint( 
									samplePosition, sampleNormals, 
									indirectColors, numSampleNormals, iThread, !g_bFullPropBounce,
									( prop.m_Flags & STATIC_PROP_IGNORE_NORMALS) != 0 );
							}
						}

						if ( numbounce && !g_bShowStaticPropNormals && !( nGatherFlags & ( GATHERLFLAGS_IGNORE_NORMALS | GATHERLFLAGS_NO_OCCLUSION ) ) )
						{
							const float visibility = ComputeAmbientVisibility( samplePosition, sampleNormals[0], skip_prop );
							for ( int k = 0; k < numSampleNormals; ++k )
								indirectColors[k] *= visibility;
						}
						colorVerts[numVertexes].m_bValid = true;
						colorVerts[numVertexes].m_Position = samplePosition;
						for ( int k = 0; k < numSampleNormals; ++ k )
						{
							VectorAdd( directColors[k], indirectColors[k], colorVerts[numVertexes].m_Colors[k] );
						}
						if ( numSampleNormals > 1 )
						{
							Vector *pColors = colorVerts[numVertexes].m_Colors;
							NormalizeVertexBumpedLighting( pColors, pColors + 1 );
						}
					}
					
					numVertexes++;
				}
			}
			
			// color in the bad vertexes
			// when entire model has no lighting origin and no valid neighbors
			// must punt, leave black coloring
			if ( badVerts.Count() && ( prop.m_bLightingOriginValid || badVerts.Count() != numVertexes ) )
			{
				for ( int nBadVertex = 0; nBadVertex < badVerts.Count(); nBadVertex++ )
				{		
					Vector bestPosition;
					if ( prop.m_bLightingOriginValid )
					{
						// use the specified lighting origin
						VectorCopy( prop.m_LightingOrigin, bestPosition );
					}
					else
					{
						// find the closest valid neighbor
						int best = 0;
						float closest = FLT_MAX;
						for ( int nColorVertex = 0; nColorVertex < numVertexes; nColorVertex++ )
						{
							if ( !colorVerts[nColorVertex].m_bValid )
							{
								// skip invalid neighbors
								continue;
							}
							Vector delta;
							VectorSubtract( colorVerts[nColorVertex].m_Position, badVerts[nBadVertex].m_Position, delta );
							float distance = VectorLength( delta );
							if ( distance < closest )
							{
								closest = distance;
								best    = nColorVertex;
							}
						}

						// use the best neighbor as the direction to crawl
						VectorCopy( colorVerts[best].m_Position, bestPosition );
					}

					// crawl toward best position
					// subdivide to determine a closer valid point to the bad vertex, and re-light
					Vector midPosition;
					int numIterations = 20;
					while ( --numIterations > 0 )
					{
						VectorAdd( bestPosition, badVerts[nBadVertex].m_Position, midPosition );
						VectorScale( midPosition, 0.5f, midPosition );
						if ( PositionInSolid( midPosition ) )
							break;
						bestPosition = midPosition;
					}

					Vector directColors[ NUM_BUMP_VECTS + 1 ];
					memset( directColors, 0, sizeof( directColors ) );
					Vector indirectColors[ NUM_BUMP_VECTS + 1 ];
					memset( indirectColors, 0, sizeof( indirectColors ) );

					const int idxColorVertex = badVerts[nBadVertex].m_ColorVertex;
					ComputeDirectLightingAtPoint( bestPosition, badVerts[nBadVertex].m_Normals,
						directColors, numSampleNormals, iThread, -1, 0, NULL,
						bStoreSun ? &colorVerts[idxColorVertex].m_SunWeights : NULL );
					ComputeIndirectLightingAtPoint( bestPosition, badVerts[nBadVertex].m_Normals,
						indirectColors, numSampleNormals, iThread, !g_bFullPropBounce );

					// save results, not changing valid status
					// to ensure this offset position is not considered as a viable candidate
					colorVerts[idxColorVertex].m_Position = bestPosition;
					for ( int k = 0; k < numSampleNormals; ++ k )
					{
						VectorAdd( directColors[k], indirectColors[k], colorVerts[idxColorVertex].m_Colors[k] );
					}
					if ( numSampleNormals > 1 )
					{
						Vector *pColors = colorVerts[idxColorVertex].m_Colors;
						NormalizeVertexBumpedLighting( pColors, pColors + 1 );
					}
				}
			}
			
			// discard bad verts
			badVerts.Purge();
		}
	}
}

static const int PROP_LIGHTMAP_BASIS_COUNT = NUM_BUMP_VECTS + 1;

struct PropLightmapVertex_t
{
	Vector2D m_UV;
	Vector m_Position;
	Vector m_Normals[PROP_LIGHTMAP_BASIS_COUNT];
};

struct PropLightmapSample_t
{
	Vector m_Position;
	Vector m_Normals[PROP_LIGHTMAP_BASIS_COUNT];
	float m_EdgeDistanceSqr;
	bool m_Valid;
	bool m_Interior;
};

static void RasterizePropLightmapTriangle( const PropLightmapVertex_t (&v)[3], int width, int height,
	CUtlVector<PropLightmapSample_t> &samples )
{
	const Vector2D edge1 = v[1].m_UV - v[0].m_UV;
	const Vector2D edge2 = v[2].m_UV - v[0].m_UV;
	const float determinant = edge1.x * edge2.y - edge1.y * edge2.x;
	if ( fabsf( determinant ) < 1e-8f )
		return;

	const int firstX = (int)clamp( floorf( MIN( v[0].m_UV.x, MIN( v[1].m_UV.x, v[2].m_UV.x ) ) ) - 1.0f, 0.0f, (float)( width - 1 ) );
	const int lastX = (int)clamp( floorf( MAX( v[0].m_UV.x, MAX( v[1].m_UV.x, v[2].m_UV.x ) ) ) + 2.0f, 0.0f, (float)( width - 1 ) );
	const int firstY = (int)clamp( floorf( MIN( v[0].m_UV.y, MIN( v[1].m_UV.y, v[2].m_UV.y ) ) ) - 1.0f, 0.0f, (float)( height - 1 ) );
	const int lastY = (int)clamp( floorf( MAX( v[0].m_UV.y, MAX( v[1].m_UV.y, v[2].m_UV.y ) ) ) + 2.0f, 0.0f, (float)( height - 1 ) );
	const float inverse = 1.0f / determinant;

	for ( int y = firstY; y <= lastY; ++y )
	{
		for ( int x = firstX; x <= lastX; ++x )
		{
			PropLightmapSample_t &sample = samples[y * width + x];
			if ( sample.m_Interior )
				continue;
			const Vector2D point( x + 0.5f, y + 0.5f );
			const Vector2D offset = point - v[0].m_UV;
			const float b = ( offset.x * edge2.y - offset.y * edge2.x ) * inverse;
			const float c = ( edge1.x * offset.y - edge1.y * offset.x ) * inverse;
			const float a = 1.0f - b - c;
			const bool interior = a >= 0.0f && b >= 0.0f && c >= 0.0f;
			float distanceSqr = 0.0f;
			if ( !interior )
			{
				const int opposite = a <= b && a <= c ? 0 : ( b <= c ? 1 : 2 );
				const Vector2D &edgeStart = v[( opposite + 1 ) % 3].m_UV;
				const Vector2D edge = v[( opposite + 2 ) % 3].m_UV - edgeStart;
				const Vector2D fromStart = point - edgeStart;
				const float lengthSqr = edge.LengthSqr();
				const float along = lengthSqr >= 1e-5f ? clamp( fromStart.Dot( edge ) / lengthSqr, 0.0f, 1.0f ) : 0.0f;
				distanceSqr = ( fromStart - edge * along ).LengthSqr();
				if ( sample.m_Valid && distanceSqr >= sample.m_EdgeDistanceSqr )
					continue;
			}

			sample.m_Position = a * v[0].m_Position + b * v[1].m_Position + c * v[2].m_Position;
			for ( int i = 0; i < PROP_LIGHTMAP_BASIS_COUNT; ++i )
				sample.m_Normals[i] = a * v[0].m_Normals[i] + b * v[1].m_Normals[i] + c * v[2].m_Normals[i];
			sample.m_EdgeDistanceSqr = distanceSqr;
			sample.m_Valid = true;
			sample.m_Interior = interior;
		}
	}
}

static bool HasPropLightmapInteriorNeighbor( const CUtlVector<PropLightmapSample_t> &samples, int x, int y, int width, int height )
{
	for ( int row = MAX( 0, y - 1 ); row <= MIN( height - 1, y + 1 ); ++row )
	{
		for ( int column = MAX( 0, x - 1 ); column <= MIN( width - 1, x + 1 ); ++column )
		{
			if ( samples[row * width + column].m_Interior )
				return true;
		}
	}
	return false;
}

static Vector ResolvePropLightmapSamplePosition( const PropLightmapSample_t &sample,
	const CUtlVector<Vector> &interiorPositions )
{
	Vector position = sample.m_Position;
	if ( g_bSkipPropSolidTest || sample.m_Interior || interiorPositions.Count() == 0 || !PositionInSolid( position ) )
		return position;

	int nearest = 0;
	float nearestDistance = position.DistToSqr( interiorPositions[0] );
	for ( int i = 1; i < interiorPositions.Count(); ++i )
	{
		const float distance = position.DistToSqr( interiorPositions[i] );
		if ( distance < nearestDistance )
		{
			nearest = i;
			nearestDistance = distance;
		}
	}

	Vector resolved = interiorPositions[nearest];
	for ( int step = 0; step < 39; ++step )
	{
		Vector midpoint = ( resolved + position ) * 0.5f;
		if ( midpoint == resolved || PositionInSolid( midpoint ) )
			break;
		resolved = midpoint;
	}
	return resolved;
}

static void BakePropLightmapSample( PropLightmapSample_t &sample, int texel, int texelsPerBasis,
	int iThread, int skipProp, int gatherFlags, const CUtlVector<Vector> &interiorPositions,
	CUtlVector<byte> &rgba )
{
	Vector position = ResolvePropLightmapSamplePosition( sample, interiorPositions );
	Vector *normals = sample.m_Normals;
	if ( normals[0].NormalizeInPlace() < 1e-6f )
		return;
	for ( int i = 1; i < PROP_LIGHTMAP_BASIS_COUNT; ++i )
	{
		if ( normals[i].NormalizeInPlace() < 1e-6f )
			normals[i] = normals[0];
	}

	float sunContribution[PROP_LIGHTMAP_BASIS_COUNT] = {};
	Vector colors[PROP_LIGHTMAP_BASIS_COUNT];
	ComputeDirectLightingAtPoint( position, normals, colors, PROP_LIGHTMAP_BASIS_COUNT, iThread, skipProp, gatherFlags, sunContribution );
	if ( numbounce )
	{
		Vector indirect[PROP_LIGHTMAP_BASIS_COUNT];
		for ( int i = 0; i < PROP_LIGHTMAP_BASIS_COUNT; ++i )
			indirect[i].Init();
		ComputeIndirectLightingAtPoint( position, normals, indirect, PROP_LIGHTMAP_BASIS_COUNT, iThread, !g_bFullPropBounce,
			( gatherFlags & GATHERLFLAGS_IGNORE_NORMALS ) != 0 );
		const float visibility = ( gatherFlags & ( GATHERLFLAGS_IGNORE_NORMALS | GATHERLFLAGS_NO_OCCLUSION ) ) ?
			1.0f : ComputeAmbientVisibility( position, normals[0], skipProp );
		for ( int i = 0; i < PROP_LIGHTMAP_BASIS_COUNT; ++i )
			colors[i] += indirect[i] * visibility;
	}
	for ( int i = 0; i < PROP_LIGHTMAP_BASIS_COUNT; ++i )
	{
		ColorRGBExp32 color;
		VectorToColorRGBExp32( colors[i], color );
		byte *pixel = &rgba[( i * texelsPerBasis + texel ) * 4];
		ConvertRGBExp32ToRGBA8888( &color, pixel );
		pixel[3] = (byte)( clamp( sunContribution[i], 0.0f, 1.0f ) * ( 255 / NUM_BUMP_VECTS ) + 0.5f );
	}
}

void CVradStaticPropMgr::ComputePropLightmap( int iThread, int iStaticProp )
{
	CStaticProp &prop = m_StaticProps[iStaticProp];
	if ( !( prop.m_Flags & STATIC_PROP_PUNT_GENERATE_LIGHTMAP ) )
		return;

	StaticPropDict_t &dict = m_StaticPropDict[prop.m_ModelIdx];
	studiohdr_t *pHeader = dict.m_pStudioHdr;
	const OptimizedModel::FileHeader_t *pVtx = (const OptimizedModel::FileHeader_t *)dict.m_VtxBuf.Base();
	if ( !pHeader || !pVtx || !dict.m_VtxBuf.TellPut() || !( pHeader->flags & STUDIOHDR_FLAGS_EXTRA_VERTEX_DATA ) )
	{
		Warning( "WARNING: PUNT prop %d (%s) at %.1f %.1f %.1f cannot bake texels: %s. Check the model or disable GenerateLightmaps.\n",
			iStaticProp, pHeader ? pHeader->pszName() : "missing model", prop.m_Origin.x, prop.m_Origin.y, prop.m_Origin.z,
			!pHeader || !pVtx || !dict.m_VtxBuf.TellPut() ? "missing model geometry" : "no lightmap UVs" );
		return;
	}

	int quality = g_PuntPropLightmapQuality.IsValidIndex( iStaticProp ) ? g_PuntPropLightmapQuality[iStaticProp] : 1;
	quality = MAX( quality, 1 );
	const int gatherFlags = ( prop.m_Flags & STATIC_PROP_IGNORE_NORMALS ? GATHERLFLAGS_IGNORE_NORMALS : 0 ) |
		( prop.m_Flags & STATIC_PROP_NO_PER_VERTEX_LIGHTING ? GATHERLFLAGS_NO_OCCLUSION : 0 );
	const int skipProp = ( g_bDisablePropSelfShadowing || ( prop.m_Flags & STATIC_PROP_NO_SELF_SHADOWING ) ) ? iStaticProp : -1;
	matrix3x4_t transform;
	AngleMatrix( prop.m_Angles, prop.m_Origin, transform );
	CUtlBuffer &output = prop.m_PropLightmap;
	PropLightmapFileHeader_t file = { 0x4d4c504c, 3, 0, 0, pHeader->checksum, { 0, 0, 0 } };
	output.Put( &file, sizeof( file ) );

	for ( int body = 0; body < pHeader->numbodyparts; ++body )
	{
		const mstudiobodyparts_t *pBody = pHeader->pBodypart( body );
		const OptimizedModel::BodyPartHeader_t *pVtxBody = pVtx->pBodyPart( body );
		for ( int model = 0; model < pBody->nummodels; ++model )
		{
			const mstudiomodel_t *pModel = pBody->pModel( model );
			const Vector2D *pUV = (const Vector2D *)pModel->vertexdata.ExtraData( STUDIO_EXTRA_ATTRIBUTE_TEXCOORD1, sizeof( Vector2D ) );
			const OptimizedModel::ModelLODHeader_t *pLOD = pVtxBody->pModel( model )->pLOD( 0 );
			for ( int mesh = 0; mesh < pModel->nummeshes; ++mesh )
			{
				const mstudiomesh_t *pMesh = pModel->pMesh( mesh );
				const mstudio_meshvertexdata_t &vertexData = pMesh->vertexdata;
				const int baseWidth = pMesh->unused[0];
				const int baseHeight = pMesh->unused[1];
				if ( !pUV || baseWidth < 1 || baseHeight < 1 )
				{
					Warning( "Skipping prop lightmap for %s at %.1f %.1f %.1f: missing mesh lightmap UVs or dimensions\n",
						pHeader->pszName(), prop.m_Origin.x, prop.m_Origin.y, prop.m_Origin.z );
					output.Clear();
					return;
				}

				const bool baseSize = baseWidth / quality == 0 || baseHeight / quality == 0;
				const int width = baseSize ? baseWidth : baseWidth / quality;
				const int height = baseSize ? baseHeight : baseHeight / quality;
				const int bytesPerTexel = 4 * PROP_LIGHTMAP_BASIS_COUNT;
				if ( width > INT_MAX / bytesPerTexel / height ||
					width * height * bytesPerTexel > INT_MAX - output.TellPut() - (int)sizeof( PropLightmapMeshHeader_t ) )
					Error( "Prop lightmap for %s is too large\n", pHeader->pszName() );

				const int nTexels = width * height;
				if ( nTexels > INT_MAX / (int)sizeof( PropLightmapSample_t ) )
					Error( "Prop lightmap samples for %s are too large\n", pHeader->pszName() );
				CUtlVector<PropLightmapSample_t> samples;
				CUtlVector<byte> rgba;
				samples.SetCount( nTexels );
				for ( int i = 0; i < nTexels; ++i )
				{
					samples[i].m_Valid = false;
					samples[i].m_Interior = false;
				}
				rgba.SetCount( nTexels * bytesPerTexel );
				memset( rgba.Base(), 0, rgba.Count() );

				const OptimizedModel::MeshHeader_t *pVtxMesh = pLOD->pMesh( mesh );
				for ( int group = 0; group < pVtxMesh->numStripGroups; ++group )
				{
					const OptimizedModel::StripGroupHeader_t *pGroup = pVtxMesh->pStripGroup( group );
					for ( int strip = 0; strip < pGroup->numStrips; ++strip )
					{
						const OptimizedModel::StripHeader_t *pStrip = pGroup->pStrip( strip );
						if ( !( pStrip->flags & OptimizedModel::STRIP_IS_TRILIST ) )
							continue;
						for ( int i = 0; i + 2 < pStrip->numIndices; i += 3 )
						{
							PropLightmapVertex_t v[3];
							for ( int k = 0; k < 3; ++k )
							{
								const int index = *pGroup->pIndex( pStrip->indexOffset + i + k );
								const int iVertex = pGroup->pVertex( index )->origMeshVertID;
								v[k].m_UV = pUV[vertexData.GetGlobalVertexIndex( iVertex )];
								v[k].m_UV.x *= width;
								v[k].m_UV.y *= height;
								VectorTransform( *vertexData.Position( iVertex ), transform, v[k].m_Position );
								Vector *pNormals = v[k].m_Normals;
								VectorRotate( *vertexData.Normal( iVertex ), transform, pNormals[0] );
								pNormals[0].NormalizeInPlace();
								for ( int basis = 1; basis < PROP_LIGHTMAP_BASIS_COUNT; ++basis )
									pNormals[basis] = pNormals[0];
								if ( vertexData.HasTangentData() )
								{
									Vector tangent;
									VectorRotate( vertexData.TangentS( iVertex )->AsVector3D(), transform, tangent );
									Vector bitangent = CrossProduct( tangent, pNormals[0] );
									if ( bitangent.NormalizeInPlace() >= 1e-6f )
									{
										tangent = CrossProduct( pNormals[0], bitangent );
										GetBumpNormals( bitangent, tangent, pNormals[0], pNormals[0], &pNormals[1] );
									}
								}
							}
							if ( v[0].m_UV.IsValid() && v[1].m_UV.IsValid() && v[2].m_UV.IsValid() )
								RasterizePropLightmapTriangle( v, width, height, samples );
						}
					}
				}

				CUtlVector<Vector> interiorPositions;
				for ( int texel = 0; texel < nTexels; ++texel )
				{
					if ( samples[texel].m_Interior )
						interiorPositions.AddToTail( samples[texel].m_Position );
				}
				for ( int y = 0; y < height; ++y )
				{
					for ( int x = 0; x < width; ++x )
					{
						const int texel = y * width + x;
						PropLightmapSample_t &sample = samples[texel];
						if ( sample.m_Valid && ( sample.m_Interior || HasPropLightmapInteriorNeighbor( samples, x, y, width, height ) ) )
							BakePropLightmapSample( sample, texel, nTexels, iThread, skipProp, gatherFlags, interiorPositions, rgba );
					}
				}
				const PropLightmapMeshHeader_t info = { 0x4853454d, 0, rgba.Count(), width, height * PROP_LIGHTMAP_BASIS_COUNT, { 0, 0, 0 } };
				output.Put( &info, sizeof( info ) );
				output.Put( rgba.Base(), rgba.Count() );
				++file.m_MeshCount;
			}
		}
	}

	if ( !file.m_MeshCount )
	{
		output.Clear();
		return;
	}
	const int end = output.TellPut();
	output.SeekPut( CUtlBuffer::SEEK_HEAD, 0 );
	output.Put( &file, sizeof( file ) );
	output.SeekPut( CUtlBuffer::SEEK_HEAD, end );
}

void CVradStaticPropMgr::ThreadComputePropLightmaps( int iThread, void *pUserData )
{
	int iProp;
	while ( ( iProp = GetThreadWork() ) != -1 )
		g_StaticPropMgr.ComputePropLightmap( iThread, iProp );
}

void CVradStaticPropMgr::SerializePropLightmaps()
{
	IZip *pPak = GetPakFile();
	FOR_EACH_VEC( m_StaticProps, i )
	{
		char filename[64];
		V_snprintf( filename, sizeof( filename ), "texelslighting_%d.plm", i );
		CUtlBuffer &data = m_StaticProps[i].m_PropLightmap;
		if ( data.TellPut() )
		{
			AddBufferToPak( pPak, filename, data.Base(), data.TellPut(), false );
			if ( g_bDumpPropLightmaps ) DumpPuntPropData( filename, data.Base(), data.TellPut() );
		}
	}
}

//-----------------------------------------------------------------------------
// Write the lighitng to bsp pak lump
//-----------------------------------------------------------------------------
bool CVradStaticPropMgr::SerializeLighting()
{
	char		filename[MAX_PATH];
	CUtlBuffer	utlBuf;
	const bool bStoreSun = BSPVersionIsPunt( g_BSPWriteVersion );
	bool bWroteLighting = false;
	const int count = m_StaticProps.Count();
	int size;
	for (int i = 0; i < count; ++i)
	{

		if (g_bHDR)
		{
			sprintf( filename, "sp_hdr_%d.vhv", i );
		}
		else
		{
			sprintf( filename, "sp_%d.vhv", i );
		}

		int totalVertexes = 0;
		for ( int j=0; j<m_StaticProps[i].m_MeshData.Count(); j++ )
		{
			totalVertexes += m_StaticProps[i].m_MeshData[j].m_numVerts;
		}

		if ( bStoreSun && !totalVertexes )
			continue;
		const int numLightingComponents = GetStaticPropLightingStreams();

		// allocate a buffer with enough padding for alignment
		size = sizeof( HardwareVerts::FileHeader_t ) + 
				m_StaticProps[i].m_MeshData.Count()*sizeof(HardwareVerts::MeshHeader_t) +
				totalVertexes*4*numLightingComponents + 2*512;
		utlBuf.EnsureCapacity( size );
		Q_memset( utlBuf.Base(), 0, size );

		HardwareVerts::FileHeader_t *pVhvHdr = (HardwareVerts::FileHeader_t *)utlBuf.Base();

		// align to start of vertex data
		const size_t headerBytes = sizeof( HardwareVerts::FileHeader_t ) + m_StaticProps[i].m_MeshData.Count() * sizeof( HardwareVerts::MeshHeader_t );
		unsigned char *pVertexData = (unsigned char*)pVhvHdr + ALIGN_TO_POW2( headerBytes, 512 );

		// construct header
		pVhvHdr->m_nVersion     = VHV_VERSION;
		pVhvHdr->m_nChecksum    = m_StaticPropDict[m_StaticProps[i].m_ModelIdx].m_pStudioHdr->checksum;
		pVhvHdr->m_nVertexFlags = ( numLightingComponents > 1 ) ? VERTEX_NORMAL : VERTEX_COLOR;
		pVhvHdr->m_nVertexSize  = 4 * numLightingComponents;
		pVhvHdr->m_nVertexes    = totalVertexes;
		pVhvHdr->m_nMeshes      = m_StaticProps[i].m_MeshData.Count();

		for (int n=0; n<pVhvHdr->m_nMeshes; n++)
		{
			// construct mesh dictionary
			HardwareVerts::MeshHeader_t *pMesh = pVhvHdr->pMesh( n );
			pMesh->m_nLod      = m_StaticProps[i].m_MeshData[n].m_nLod;
			pMesh->m_nVertexes = m_StaticProps[i].m_MeshData[n].m_numVerts;
			pMesh->m_nOffset   = (unsigned int)( pVertexData - (unsigned char*)pVhvHdr ); 

			// construct vertexes
			for (int k=0; k<m_StaticProps[i].m_MeshData[n].m_VertColorData.Count(); k++)
			{
				Vector &vector = m_StaticProps[i].m_MeshData[n].m_VertColorData[k];

				ColorRGBExp32 rgbColor;
				VectorToColorRGBExp32( vector, rgbColor );
				unsigned char dstColor[4];
				ConvertRGBExp32ToRGBA8888( &rgbColor, dstColor );

				// b,g,r,a order
				pVertexData[0] = dstColor[2];
				pVertexData[1] = dstColor[1];
				pVertexData[2] = dstColor[0];
				pVertexData[3] = bStoreSun ? m_StaticProps[i].m_MeshData[n].m_VertexSun[k] : dstColor[3];
				pVertexData += 4;
			}
		}

		// align to end of file
		const size_t bytes = pVertexData - (unsigned char*)pVhvHdr;
		const int alignedBytes = (int)ALIGN_TO_POW2( bytes, 512 );
		AddBufferToPak( GetPakFile(), filename, pVhvHdr, alignedBytes, false );
		if ( g_bDumpBumpStaticProps ) DumpPuntPropData( filename, pVhvHdr, alignedBytes );
		bWroteLighting = true;
	}
	return bWroteLighting;
}

#if defined(MPI)
void CVradStaticPropMgr::VMPI_ProcessStaticProp_Static( int iThread, uint64 iStaticProp, MessageBuffer *pBuf )
{
	g_StaticPropMgr.VMPI_ProcessStaticProp( iThread, iStaticProp, pBuf );
}

void CVradStaticPropMgr::VMPI_ReceiveStaticPropResults_Static( uint64 iStaticProp, MessageBuffer *pBuf, int iWorker )
{
	g_StaticPropMgr.VMPI_ReceiveStaticPropResults( iStaticProp, pBuf, iWorker );
}
	
//-----------------------------------------------------------------------------
// Called on workers to do the computation for a static prop and send
// it to the master.
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::VMPI_ProcessStaticProp( int iThread, int iStaticProp, MessageBuffer *pBuf )
{
	// Compute the lighting.
	CComputeStaticPropLightingResults results;
	ComputeLighting( m_StaticProps[iStaticProp], iThread, iStaticProp, &results );

	VMPI_SetCurrentStage( "EncodeLightingResults" );
	
	// Encode the results.
	int nLists = results.m_ColorVertsArrays.Count();
	pBuf->write( &nLists, sizeof( nLists ) );
	
	for ( int i=0; i < nLists; i++ )
	{
		CUtlVector<colorVertex_t> &curList = *results.m_ColorVertsArrays[i];
		int count = curList.Count();
		pBuf->write( &count, sizeof( count ) );
		pBuf->write( curList.Base(), curList.Count() * sizeof( colorVertex_t ) );
	}
}

//-----------------------------------------------------------------------------
// Called on the master when a worker finishes processing a static prop.
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::VMPI_ReceiveStaticPropResults( int iStaticProp, MessageBuffer *pBuf, int iWorker )
{
	// Read in the results.
	CComputeStaticPropLightingResults results;
	
	int nLists;
	pBuf->read( &nLists, sizeof( nLists ) );
	
	for ( int i=0; i < nLists; i++ )
	{
		CUtlVector<colorVertex_t> *pList = new CUtlVector<colorVertex_t>;
		results.m_ColorVertsArrays.AddToTail( pList );
		
		int count;
		pBuf->read( &count, sizeof( count ) );
		pList->SetSize( count );
		pBuf->read( pList->Base(), count * sizeof( colorVertex_t ) );
	}
	
	// Apply the results.
	ApplyLightingToStaticProp( m_StaticProps[iStaticProp], &results );
}
#endif

void CVradStaticPropMgr::ComputeLightingForProp( int iThread, int iStaticProp )
{
	// Compute the lighting.
	CComputeStaticPropLightingResults results;
	ComputeLighting( m_StaticProps[iStaticProp], iThread, iStaticProp, &results );
	ApplyLightingToStaticProp( m_StaticProps[iStaticProp], &results );
}

void CVradStaticPropMgr::ThreadComputeStaticPropLighting( int iThread, void *pUserData )
{
	while (1)
	{
		int j = GetThreadWork ();
		if (j == -1)
			break;
		CComputeStaticPropLightingResults results;
		g_StaticPropMgr.ComputeLightingForProp( iThread, j );
	}
}

static const int kPuntVhvFormat = LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_3 | LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_3_NO_SUN;
static const int kPuntVhvBanks = LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_HDR | LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_NONHDR;

static void ClearPuntVhvBank( IZip *pPak, int nBank )
{
	const bool bCompatibleLayout = ( g_LevelFlags & kPuntVhvFormat ) == kPuntVhvFormat;
	const int nBanksToClear = bCompatibleLayout ? nBank : kPuntVhvBanks;
	CUtlVector<CUtlString> names;
	char filename[MAX_PATH];
	int index = -1;
	int size = 0;
	while ( ( index = GetNextFilename( pPak, index, filename, sizeof( filename ), size ) ) >= 0 )
	{
		const bool bHdr = !V_strnicmp( filename, "sp_hdr_", 7 );
		const int nFileBank = bHdr ? LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_HDR : LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_NONHDR;
		if ( !( nFileBank & nBanksToClear ) || ( !bHdr && V_strnicmp( filename, "sp_", 3 ) ) )
			continue;
		const char *digits = filename + ( bHdr ? 7 : 3 );
		const size_t count = strspn( digits, "0123456789" );
		if ( count && !V_stricmp( digits + count, ".vhv" ) )
			names.AddToTail( CUtlString( filename ) );
	}
	FOR_EACH_VEC( names, i )
		RemoveFileFromPak( pPak, names[i].String() );

	g_LevelFlags &= ~nBanksToClear;
	if ( !( g_LevelFlags & kPuntVhvBanks ) )
		g_LevelFlags &= ~kPuntVhvFormat;
}

//-----------------------------------------------------------------------------
// Computes lighting for the static props.
// Must be after all other surface lighting has been computed for the indirect sampling.
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::ComputeLighting( int iThread )
{
	const bool bPunt = BSPVersionIsPunt( g_BSPWriteVersion );
	const int nBank = g_bHDR ? LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_HDR : LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_NONHDR;
	if ( bPunt )
	{
		RemovePropLightmapsFromPak( GetPakFile() );
		ClearPuntVhvBank( GetPakFile(), nBank );
	}

	// illuminate them all
	int count = m_StaticProps.Count();
	if ( !count )
	{
		// nothing to do
		return;
	}

	const double start = Plat_FloatTime();
	StartPacifier( "Computing static prop lighting : " );

	// ensure any traces against us are ignored because we have no inherit lighting contribution
	m_bIgnoreStaticPropTrace = true;

#if defined(MPI)
	if ( g_bUseMPI )
	{
		// Distribute the work among the workers.
		VMPI_SetCurrentStage( "CVradStaticPropMgr::ComputeLighting" );
		
		DistributeWork( 
			count, 
			&CVradStaticPropMgr::VMPI_ProcessStaticProp_Static, 
			&CVradStaticPropMgr::VMPI_ReceiveStaticPropResults_Static );
	}
	else
#endif
	{
		RunThreadsOn(count, true, ThreadComputeStaticPropLighting);
	}

	if ( bPunt && !g_bSkipPropLightmaps )
	{
		RunThreadsOn( count, true, ThreadComputePropLightmaps );
		SerializePropLightmaps();
	}

	// restore default
	m_bIgnoreStaticPropTrace = false;

	// save data to bsp
	if ( SerializeLighting() && bPunt )
		g_LevelFlags |= kPuntVhvFormat | nBank;

	EndPacifier( true );
	if ( bPunt )
	{
		int requested = 0, baked = 0;
		FOR_EACH_VEC( m_StaticProps, i )
		{
			if ( m_StaticProps[i].m_Flags & STATIC_PROP_PUNT_GENERATE_LIGHTMAP )
				++requested;
			if ( m_StaticProps[i].m_PropLightmap.TellPut() )
				++baked;
		}
		Msg( "PUNT: %d static props, %d/%d requested prop lightmaps baked in %.2f seconds.\n",
			count, baked, requested, Plat_FloatTime() - start );
	}
}

//-----------------------------------------------------------------------------
// Adds all static prop polys to the ray trace store.
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::AddPolysForRayTrace( void )
{
	int count = m_StaticProps.Count();
	if ( !count )
	{
		// nothing to do
		return;
	}

	// Triangle coverage of 1 (full coverage)
	Vector fullCoverage;
	fullCoverage.x = 1.0f;

	for ( int nProp = 0; nProp < count; ++nProp )
	{
		CStaticProp &prop = m_StaticProps[nProp];
		StaticPropDict_t &dict = m_StaticPropDict[prop.m_ModelIdx];

		if ( prop.m_Flags & STATIC_PROP_NO_SHADOW )
			continue;

		// If not using static prop polys, use AABB
		if ( !g_bStaticPropPolys )
		{
			if ( dict.m_pModel )
			{
				VMatrix xform;
				xform.SetupMatrixOrgAngles ( prop.m_Origin, prop.m_Angles );
				ICollisionQuery *queryModel = s_pPhysCollision->CreateQueryModel( dict.m_pModel );
				for ( int nConvex = 0; nConvex < queryModel->ConvexCount(); ++nConvex )
				{
					for ( int nTri = 0; nTri < queryModel->TriangleCount( nConvex ); ++nTri )
					{
						Vector verts[3];
						queryModel->GetTriangleVerts( nConvex, nTri, verts );
						for ( int nVert = 0; nVert < 3; ++nVert )
							verts[nVert] = xform.VMul4x3(verts[nVert]);
						g_RtEnv.AddTriangle ( TRACE_ID_STATICPROP | nProp, verts[0], verts[1], verts[2], fullCoverage );
					}
				}
				s_pPhysCollision->DestroyQueryModel( queryModel );
			}
			else
			{
				VectorAdd ( dict.m_Mins, prop.m_Origin, prop.m_mins );
				VectorAdd ( dict.m_Maxs, prop.m_Origin, prop.m_maxs );
				g_RtEnv.AddAxisAlignedRectangularSolid ( TRACE_ID_STATICPROP | nProp, prop.m_mins, prop.m_maxs, fullCoverage );
			}
			
			continue;
		}

		studiohdr_t	*pStudioHdr = dict.m_pStudioHdr;
		OptimizedModel::FileHeader_t *pVtxHdr = (OptimizedModel::FileHeader_t *)dict.m_VtxBuf.Base();
		if ( !pStudioHdr || !pVtxHdr )
		{
			// must have model and its verts for decoding triangles
			// must have model and its verts for decoding triangles
			printf( "Can't get studio header (%p) and vertex data (%p) for %s\n", pStudioHdr, pVtxHdr,
					pStudioHdr ? pStudioHdr->name : "***unknown***" );
			continue;
		}
		// only init the triangle table the first time
		bool bInitTriangles = dict.m_triangleMaterialIndex.Count() ? false : true;
		int triangleIndex = 0;
		// transform position into world coordinate system
		matrix3x4_t	matrix;
		AngleMatrix( prop.m_Angles, prop.m_Origin, matrix );

		// meshes are deeply hierarchial, divided between three stores, follow the white rabbit
		// body parts -> models -> lod meshes -> strip groups -> strips
		// the vertices and indices are pooled, the trick is knowing the offset to determine your indexed base 
		for ( int bodyID = 0; bodyID < pStudioHdr->numbodyparts; ++bodyID )
		{
			OptimizedModel::BodyPartHeader_t* pVtxBodyPart = pVtxHdr->pBodyPart( bodyID );
			mstudiobodyparts_t *pBodyPart = pStudioHdr->pBodypart( bodyID );

			for ( int modelID = 0; modelID < pBodyPart->nummodels; ++modelID )
			{
				OptimizedModel::ModelHeader_t* pVtxModel = pVtxBodyPart->pModel( modelID );
				mstudiomodel_t *pStudioModel = pBodyPart->pModel( modelID );

				// assuming lod 0, could iterate if required
				int nLod = 0;
				OptimizedModel::ModelLODHeader_t *pVtxLOD = pVtxModel->pLOD( nLod );

				for ( int nMesh = 0; nMesh < pStudioModel->nummeshes; ++nMesh )
				{
					// check if this mesh's material is in the no shadow material name list
					mstudiomesh_t* pMesh = pStudioModel->pMesh( nMesh );
					mstudiotexture_t *pTxtr=pStudioHdr->pTexture(pMesh->material);
					//printf("mat idx=%d mat name=%s\n",pMesh->material,pTxtr->pszName());
					bool bSkipThisMesh = false;
					for(int check=0; check<g_NonShadowCastingMaterialStrings.Count(); check++)
					{
						if ( Q_stristr( pTxtr->pszName(),
										g_NonShadowCastingMaterialStrings[check] ) )
						{
							//printf("skip mat name=%s\n",pTxtr->pszName());
							bSkipThisMesh = true;
							break;
						}
					}
					if ( bSkipThisMesh)
						continue;

					int shadowTextureIndex = -1;
					if ( dict.m_textureShadowIndex.Count() )
					{
						shadowTextureIndex = dict.m_textureShadowIndex[pMesh->material];
					}


					OptimizedModel::MeshHeader_t* pVtxMesh = pVtxLOD->pMesh( nMesh );
					const mstudio_meshvertexdata_t *vertData = pMesh->GetVertexData( (void *)pStudioHdr );
					Assert( vertData ); // This can only return NULL on X360 for now

					for ( int nGroup = 0; nGroup < pVtxMesh->numStripGroups; ++nGroup )
					{
						OptimizedModel::StripGroupHeader_t* pStripGroup = pVtxMesh->pStripGroup( nGroup );

						int nStrip;
						for ( nStrip = 0; nStrip < pStripGroup->numStrips; nStrip++ )
						{
							OptimizedModel::StripHeader_t *pStrip = pStripGroup->pStrip( nStrip );

							for ( int i = 0; i < pStrip->numIndices; i += 3 )
							{
								int idx = pStrip->indexOffset + i;

								unsigned short i1 = *pStripGroup->pIndex( idx );
								unsigned short i2 = *pStripGroup->pIndex( idx + 1 );
								unsigned short i3 = *pStripGroup->pIndex( idx + 2 );

								int vertex1 = pStripGroup->pVertex( i1 )->origMeshVertID;
								int vertex2 = pStripGroup->pVertex( i2 )->origMeshVertID;
								int vertex3 = pStripGroup->pVertex( i3 )->origMeshVertID;

								// transform position into world coordinate system
								matrix3x4_t	matrix;
								AngleMatrix( prop.m_Angles, prop.m_Origin, matrix );
								Vector position1;
								Vector position2;
								Vector position3;
								VectorTransform( *vertData->Position( vertex1 ), matrix, position1 );
								VectorTransform( *vertData->Position( vertex2 ), matrix, position2 );
								VectorTransform( *vertData->Position( vertex3 ), matrix, position3 );
								unsigned short flags = 0;
								int materialIndex = -1;
								Vector color = vec3_origin;
								if ( shadowTextureIndex >= 0 )
								{
									if ( bInitTriangles )
									{
										// add texture space and texture index to material database
										// now
										float coverage = g_ShadowTextureList.ComputeCoverageForTriangle(shadowTextureIndex, *vertData->Texcoord(vertex1), *vertData->Texcoord(vertex2), *vertData->Texcoord(vertex3) );
										if ( coverage < 1.0f )
										{
											materialIndex = g_ShadowTextureList.AddMaterialEntry( shadowTextureIndex, *vertData->Texcoord(vertex1), *vertData->Texcoord(vertex2), *vertData->Texcoord(vertex3) );
											color.x = coverage;
										}
										else
										{
											materialIndex = -1;
										}
										dict.m_triangleMaterialIndex.AddToTail(materialIndex);
									}
									else
									{
										materialIndex = dict.m_triangleMaterialIndex[triangleIndex];
										triangleIndex++;
									}
									if ( materialIndex >= 0 )
									{
										flags = FCACHETRI_TRANSPARENT;
									}
								}
// 		printf( "\ngl 3\n" );
// 		printf( "gl %6.3f %6.3f %6.3f 1 0 0\n", XYZ(position1));
// 		printf( "gl %6.3f %6.3f %6.3f 0 1 0\n", XYZ(position2));
// 		printf( "gl %6.3f %6.3f %6.3f 0 0 1\n", XYZ(position3));
								g_RtEnv.AddTriangle( TRACE_ID_STATICPROP | nProp,
													 position1, position2, position3,
													 color, flags, materialIndex);
							}
						}
					}
				}
			}
		}
	}
}

struct tl_tri_t
{
	Vector	p0;
	Vector	p1;
	Vector	p2;
	Vector	n0;
	Vector	n1;
	Vector	n2;

	bool operator == (const tl_tri_t &t) const 
	{ 
		return ( p0 == t.p0 && 
				p1 == t.p1 && 
				p2 == t.p2 &&
				n0 == t.n0 &&
				n1 == t.n1 &&
				n2 == t.n2 );
	}
};

struct tl_vert_t
{
	Vector m_position;
	CUtlLinkedList< tl_tri_t, int > m_triList;
};

void AddTriVertsToList( CUtlVector< tl_vert_t > &triListVerts, int vertIndex, Vector vertPosition, Vector p0, Vector p1, Vector p2, Vector n0, Vector n1, Vector n2 )
{
	tl_tri_t tlTri;

	tlTri.p0 = p0;
	tlTri.p1 = p1;
	tlTri.p2 = p2;
	tlTri.n0 = n0;
	tlTri.n1 = n1;
	tlTri.n2 = n2;

	triListVerts.EnsureCapacity( vertIndex+1 );

	triListVerts[vertIndex].m_position = vertPosition;

	int index = triListVerts[vertIndex].m_triList.Find( tlTri );
	if ( !triListVerts[vertIndex].m_triList.IsValidIndex( index ) )
	{
		// not in list, add to list of triangles
		triListVerts[vertIndex].m_triList.AddToTail( tlTri );
	}
}

//-----------------------------------------------------------------------------
// Builds a list of tris for every vertex
//-----------------------------------------------------------------------------
void CVradStaticPropMgr::BuildTriList( CStaticProp &prop )
{
	// the generated list will consist of a list of verts
	// each vert will have a linked list of triangles that it belongs to
	CUtlVector< tl_vert_t >	triListVerts;

	StaticPropDict_t &dict = m_StaticPropDict[prop.m_ModelIdx];
	studiohdr_t	*pStudioHdr = dict.m_pStudioHdr;
	OptimizedModel::FileHeader_t *pVtxHdr = (OptimizedModel::FileHeader_t *)dict.m_VtxBuf.Base();
	if ( !pStudioHdr || !pVtxHdr )
	{
		// must have model and its verts for decoding triangles
		return;
	}

	// meshes are deeply hierarchial, divided between three stores, follow the white rabbit
	// body parts -> models -> lod meshes -> strip groups -> strips
	// the vertices and indices are pooled, the trick is knowing the offset to determine your indexed base 
	for ( int bodyID = 0; bodyID < pStudioHdr->numbodyparts; ++bodyID )
	{
		OptimizedModel::BodyPartHeader_t* pVtxBodyPart = pVtxHdr->pBodyPart( bodyID );
		mstudiobodyparts_t *pBodyPart = pStudioHdr->pBodypart( bodyID );

		for ( int modelID = 0; modelID < pBodyPart->nummodels; ++modelID )
		{
			OptimizedModel::ModelHeader_t* pVtxModel = pVtxBodyPart->pModel( modelID );
			mstudiomodel_t *pStudioModel = pBodyPart->pModel( modelID );

			// get the specified lod, assuming lod 0
			int nLod = 0;
			OptimizedModel::ModelLODHeader_t *pVtxLOD = pVtxModel->pLOD( nLod );

			// must reset because each model has their own vertexes [0..n]
			// in order for this to be monolithic for the entire prop the list must be segmented
			triListVerts.Purge();

			for ( int nMesh = 0; nMesh < pStudioModel->nummeshes; ++nMesh )
			{
				mstudiomesh_t* pMesh = pStudioModel->pMesh( nMesh );
				OptimizedModel::MeshHeader_t* pVtxMesh = pVtxLOD->pMesh( nMesh );
				const mstudio_meshvertexdata_t *vertData = pMesh->GetVertexData( (void *)pStudioHdr );
				Assert( vertData ); // This can only return NULL on X360 for now

				for ( int nGroup = 0; nGroup < pVtxMesh->numStripGroups; ++nGroup )
				{
					OptimizedModel::StripGroupHeader_t* pStripGroup = pVtxMesh->pStripGroup( nGroup );

					int nStrip;
					for ( nStrip = 0; nStrip < pStripGroup->numStrips; nStrip++ )
					{
						OptimizedModel::StripHeader_t *pStrip = pStripGroup->pStrip( nStrip );

						for ( int i = 0; i < pStrip->numIndices; i += 3 )
						{
							int idx = pStrip->indexOffset + i;

							unsigned short i1 = *pStripGroup->pIndex( idx );
							unsigned short i2 = *pStripGroup->pIndex( idx + 1 );
							unsigned short i3 = *pStripGroup->pIndex( idx + 2 );

							int vertex1 = pStripGroup->pVertex( i1 )->origMeshVertID;
							int vertex2 = pStripGroup->pVertex( i2 )->origMeshVertID;
							int vertex3 = pStripGroup->pVertex( i3 )->origMeshVertID;

							// transform position into world coordinate system
							matrix3x4_t	matrix;
							AngleMatrix( prop.m_Angles, prop.m_Origin, matrix );

							Vector position1;
							Vector position2;
							Vector position3;
							VectorTransform( *vertData->Position( vertex1 ), matrix, position1 );
							VectorTransform( *vertData->Position( vertex2 ), matrix, position2 );
							VectorTransform( *vertData->Position( vertex3 ), matrix, position3 );

							Vector normal1;
							Vector normal2;
							Vector normal3;
							VectorTransform( *vertData->Normal( vertex1 ), matrix, normal1 );
							VectorTransform( *vertData->Normal( vertex2 ), matrix, normal2 );
							VectorTransform( *vertData->Normal( vertex3 ), matrix, normal3 );

							AddTriVertsToList( triListVerts, pMesh->vertexoffset + vertex1, position1, position1, position2, position3, normal1, normal2, normal3 );
							AddTriVertsToList( triListVerts, pMesh->vertexoffset + vertex2, position2, position1, position2, position3, normal1, normal2, normal3 );
							AddTriVertsToList( triListVerts, pMesh->vertexoffset + vertex3, position3, position1, position2, position3, normal1, normal2, normal3 );
						}
					}
				}
			}
		}
	}
}

const vertexFileHeader_t * mstudiomodel_t::CacheVertexData( void *pModelData )
{
	studiohdr_t *pActiveStudioHdr = static_cast<studiohdr_t *>(pModelData);
	Assert( pActiveStudioHdr );

	if ( pActiveStudioHdr->GetToolVertexBase() )
	{
		return (vertexFileHeader_t *)pActiveStudioHdr->GetToolVertexBase();
	}

	// mandatory callback to make requested data resident
	// load and persist the vertex file
	char fileName[MAX_PATH];
	strcpy( fileName, "models/" );	
	strcat( fileName, pActiveStudioHdr->pszName() );
	Q_StripExtension( fileName, fileName, sizeof( fileName ) );
	strcat( fileName, ".vvd" );

	// load the model
	CUtlBuffer bufData;
	if ( !LoadFile( fileName, bufData ) )
	{
		Error( "Unable to load vertex data \"%s\"\n", fileName );
	}

	// Get the file size
	int vvdSize = bufData.TellPut();
	if ( vvdSize < (int)sizeof( vertexFileHeader_t ) )
	{
		Error( "Bad size for vertex data \"%s\"\n", fileName );
	}

	vertexFileHeader_t *pVvdHdr = (vertexFileHeader_t *) bufData.Base();

	// check header
	if ( pVvdHdr->id != MODEL_VERTEX_FILE_ID )
	{
		Error("Error Vertex File %s id %d should be %d\n", fileName, pVvdHdr->id, MODEL_VERTEX_FILE_ID);
	}
	if ( pVvdHdr->version != MODEL_VERTEX_FILE_VERSION )
	{
		Error("Error Vertex File %s version %d should be %d\n", fileName, pVvdHdr->version, MODEL_VERTEX_FILE_VERSION);
	}
	if ( pVvdHdr->checksum != pActiveStudioHdr->checksum )
	{
		Error("Error Vertex File %s checksum %d should be %d\n", fileName, pVvdHdr->checksum, pActiveStudioHdr->checksum);
	}

	const bool bHasExtraData = ( pActiveStudioHdr->flags & STUDIOHDR_FLAGS_EXTRA_VERTEX_DATA ) != 0;
	if ( bHasExtraData && !Studio_ValidateVertexExtraData( pVvdHdr, vvdSize, 0 ) )
	{
		Error( "Invalid extra vertex data for \"%s\"\n", fileName );
	}
	const int nCacheSize = bHasExtraData ? Studio_VertexDataSize( pVvdHdr, 0, true, true ) : vvdSize;
	vertexFileHeader_t *pNewVvdHdr = (vertexFileHeader_t *)malloc( nCacheSize );
	if ( !pNewVvdHdr )
	{
		Error( "Error allocating %d bytes for Vertex File '%s'\n", nCacheSize, fileName );
	}

	Studio_LoadVertexes( pVvdHdr, pNewVvdHdr, 0, true, bHasExtraData );

	// discard original
	pVvdHdr = pNewVvdHdr;

	pActiveStudioHdr->SetToolVertexBase( pVvdHdr );
	return pVvdHdr;
}
