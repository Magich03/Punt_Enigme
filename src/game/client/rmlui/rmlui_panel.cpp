#include <RmlUi/Core.h>

#include "cbase.h"
#include "rmlui_panel.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "pixelwriter.h"
#include "bitmap/tgaloader.h"
#include "vtf/vtf.h"
#include "vgui/IInput.h"
#include "vgui/IPanel.h"
#include "vgui/ISurface.h"
#include "KeyValues.h"
#include "tier1/convar.h"

#include "tier0/memdbgon.h"

static ConVar rmlui_debug( "rmlui_debug", "0", 0, "1 prints RmlUi info messages, 2 also prints each panel layout when it is first drawn." );

static CUtlString g_RmlRoot;
static bool g_bRmlInitialized = false;
static int g_nRmlContextSerial = 0;
static int g_nRmlOffsetX = 0;
static int g_nRmlOffsetY = 0;
static int g_nRmlClip[4] = { 0, 0, 0, 0 };
static int g_nRmlLiveTextures = 0;
static int g_nRmlLiveGeometry = 0;
static int g_nRmlDrawnGeometry = 0;
static int g_nRmlFonts = 0;
static Rml::SharedPtr< Rml::StyleSheetContainer > g_pRmlDefaultStyle;
static CUtlString g_RmlExtraDefaultStyle;
class CRmlUiPanel;
static CUtlVector< CRmlUiPanel * > g_RmlPanels;

static ConVar rmlui_autoreload( "rmlui_autoreload", "1", FCVAR_ARCHIVE, "1 reloads the RmlUi documents of open panels as soon as a loaded .rml or .rcss file is saved." );

struct RmlWatchedFile_t
{
	CUtlString m_Path;
	long m_nTime;
};
static CUtlVector< RmlWatchedFile_t > g_RmlWatchedFiles;
static double g_flRmlNextWatchCheck = 0.0;

static void RmlUi_WatchFile( const char *pszPath )
{
	const char *pszExt = V_GetFileExtension( pszPath );
	if ( !pszExt || ( V_stricmp( pszExt, "rml" ) && V_stricmp( pszExt, "rcss" ) ) )
		return;
	long nTime = g_pFullFileSystem->GetFileTime( pszPath, "GAME" );
	FOR_EACH_VEC( g_RmlWatchedFiles, i )
	{
		if ( !V_stricmp( g_RmlWatchedFiles[i].m_Path.Get(), pszPath ) )
		{
			g_RmlWatchedFiles[i].m_nTime = nTime;
			return;
		}
	}
	RmlWatchedFile_t &file = g_RmlWatchedFiles[ g_RmlWatchedFiles.AddToTail() ];
	file.m_Path = pszPath;
	file.m_nTime = nTime;
}

static void RmlUi_ResolvePath( const Rml::String &path, char *pszOut, int nOutLen )
{
	const char *p = path.c_str();
	while ( *p == '/' || *p == '\\' )
		++p;
	if ( g_RmlRoot.IsEmpty() || !V_strnicmp( p, g_RmlRoot.Get(), g_RmlRoot.Length() ) )
		V_strncpy( pszOut, p, nOutLen );
	else
		V_snprintf( pszOut, nOutLen, "%s/%s", g_RmlRoot.Get(), p );
	V_FixSlashes( pszOut );
}

struct RmlFile_t
{
	Rml::String m_Data;
	size_t m_nPos;
};

static void RmlUi_HoistStyleLinks( Rml::String &text )
{
	size_t nSearch = 0;
	for ( ;; )
	{
		const size_t nOpen = text.find( "<style", nSearch );
		if ( nOpen == Rml::String::npos )
			return;
		const size_t nOpenEnd = text.find( '>', nOpen );
		const size_t nClose = nOpenEnd == Rml::String::npos ? Rml::String::npos : text.find( "</style>", nOpenEnd );
		if ( nClose == Rml::String::npos )
			return;
		const Rml::String body = text.substr( nOpenEnd + 1, nClose - nOpenEnd - 1 );
		Rml::String links;
		size_t i = 0;
		bool bOnlyLinks = true;
		while ( i < body.size() )
		{
			if ( isspace( ( unsigned char )body[i] ) )
			{
				++i;
				continue;
			}
			if ( body.compare( i, 5, "<link" ) )
			{
				bOnlyLinks = false;
				break;
			}
			const size_t nEnd = body.find( '>', i );
			if ( nEnd == Rml::String::npos )
			{
				bOnlyLinks = false;
				break;
			}
			links += body.substr( i, nEnd - i + 1 );
			i = nEnd + 1;
		}
		if ( bOnlyLinks && !links.empty() )
		{
			const size_t nBlockEnd = nClose + 8;
			text.replace( nOpen, nBlockEnd - nOpen, links );
			nSearch = nOpen + links.size();
		}
		else
		{
			nSearch = nClose + 8;
		}
	}
}

static Rml::String RmlUi_TagAttribute( const Rml::String &tag, const char *pszName )
{
	const Rml::String key = Rml::String( pszName ) + "=";
	size_t nPos = tag.find( key );
	while ( nPos != Rml::String::npos && nPos > 0 && !isspace( ( unsigned char )tag[nPos - 1] ) )
		nPos = tag.find( key, nPos + 1 );
	if ( nPos == Rml::String::npos || nPos + key.size() >= tag.size() )
		return Rml::String();
	const char chQuote = tag[nPos + key.size()];
	if ( chQuote != '"' && chQuote != '\'' )
		return Rml::String();
	const size_t nStart = nPos + key.size() + 1;
	const size_t nEnd = tag.find( chQuote, nStart );
	return nEnd == Rml::String::npos ? Rml::String() : tag.substr( nStart, nEnd - nStart );
}

static void RmlUi_ExpandIncludes( Rml::String &text, const char *pszFile, int nDepth )
{
	char szDir[MAX_PATH];
	V_ExtractFilePath( pszFile, szDir, sizeof( szDir ) );
	size_t nSearch = 0;
	for ( ;; )
	{
		const size_t nOpen = text.find( "<include", nSearch );
		if ( nOpen == Rml::String::npos )
			return;
		const size_t nTagEnd = text.find( '>', nOpen );
		if ( nTagEnd == Rml::String::npos )
			return;
		size_t nEnd = nTagEnd + 1;
		if ( text[nTagEnd - 1] != '/' )
		{
			const size_t nClose = text.find( "</include>", nTagEnd );
			if ( nClose != Rml::String::npos )
				nEnd = nClose + V_strlen( "</include>" );
		}
		const Rml::String src = RmlUi_TagAttribute( text.substr( nOpen, nTagEnd - nOpen ), "src" );
		Rml::String body;
		Rml::String links;
		if ( src.empty() )
		{
			Warning( "RmlUi: <include> without src in %s\n", pszFile );
		}
		else if ( nDepth >= 8 )
		{
			Warning( "RmlUi: includes nested too deep at %s in %s\n", src.c_str(), pszFile );
		}
		else
		{
			char szPath[MAX_PATH];
			if ( src[0] == '/' || src[0] == '\\' )
			{
				RmlUi_ResolvePath( src, szPath, sizeof( szPath ) );
			}
			else
			{
				V_ComposeFileName( szDir, src.c_str(), szPath, sizeof( szPath ) );
				V_FixSlashes( szPath );
			}
			CUtlBuffer buf;
			if ( g_pFullFileSystem->ReadFile( szPath, "GAME", buf ) )
			{
				RmlUi_WatchFile( szPath );
				Rml::String page( ( const char * )buf.Base(), buf.TellPut() );
				RmlUi_ExpandIncludes( page, szPath, nDepth + 1 );
				const size_t nHead = page.find( "<head" );
				const size_t nHeadEnd = nHead == Rml::String::npos ? Rml::String::npos : page.find( "</head>", nHead );
				for ( size_t nLink = nHead; nHeadEnd != Rml::String::npos && ( nLink = page.find( "<link", nLink + 1 ) ) < nHeadEnd; )
				{
					const size_t nLinkEnd = page.find( '>', nLink );
					if ( nLinkEnd == Rml::String::npos )
						break;
					const Rml::String link = page.substr( nLink, nLinkEnd - nLink + 1 );
					const Rml::String href = RmlUi_TagAttribute( link, "href" );
					if ( !href.empty() && text.find( href ) == Rml::String::npos && links.find( href ) == Rml::String::npos )
						links += link;
				}
				const size_t nBody = page.find( "<body" );
				const size_t nBodyStart = nBody == Rml::String::npos ? Rml::String::npos : page.find( '>', nBody );
				const size_t nBodyEnd = nBodyStart == Rml::String::npos ? Rml::String::npos : page.find( "</body>", nBodyStart );
				body = nBodyEnd == Rml::String::npos ? page : page.substr( nBodyStart + 1, nBodyEnd - nBodyStart - 1 );
			}
			else
			{
				Warning( "RmlUi: cannot include %s from %s\n", szPath, pszFile );
			}
		}
		text.replace( nOpen, nEnd - nOpen, body );
		nSearch = nOpen + body.size();
		const size_t nMainHeadEnd = links.empty() ? Rml::String::npos : text.find( "</head>" );
		if ( nMainHeadEnd != Rml::String::npos && nMainHeadEnd < nOpen )
		{
			text.insert( nMainHeadEnd, links );
			nSearch += links.size();
		}
	}
}

class CRmlFileInterface : public Rml::FileInterface
{
public:
	virtual Rml::FileHandle Open( const Rml::String &path ) override
	{
		char szPath[MAX_PATH];
		RmlUi_ResolvePath( path, szPath, sizeof( szPath ) );
		CUtlBuffer buf;
		if ( !g_pFullFileSystem->ReadFile( szPath, "GAME", buf ) )
			return 0;
		RmlUi_WatchFile( szPath );
		RmlFile_t *pFile = new RmlFile_t;
		pFile->m_Data.assign( ( const char * )buf.Base(), buf.TellPut() );
		pFile->m_nPos = 0;
		const char *pszExt = V_GetFileExtension( szPath );
		if ( pszExt && !V_stricmp( pszExt, "rml" ) )
		{
			RmlUi_ExpandIncludes( pFile->m_Data, szPath, 0 );
			RmlUi_HoistStyleLinks( pFile->m_Data );
		}
		return ( Rml::FileHandle )pFile;
	}

	virtual void Close( Rml::FileHandle file ) override
	{
		delete ( RmlFile_t * )file;
	}

	virtual size_t Read( void *pBuffer, size_t size, Rml::FileHandle file ) override
	{
		RmlFile_t *pFile = ( RmlFile_t * )file;
		const size_t nRead = MIN( size, pFile->m_Data.size() - pFile->m_nPos );
		memcpy( pBuffer, pFile->m_Data.data() + pFile->m_nPos, nRead );
		pFile->m_nPos += nRead;
		return nRead;
	}

	virtual bool Seek( Rml::FileHandle file, long offset, int origin ) override
	{
		RmlFile_t *pFile = ( RmlFile_t * )file;
		long nBase = 0;
		if ( origin == SEEK_CUR )
			nBase = ( long )pFile->m_nPos;
		else if ( origin == SEEK_END )
			nBase = ( long )pFile->m_Data.size();
		const long nPos = nBase + offset;
		if ( nPos < 0 || nPos > ( long )pFile->m_Data.size() )
			return false;
		pFile->m_nPos = ( size_t )nPos;
		return true;
	}

	virtual size_t Tell( Rml::FileHandle file ) override
	{
		return ( ( RmlFile_t * )file )->m_nPos;
	}

	virtual size_t Length( Rml::FileHandle file ) override
	{
		return ( ( RmlFile_t * )file )->m_Data.size();
	}
};

class CRmlSystemInterface : public Rml::SystemInterface
{
public:
	virtual double GetElapsedTime() override
	{
		return Plat_FloatTime();
	}

	virtual bool LogMessage( Rml::Log::Type type, const Rml::String &message ) override
	{
		if ( type == Rml::Log::LT_ERROR || type == Rml::Log::LT_ASSERT || type == Rml::Log::LT_WARNING )
			Warning( "RmlUi: %s\n", message.c_str() );
		else if ( rmlui_debug.GetBool() )
			Msg( "RmlUi: %s\n", message.c_str() );
		return true;
	}
};

class CRmlTexture : public ITextureRegenerator
{
public:
	CRmlTexture() : m_nWidth( 0 ), m_nHeight( 0 ), m_pTexture( NULL ), m_pMaterial( NULL ) {}

	virtual void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect ) override
	{
		if ( !m_Bits.Count() )
			return;
		CPixelWriter writer;
		writer.SetPixelMemory( pVTFTexture->Format(), pVTFTexture->ImageData( 0, 0, 0 ), pVTFTexture->RowSizeInBytes( 0 ) );
		int nXMax = MIN( pRect->x + pRect->width, m_nWidth );
		int nYMax = MIN( pRect->y + pRect->height, m_nHeight );
		for ( int y = pRect->y; y < nYMax; ++y )
		{
			writer.Seek( pRect->x, y );
			const unsigned char *pRGBA = &m_Bits[( y * m_nWidth + pRect->x ) * 4];
			for ( int x = pRect->x; x < nXMax; ++x )
			{
				writer.WritePixel( pRGBA[0], pRGBA[1], pRGBA[2], pRGBA[3] );
				pRGBA += 4;
			}
		}
	}

	virtual void Release() override {}

	CUtlVector<unsigned char> m_Bits;
	int m_nWidth;
	int m_nHeight;
	ITexture *m_pTexture;
	IMaterial *m_pMaterial;
};

static CRmlTexture *RmlUi_CreateTexture( const unsigned char *pRGBA, int nWidth, int nHeight, bool bPremultiplied )
{
	static int s_nTextureSerial = 0;
	char szName[64];
	V_snprintf( szName, sizeof( szName ), "__rmlui_texture_%d", s_nTextureSerial++ );

	CRmlTexture *pTex = new CRmlTexture;
	pTex->m_nWidth = nWidth;
	pTex->m_nHeight = nHeight;
	pTex->m_Bits.SetCount( nWidth * nHeight * 4 );
	for ( int i = 0; i < nWidth * nHeight; ++i )
	{
		const unsigned char *s = pRGBA + i * 4;
		unsigned char *d = &pTex->m_Bits[i * 4];
		d[3] = s[3];
		if ( bPremultiplied && s[3] && s[3] < 255 )
		{
			d[0] = ( unsigned char )MIN( 255, ( s[0] * 255 + s[3] / 2 ) / s[3] );
			d[1] = ( unsigned char )MIN( 255, ( s[1] * 255 + s[3] / 2 ) / s[3] );
			d[2] = ( unsigned char )MIN( 255, ( s[2] * 255 + s[3] / 2 ) / s[3] );
		}
		else
		{
			d[0] = s[0];
			d[1] = s[1];
			d[2] = s[2];
		}
	}

	int nFlags = TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD |
		TEXTUREFLAGS_SRGB | TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY;
	pTex->m_pTexture = materials->CreateProceduralTexture( szName, TEXTURE_GROUP_VGUI, nWidth, nHeight, IMAGE_FORMAT_RGBA8888, nFlags );
	if ( !pTex->m_pTexture )
	{
		delete pTex;
		return NULL;
	}

	KeyValues *pVMT = new KeyValues( "UnlitGeneric" );
	pVMT->SetInt( "$vertexcolor", 1 );
	pVMT->SetInt( "$vertexalpha", 1 );
	pVMT->SetInt( "$ignorez", 1 );
	pVMT->SetInt( "$no_fullbright", 1 );
	pVMT->SetInt( "$translucent", 1 );
	pVMT->SetInt( "$nocull", 1 );
	pVMT->SetString( "$basetexture", szName );
	pTex->m_pMaterial = materials->CreateMaterial( szName, pVMT );
	pTex->m_pMaterial->Refresh();

	pTex->m_pTexture->SetTextureRegenerator( pTex );
	pTex->m_pTexture->Download();
	++g_nRmlLiveTextures;
	return pTex;
}

static void RmlUi_ReleaseTexture( CRmlTexture *pTex )
{
	if ( !pTex )
		return;
	if ( pTex->m_pMaterial )
	{
		pTex->m_pMaterial->DecrementReferenceCount();
		pTex->m_pMaterial->DeleteIfUnreferenced();
	}
	if ( pTex->m_pTexture )
	{
		pTex->m_pTexture->SetTextureRegenerator( NULL );
		pTex->m_pTexture->DecrementReferenceCount();
		pTex->m_pTexture->DeleteIfUnreferenced();
	}
	delete pTex;
	--g_nRmlLiveTextures;
}

struct RmlGeometry_t
{
	CUtlVector<Rml::Vertex> m_Vertices;
	CUtlVector<int> m_Indices;
};

class CRmlRenderInterface : public Rml::RenderInterface
{
public:
	CRmlRenderInterface() : m_pWhite( NULL ), m_bScissor( false ), m_bTransform( false )
	{
		m_Scissor[0] = m_Scissor[1] = m_Scissor[2] = m_Scissor[3] = 0;
	}

	void Shutdown()
	{
		RmlUi_ReleaseTexture( m_pWhite );
		m_pWhite = NULL;
	}

	virtual Rml::CompiledGeometryHandle CompileGeometry( Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices ) override
	{
		RmlGeometry_t *pGeometry = new RmlGeometry_t;
		pGeometry->m_Vertices.CopyArray( vertices.data(), ( int )vertices.size() );
		pGeometry->m_Indices.CopyArray( indices.data(), ( int )indices.size() );
		++g_nRmlLiveGeometry;
		return ( Rml::CompiledGeometryHandle )pGeometry;
	}

	virtual void ReleaseGeometry( Rml::CompiledGeometryHandle geometry ) override
	{
		delete ( RmlGeometry_t * )geometry;
		--g_nRmlLiveGeometry;
	}

	virtual void RenderGeometry( Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle texture ) override
	{
		const RmlGeometry_t *pGeometry = ( const RmlGeometry_t * )geometry;
		if ( !pGeometry || !pGeometry->m_Indices.Count() )
			return;

		CRmlTexture *pTex = ( CRmlTexture * )texture;
		if ( !pTex )
		{
			if ( !m_pWhite )
			{
				const unsigned char white[4] = { 255, 255, 255, 255 };
				m_pWhite = RmlUi_CreateTexture( white, 1, 1, false );
			}
			pTex = m_pWhite;
		}
		if ( !pTex || !pTex->m_pMaterial )
			return;

		int nLeft = g_nRmlClip[0], nTop = g_nRmlClip[1], nRight = g_nRmlClip[2], nBottom = g_nRmlClip[3];
		if ( m_bScissor )
		{
			nLeft = MAX( nLeft, m_Scissor[0] + g_nRmlOffsetX );
			nTop = MAX( nTop, m_Scissor[1] + g_nRmlOffsetY );
			nRight = MIN( nRight, m_Scissor[2] + g_nRmlOffsetX );
			nBottom = MIN( nBottom, m_Scissor[3] + g_nRmlOffsetY );
		}
		if ( nRight <= nLeft || nBottom <= nTop )
			return;

		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->PushScissorRect( nLeft, nTop, nRight, nBottom );

		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, pTex->m_pMaterial );
		int nMaxVertices = 0, nMaxIndices = 0;
		pRenderContext->GetMaxToRender( pMesh, false, &nMaxVertices, &nMaxIndices );
		const int nVertices = pGeometry->m_Vertices.Count();
		const int nIndices = pGeometry->m_Indices.Count();
		if ( nVertices <= nMaxVertices && nIndices <= nMaxIndices )
		{
			CMeshBuilder meshBuilder;
			meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, nVertices, nIndices );
			for ( int i = 0; i < nVertices; ++i )
			{
				const Rml::Vertex &v = pGeometry->m_Vertices[i];
				unsigned char r = v.colour.red, g = v.colour.green, b = v.colour.blue, a = v.colour.alpha;
				if ( a && a < 255 )
				{
					r = ( unsigned char )MIN( 255, ( r * 255 + a / 2 ) / a );
					g = ( unsigned char )MIN( 255, ( g * 255 + a / 2 ) / a );
					b = ( unsigned char )MIN( 255, ( b * 255 + a / 2 ) / a );
				}
				float flVX = v.position.x + translation.x, flVY = v.position.y + translation.y;
				if ( m_bTransform )
				{
					const Rml::Vector4f vecOut = m_Transform * Rml::Vector4f( flVX, flVY, 0.0f, 1.0f );
					const float flW = fabsf( vecOut.w ) > 1e-6f ? vecOut.w : 1.0f;
					flVX = vecOut.x / flW;
					flVY = vecOut.y / flW;
				}
				meshBuilder.Position3f( flVX + g_nRmlOffsetX, flVY + g_nRmlOffsetY, 0.0f );
				meshBuilder.Color4ub( r, g, b, a );
				meshBuilder.TexCoord2f( 0, v.tex_coord.x, v.tex_coord.y );
				meshBuilder.AdvanceVertex();
			}
			for ( int i = 0; i < nIndices; ++i )
				meshBuilder.FastIndex( ( unsigned short )pGeometry->m_Indices[i] );
			meshBuilder.End();
			pMesh->Draw();
			++g_nRmlDrawnGeometry;
		}
		else
		{
			pMesh->MarkAsDrawn();
		}

		pRenderContext->PopScissorRect();
	}

	virtual Rml::TextureHandle LoadTexture( Rml::Vector2i &dimensions, const Rml::String &source ) override
	{
		char szPath[MAX_PATH];
		RmlUi_ResolvePath( source, szPath, sizeof( szPath ) );
		CUtlBuffer buf;
		if ( !g_pFullFileSystem->ReadFile( szPath, "GAME", buf ) )
		{
			Warning( "RmlUi: cannot read texture %s\n", szPath );
			return 0;
		}
		CUtlMemory<unsigned char> rgba;
		int nWidth = 0, nHeight = 0;
		if ( !TGALoader::LoadRGBA8888( buf, rgba, nWidth, nHeight ) || nWidth <= 0 || nHeight <= 0 )
		{
			Warning( "RmlUi: cannot decode texture %s (only TGA is supported)\n", szPath );
			return 0;
		}
		dimensions = Rml::Vector2i( nWidth, nHeight );
		return ( Rml::TextureHandle )RmlUi_CreateTexture( rgba.Base(), nWidth, nHeight, false );
	}

	virtual Rml::TextureHandle GenerateTexture( Rml::Span<const Rml::byte> source, Rml::Vector2i dimensions ) override
	{
		if ( dimensions.x <= 0 || dimensions.y <= 0 || source.size() < ( size_t )( dimensions.x * dimensions.y * 4 ) )
			return 0;
		return ( Rml::TextureHandle )RmlUi_CreateTexture( source.data(), dimensions.x, dimensions.y, true );
	}

	virtual void ReleaseTexture( Rml::TextureHandle texture ) override
	{
		RmlUi_ReleaseTexture( ( CRmlTexture * )texture );
	}

	virtual void EnableScissorRegion( bool enable ) override
	{
		m_bScissor = enable;
	}

	virtual void SetTransform( const Rml::Matrix4f *transform ) override
	{
		m_bTransform = transform != NULL;
		if ( transform )
			m_Transform = *transform;
	}

	virtual void SetScissorRegion( Rml::Rectanglei region ) override
	{
		m_Scissor[0] = region.Left();
		m_Scissor[1] = region.Top();
		m_Scissor[2] = region.Right();
		m_Scissor[3] = region.Bottom();
	}

private:
	CRmlTexture *m_pWhite;
	bool m_bScissor;
	int m_Scissor[4];
	bool m_bTransform;
	Rml::Matrix4f m_Transform;
};

class CRmlScriptListener : public Rml::EventListener
{
public:
	enum Op_t
	{
		OP_EXEC,
		OP_SET,
		OP_GET,
	};

	CRmlScriptListener( Op_t op, const Rml::String &argument ) : m_Op( op ), m_Argument( argument ) {}

	static void ApplyConVar( Rml::Element *pElement, const Rml::String &name )
	{
		ConVarRef ref( name.c_str(), true );
		if ( pElement && ref.IsValid() )
			pElement->SetAttribute( "value", Rml::String( ref.GetString() ) );
	}

	virtual void ProcessEvent( Rml::Event &event ) override
	{
		switch ( m_Op )
		{
		case OP_EXEC:
			engine->ClientCmd_Unrestricted( m_Argument.c_str() );
			break;
		case OP_SET:
		{
			Rml::String value = event.GetParameter< Rml::String >( "value", "" );
			if ( value.empty() && event.GetCurrentElement() )
				value = event.GetCurrentElement()->GetAttribute< Rml::String >( "value", "" );
			ConVarRef ref( m_Argument.c_str(), true );
			if ( ref.IsValid() )
				ref.SetValue( value.c_str() );
			break;
		}
		case OP_GET:
			ApplyConVar( event.GetCurrentElement(), m_Argument );
			break;
		}
	}

	virtual void OnDetach( Rml::Element * ) override
	{
		delete this;
	}

private:
	Op_t m_Op;
	Rml::String m_Argument;
};

class CRmlScriptInstancer : public Rml::EventListenerInstancer
{
public:
	virtual Rml::EventListener *InstanceEventListener( const Rml::String &value, Rml::Element *pElement ) override
	{
		const char *p = value.c_str();
		while ( *p == ' ' || *p == '\t' )
			++p;
		static const struct { const char *m_pszName; CRmlScriptListener::Op_t m_Op; } s_Ops[] =
		{
			{ "cvar.exec(", CRmlScriptListener::OP_EXEC },
			{ "cvar.set(", CRmlScriptListener::OP_SET },
			{ "cvar.get(", CRmlScriptListener::OP_GET },
		};
		for ( int i = 0; i < ARRAYSIZE( s_Ops ); ++i )
		{
			const int nLen = V_strlen( s_Ops[i].m_pszName );
			if ( V_strnicmp( p, s_Ops[i].m_pszName, nLen ) )
				continue;
			const char *pStart = p + nLen;
			while ( *pStart == ' ' )
				++pStart;
			char chQuote = 0;
			if ( *pStart == '\'' || *pStart == '"' )
				chQuote = *pStart++;
			const char *pEnd = chQuote ? strchr( pStart, chQuote ) : strchr( pStart, ')' );
			if ( !pEnd )
				break;
			Rml::String argument( pStart, pEnd - pStart );
			if ( s_Ops[i].m_Op == CRmlScriptListener::OP_GET )
				CRmlScriptListener::ApplyConVar( pElement, argument );
			return new CRmlScriptListener( s_Ops[i].m_Op, argument );
		}
		Warning( "RmlUi: unsupported event script '%s'\n", value.c_str() );
		return NULL;
	}
};

static CRmlFileInterface g_RmlFileInterface;
static CRmlSystemInterface g_RmlSystemInterface;
static CRmlRenderInterface g_RmlRenderInterface;
static CRmlScriptInstancer g_RmlScriptInstancer;

static void RmlUi_LoadFonts( const char *pszDir )
{
	char szWildcard[MAX_PATH];
	if ( g_RmlRoot.IsEmpty() )
		V_snprintf( szWildcard, sizeof( szWildcard ), "%s/*.*", pszDir );
	else
		V_snprintf( szWildcard, sizeof( szWildcard ), "%s/%s/*.*", g_RmlRoot.Get(), pszDir );

	FileFindHandle_t hFind;
	for ( const char *pszName = g_pFullFileSystem->FindFirstEx( szWildcard, "GAME", &hFind ); pszName;
		  pszName = g_pFullFileSystem->FindNext( hFind ) )
	{
		const char *pszExt = V_GetFileExtension( pszName );
		if ( !pszExt || ( V_stricmp( pszExt, "ttf" ) && V_stricmp( pszExt, "otf" ) ) )
			continue;
		char szPath[MAX_PATH];
		V_snprintf( szPath, sizeof( szPath ), "%s/%s", pszDir, pszName );
		const bool bFallback = V_stristr( pszName, "Regular" ) != NULL;
		if ( Rml::LoadFontFace( szPath, bFallback ) )
			++g_nRmlFonts;
		else
			Warning( "RmlUi: cannot load font %s\n", szPath );
	}
	g_pFullFileSystem->FindClose( hFind );
}

bool RmlUi_Initialize( const char *pszRootDir )
{
	if ( g_bRmlInitialized )
		return true;

	g_RmlRoot = pszRootDir ? pszRootDir : "";
	Rml::SetSystemInterface( &g_RmlSystemInterface );
	Rml::SetFileInterface( &g_RmlFileInterface );
	Rml::SetRenderInterface( &g_RmlRenderInterface );
	if ( !Rml::Initialise() )
	{
		Warning( "RmlUi: initialisation failed\n" );
		return false;
	}
	Rml::Factory::RegisterEventListenerInstancer( &g_RmlScriptInstancer );
	RmlUi_LoadFonts( "assets/fonts" );
	RmlUi_LoadFonts( "fonts" );
	g_bRmlInitialized = true;
	return true;
}

void RmlUi_Shutdown()
{
	if ( !g_bRmlInitialized )
		return;
	FOR_EACH_VEC( g_RmlPanels, i )
		g_RmlPanels[i]->DestroyContext();
	g_pRmlDefaultStyle.reset();
	Rml::Shutdown();
	g_RmlRenderInterface.Shutdown();
	g_bRmlInitialized = false;
}

void RmlUi_SetDefaultStyle( const char *pszRcss )
{
	g_RmlExtraDefaultStyle = pszRcss ? pszRcss : "";
	g_pRmlDefaultStyle.reset();
}

bool RmlUi_IsInitialized()
{
	return g_bRmlInitialized;
}

static Rml::Input::KeyIdentifier RmlUi_MapKey( vgui::KeyCode code )
{
	if ( code >= KEY_0 && code <= KEY_9 )
		return ( Rml::Input::KeyIdentifier )( Rml::Input::KI_0 + ( code - KEY_0 ) );
	if ( code >= KEY_A && code <= KEY_Z )
		return ( Rml::Input::KeyIdentifier )( Rml::Input::KI_A + ( code - KEY_A ) );
	if ( code >= KEY_PAD_0 && code <= KEY_PAD_9 )
		return ( Rml::Input::KeyIdentifier )( Rml::Input::KI_NUMPAD0 + ( code - KEY_PAD_0 ) );
	if ( code >= KEY_F1 && code <= KEY_F12 )
		return ( Rml::Input::KeyIdentifier )( Rml::Input::KI_F1 + ( code - KEY_F1 ) );

	switch ( code )
	{
	case KEY_SPACE: return Rml::Input::KI_SPACE;
	case KEY_ENTER: return Rml::Input::KI_RETURN;
	case KEY_PAD_ENTER: return Rml::Input::KI_NUMPADENTER;
	case KEY_ESCAPE: return Rml::Input::KI_ESCAPE;
	case KEY_BACKSPACE: return Rml::Input::KI_BACK;
	case KEY_TAB: return Rml::Input::KI_TAB;
	case KEY_DELETE: return Rml::Input::KI_DELETE;
	case KEY_INSERT: return Rml::Input::KI_INSERT;
	case KEY_HOME: return Rml::Input::KI_HOME;
	case KEY_END: return Rml::Input::KI_END;
	case KEY_PAGEUP: return Rml::Input::KI_PRIOR;
	case KEY_PAGEDOWN: return Rml::Input::KI_NEXT;
	case KEY_LEFT: return Rml::Input::KI_LEFT;
	case KEY_RIGHT: return Rml::Input::KI_RIGHT;
	case KEY_UP: return Rml::Input::KI_UP;
	case KEY_DOWN: return Rml::Input::KI_DOWN;
	case KEY_LSHIFT: return Rml::Input::KI_LSHIFT;
	case KEY_RSHIFT: return Rml::Input::KI_RSHIFT;
	case KEY_LCONTROL: return Rml::Input::KI_LCONTROL;
	case KEY_RCONTROL: return Rml::Input::KI_RCONTROL;
	case KEY_LALT: return Rml::Input::KI_LMENU;
	case KEY_RALT: return Rml::Input::KI_RMENU;
	case KEY_SEMICOLON: return Rml::Input::KI_OEM_1;
	case KEY_EQUAL: return Rml::Input::KI_OEM_PLUS;
	case KEY_COMMA: return Rml::Input::KI_OEM_COMMA;
	case KEY_MINUS: return Rml::Input::KI_OEM_MINUS;
	case KEY_PERIOD: return Rml::Input::KI_OEM_PERIOD;
	case KEY_SLASH: return Rml::Input::KI_OEM_2;
	case KEY_BACKQUOTE: return Rml::Input::KI_OEM_3;
	case KEY_LBRACKET: return Rml::Input::KI_OEM_4;
	case KEY_BACKSLASH: return Rml::Input::KI_OEM_5;
	case KEY_RBRACKET: return Rml::Input::KI_OEM_6;
	case KEY_APOSTROPHE: return Rml::Input::KI_OEM_7;
	case KEY_PAD_DIVIDE: return Rml::Input::KI_DIVIDE;
	case KEY_PAD_MULTIPLY: return Rml::Input::KI_MULTIPLY;
	case KEY_PAD_MINUS: return Rml::Input::KI_SUBTRACT;
	case KEY_PAD_PLUS: return Rml::Input::KI_ADD;
	case KEY_PAD_DECIMAL: return Rml::Input::KI_DECIMAL;
	default: return Rml::Input::KI_UNKNOWN;
	}
}

CRmlUiPanel::CRmlUiPanel( vgui::Panel *pParent, const char *pszName, bool bAcceptInput ) :
	BaseClass( pParent, pszName ),
	m_pContext( NULL ),
	m_pDocument( NULL ),
	m_bAcceptInput( bAcceptInput ),
	m_nLastDrawn( 0 ),
	m_flLastPaint( 0.0f ),
	m_nDumpedWide( 0 ),
	m_nDumpedTall( 0 )
{
	SetPaintBackgroundEnabled( false );
	SetPaintBorderEnabled( false );
	SetMouseInputEnabled( bAcceptInput );
	SetKeyBoardInputEnabled( bAcceptInput );
	CreateContext();
	g_RmlPanels.AddToTail( this );
}

CRmlUiPanel::~CRmlUiPanel()
{
	g_RmlPanels.FindAndRemove( this );
	DestroyContext();
}

void CRmlUiPanel::CreateContext()
{
	if ( m_pContext || !RmlUi_IsInitialized() )
		return;
	char szName[128];
	V_snprintf( szName, sizeof( szName ), "%s_%d", GetName(), ++g_nRmlContextSerial );
	m_ContextName = szName;
	int w, h;
	GetSize( w, h );
	m_pContext = Rml::CreateContext( szName, Rml::Vector2i( MAX( w, 1 ), MAX( h, 1 ) ) );
}

void CRmlUiPanel::DestroyContext()
{
	if ( !m_pContext )
		return;
	if ( RmlUi_IsInitialized() )
		Rml::RemoveContext( m_ContextName.Get() );
	m_pContext = NULL;
	m_pDocument = NULL;
}

bool CRmlUiPanel::LoadDocument( const char *pszPath )
{
	CreateContext();
	if ( !m_pContext )
		return false;
	if ( m_pDocument )
	{
		m_pDocument->Close();
		m_pDocument = NULL;
	}
	m_DocumentPath = pszPath;
	m_pDocument = m_pContext->LoadDocument( pszPath );
	if ( !m_pDocument )
		return false;
	if ( !g_pRmlDefaultStyle )
	{
		Rml::String style = "body { display: block; width: 100%; height: 100%; } ";
		style += g_RmlExtraDefaultStyle.Get();
		g_pRmlDefaultStyle = Rml::Factory::InstanceStyleSheetString( style );
	}
	const Rml::StyleSheetContainer *pDocumentStyle = m_pDocument->GetStyleSheetContainer();
	if ( g_pRmlDefaultStyle )
		m_pDocument->SetStyleSheetContainer( pDocumentStyle ? g_pRmlDefaultStyle->CombineStyleSheetContainer( *pDocumentStyle ) : g_pRmlDefaultStyle );
	m_pDocument->Show();
	m_nDumpedWide = m_nDumpedTall = 0;
	InvalidateLayout();
	return true;
}

void CRmlUiPanel::ReloadDocument()
{
	if ( m_DocumentPath.IsEmpty() )
		return;
	Rml::Factory::ClearStyleSheetCache();
	Rml::Factory::ClearTemplateCache();
	LoadDocument( m_DocumentPath.Get() );
}

Rml::Element *CRmlUiPanel::GetElementById( const char *pszId )
{
	return m_pDocument ? m_pDocument->GetElementById( pszId ) : NULL;
}

bool CRmlUiPanel::SetElementAttribute( const char *pszId, const char *pszName, const char *pszValue )
{
	Rml::Element *pElement = GetElementById( pszId );
	if ( !pElement )
		return false;
	pElement->SetAttribute( pszName, Rml::String( pszValue ) );
	return true;
}

bool CRmlUiPanel::SetElementProperty( const char *pszId, const char *pszName, const char *pszValue )
{
	Rml::Element *pElement = GetElementById( pszId );
	return pElement && pElement->SetProperty( pszName, pszValue );
}

bool CRmlUiPanel::SetElementClass( const char *pszId, const char *pszClass, bool bActive )
{
	Rml::Element *pElement = GetElementById( pszId );
	if ( !pElement )
		return false;
	pElement->SetClass( pszClass, bActive );
	return true;
}

void CRmlUiPanel::PerformLayout()
{
	BaseClass::PerformLayout();
	if ( !m_pContext )
		return;
	int w, h;
	GetSize( w, h );
	int nScreenW, nScreenH;
	vgui::surface()->GetScreenSize( nScreenW, nScreenH );
	m_pContext->SetDimensions( Rml::Vector2i( MAX( w, 1 ), MAX( h, 1 ) ) );
	m_pContext->SetDensityIndependentPixelRatio( ScaleWithScreen() ? MAX( nScreenH, 1 ) / 1080.0f : 1.0f );
}

void CRmlUiPanel::OnThink()
{
	BaseClass::OnThink();
	if ( !rmlui_autoreload.GetBool() || Plat_FloatTime() < g_flRmlNextWatchCheck )
		return;
	g_flRmlNextWatchCheck = Plat_FloatTime() + 0.5;
	const char *pszChanged = NULL;
	FOR_EACH_VEC( g_RmlWatchedFiles, i )
	{
		long nTime = g_pFullFileSystem->GetFileTime( g_RmlWatchedFiles[i].m_Path.Get(), "GAME" );
		if ( nTime != g_RmlWatchedFiles[i].m_nTime )
		{
			g_RmlWatchedFiles[i].m_nTime = nTime;
			if ( !pszChanged )
				pszChanged = g_RmlWatchedFiles[i].m_Path.Get();
		}
	}
	if ( !pszChanged )
		return;
	Msg( "RmlUi: %s changed, reloading documents\n", pszChanged );
	for ( int i = 0; i < g_RmlPanels.Count(); ++i )
		g_RmlPanels[i]->ReloadDocument();
}

void CRmlUiPanel::Spew()
{
	Msg( "RmlUi panel %s: context %s, %s, visible %d, size %dx%d, drew %d geometries %.2f s ago\n", GetName(), m_ContextName.Get(),
		m_DocumentPath.IsEmpty() ? "no document" : m_DocumentPath.Get(), IsVisible() ? 1 : 0, GetWide(), GetTall(), m_nLastDrawn,
		m_flLastPaint > 0.0f ? Plat_FloatTime() - m_flLastPaint : -1.0f );
	if ( m_pDocument )
		Msg( "  document '%s', %d children\n", m_pDocument->GetTitle().c_str(), m_pDocument->GetNumChildren() );
}

static void RmlUi_DumpElement( Rml::Element *pElement, int nDepth, int &nCount )
{
	if ( !pElement || nCount >= 400 )
		return;
	++nCount;
	char szIndent[64];
	int nIndent = MIN( nDepth * 2, ( int )sizeof( szIndent ) - 1 );
	memset( szIndent, ' ', nIndent );
	szIndent[nIndent] = 0;
	const Rml::Vector2f vecPos = pElement->GetAbsoluteOffset( Rml::BoxArea::Border );
	const Rml::Vector2f vecSize = pElement->GetBox().GetSize( Rml::BoxArea::Border );
	const Rml::ComputedValues &values = pElement->GetComputedValues();
	const Rml::Colourb bg = values.background_color();
	const Rml::Colourb fg = values.color();
	const Rml::Colourb img = values.image_color();
	if ( Rml::ElementText *pText = rmlui_dynamic_cast< Rml::ElementText * >( pElement ) )
	{
		Msg( "%s\"%s\" at %.0f,%.0f size %.0fx%.0f\n", szIndent, pText->GetText().c_str(), vecPos.x, vecPos.y, vecSize.x, vecSize.y );
		return;
	}
	Msg( "%s<%s id='%s' class='%s'> at %.0f,%.0f size %.0fx%.0f visible %d font %.1f color %d,%d,%d,%d bg %d,%d,%d,%d image %d,%d,%d,%d\n", szIndent,
		pElement->GetTagName().c_str(), pElement->GetId().c_str(), pElement->GetClassNames().c_str(), vecPos.x, vecPos.y, vecSize.x, vecSize.y,
		pElement->IsVisible() ? 1 : 0, values.font_size(), fg.red, fg.green, fg.blue, fg.alpha, bg.red, bg.green, bg.blue, bg.alpha, img.red, img.green, img.blue, img.alpha );
	for ( int i = 0; i < pElement->GetNumChildren( true ); ++i )
		RmlUi_DumpElement( pElement->GetChild( i ), nDepth + 1, nCount );
}

void CRmlUiPanel::Dump()
{
	Spew();
	if ( !m_pContext )
		return;
	Msg( "  context %dx%d dp ratio %.3f\n", m_pContext->GetDimensions().x, m_pContext->GetDimensions().y, m_pContext->GetDensityIndependentPixelRatio() );
	int nCount = 0;
	if ( m_pDocument )
		RmlUi_DumpElement( m_pDocument, 1, nCount );
}

CON_COMMAND( rmlui_dump, "Print the element layout of the named RmlUi panel, or of every panel." )
{
	for ( int i = 0; i < g_RmlPanels.Count(); ++i )
	{
		if ( args.ArgC() < 2 || !V_stricmp( args[1], g_RmlPanels[i]->GetName() ) )
			g_RmlPanels[i]->Dump();
	}
}

CON_COMMAND( rmlui_spew, "Print the RmlUi panels and render state." )
{
	Msg( "RmlUi %s: initialized %d, root '%s', fonts %d, live textures %d, live geometries %d, contexts %d\n", Rml::GetVersion().c_str(),
		RmlUi_IsInitialized() ? 1 : 0, g_RmlRoot.Get(), g_nRmlFonts, g_nRmlLiveTextures, g_nRmlLiveGeometry,
		RmlUi_IsInitialized() ? Rml::GetNumContexts() : 0 );
	for ( int i = 0; i < g_RmlPanels.Count(); ++i )
		g_RmlPanels[i]->Spew();
}

CON_COMMAND( rmlui_reload, "Reload the documents and style sheets of every RmlUi panel." )
{
	for ( int i = 0; i < g_RmlPanels.Count(); ++i )
		g_RmlPanels[i]->ReloadDocument();
}

void CRmlUiPanel::Paint()
{
	if ( !m_pContext )
		return;
	int x = 0, y = 0, w = 0, h = 0;
	vgui::ipanel()->GetAbsPos( GetVPanel(), x, y );
	GetSize( w, h );
	g_nRmlOffsetX = x;
	g_nRmlOffsetY = y;
	g_nRmlClip[0] = x;
	g_nRmlClip[1] = y;
	g_nRmlClip[2] = x + w;
	g_nRmlClip[3] = y + h;
	m_pContext->Update();
	g_nRmlDrawnGeometry = 0;
	m_pContext->Render();
	m_nLastDrawn = g_nRmlDrawnGeometry;
	m_flLastPaint = Plat_FloatTime();
	if ( rmlui_debug.GetInt() >= 2 && ( m_nDumpedWide != w || m_nDumpedTall != h ) )
	{
		m_nDumpedWide = w;
		m_nDumpedTall = h;
		Dump();
	}
}

int CRmlUiPanel::GetKeyModifiers() const
{
	int nState = 0;
	if ( vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL ) )
		nState |= Rml::Input::KM_CTRL;
	if ( vgui::input()->IsKeyDown( KEY_LSHIFT ) || vgui::input()->IsKeyDown( KEY_RSHIFT ) )
		nState |= Rml::Input::KM_SHIFT;
	if ( vgui::input()->IsKeyDown( KEY_LALT ) || vgui::input()->IsKeyDown( KEY_RALT ) )
		nState |= Rml::Input::KM_ALT;
	return nState;
}

static int RmlUi_MouseIndex( vgui::MouseCode code )
{
	switch ( code )
	{
	case MOUSE_LEFT: return 0;
	case MOUSE_RIGHT: return 1;
	case MOUSE_MIDDLE: return 2;
	case MOUSE_4: return 3;
	case MOUSE_5: return 4;
	default: return 0;
	}
}

void CRmlUiPanel::OnCursorMoved( int x, int y )
{
	if ( m_pContext && m_bAcceptInput )
		m_pContext->ProcessMouseMove( x, y, GetKeyModifiers() );
}

void CRmlUiPanel::OnCursorExited()
{
	if ( m_pContext && m_bAcceptInput )
		m_pContext->ProcessMouseLeave();
}

void CRmlUiPanel::OnMousePressed( vgui::MouseCode code )
{
	if ( !m_pContext || !m_bAcceptInput )
		return;
	RequestFocus();
	int x, y;
	vgui::input()->GetCursorPos( x, y );
	ScreenToLocal( x, y );
	OnCursorMoved( x, y );
	vgui::input()->SetMouseCapture( GetVPanel() );
	m_pContext->ProcessMouseButtonDown( RmlUi_MouseIndex( code ), GetKeyModifiers() );
}

void CRmlUiPanel::OnMouseDoublePressed( vgui::MouseCode code )
{
	OnMousePressed( code );
}

void CRmlUiPanel::OnMouseReleased( vgui::MouseCode code )
{
	if ( !m_pContext || !m_bAcceptInput )
		return;
	int x, y;
	vgui::input()->GetCursorPos( x, y );
	ScreenToLocal( x, y );
	OnCursorMoved( x, y );
	vgui::input()->SetMouseCapture( NULL );
	m_pContext->ProcessMouseButtonUp( RmlUi_MouseIndex( code ), GetKeyModifiers() );
}

void CRmlUiPanel::OnMouseWheeled( int delta )
{
	if ( m_pContext && m_bAcceptInput )
		m_pContext->ProcessMouseWheel( ( float )-delta, GetKeyModifiers() );
}

void CRmlUiPanel::OnKeyCodePressed( vgui::KeyCode code )
{
	Rml::Input::KeyIdentifier key = RmlUi_MapKey( code );
	if ( m_pContext && m_bAcceptInput && key != Rml::Input::KI_UNKNOWN && key != Rml::Input::KI_ESCAPE )
	{
		if ( !m_pContext->ProcessKeyDown( key, GetKeyModifiers() ) )
			return;
	}
	BaseClass::OnKeyCodePressed( code );
}

void CRmlUiPanel::OnKeyCodeReleased( vgui::KeyCode code )
{
	Rml::Input::KeyIdentifier key = RmlUi_MapKey( code );
	if ( m_pContext && m_bAcceptInput && key != Rml::Input::KI_UNKNOWN && key != Rml::Input::KI_ESCAPE )
	{
		if ( !m_pContext->ProcessKeyUp( key, GetKeyModifiers() ) )
			return;
	}
	BaseClass::OnKeyCodeReleased( code );
}

void CRmlUiPanel::OnKeyTyped( wchar_t unichar )
{
	if ( m_pContext && m_bAcceptInput && unichar >= 32 && unichar != 127 )
		m_pContext->ProcessTextInput( ( Rml::Character )unichar );
}
