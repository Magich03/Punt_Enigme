#include "cbase.h"
#include "filesystem.h"
#include "icinema.h"
#include "proxyentity.h"
#include "imaterialproxydict.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "vtf/vtf.h"
#include "tier0/memdbgon.h"

class C_EnvMovieRT;
static CUtlVector<C_EnvMovieRT *> s_Movies;

class C_EnvMovieRT : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_EnvMovieRT, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	C_EnvMovieRT() : m_Upload( this ), m_Module( NULL ), m_Factory( NULL ), m_Player( NULL ), m_Texture( NULL ),
		m_LastRestart( -1 ), m_Frame( -1 ), m_Finished( false )
	{
		s_Movies.AddToTail( this );
	}
	~C_EnvMovieRT()
	{
		s_Movies.FindAndRemove( this );
		if ( m_Texture )
		{
			m_Texture->SetTextureRegenerator( NULL );
			m_Texture->DecrementReferenceCount();
		}
		if ( m_Player ) m_Factory->Destroy( m_Player );
		if ( m_Module ) filesystem->UnloadModule( m_Module );
	}
	class CUpload : public ITextureRegenerator
	{
	public:
		CUpload( C_EnvMovieRT *owner ) : m_Owner( owner ) {}
		void Release() override {}
		void RegenerateTextureBits( ITexture *texture, IVTFTexture *vtf, Rect_t *rect ) override
		{
			m_Owner->Upload( texture, vtf, rect );
		}
	private:
		C_EnvMovieRT *m_Owner;
	} m_Upload;
	void Upload( ITexture *, IVTFTexture *vtf, Rect_t * )
	{
		if ( !m_Player || !m_Player->Pixels() || vtf->Width() != m_Player->Width() ||
			vtf->Height() != m_Player->Height() ) return;
		const int row = m_Player->Width() * 4;
		for ( int i = 0; i < m_Player->Height(); ++i )
			memcpy( vtf->ImageData( 0, 0, 0 ) + i * vtf->RowSizeInBytes( 0 ), m_Player->Pixels() + row * i, row );
	}
	ITexture *Texture( const char *name ) const
	{
		return !*name || !Q_stricmp( name, m_strMovieName ) ? m_Texture : NULL;
	}
	void OnDataChanged( DataUpdateType_t type ) override
	{
		BaseClass::OnDataChanged( type );
		if ( m_LastRestart != m_nRestart )
		{
			m_LastRestart = m_nRestart;
			m_Finished = false;
			if ( m_Player ) m_Player->Stop();
		}
		if ( m_Player ) m_Player->Pause( !m_bPlaying );
		SetNextClientThink( m_bPlaying ? CLIENT_THINK_ALWAYS : CLIENT_THINK_NEVER );
	}
	bool Open()
	{
		const char *name = m_strMovieName;
		if ( !Q_strnicmp( name, "media/", 6 ) || !Q_strnicmp( name, "media\\", 6 ) ) name += 6;
		if ( !*name || *name == '/' || *name == '\\' || strchr( name, ':' ) || strstr( name, ".." ) ||
			Q_strlen( name ) > MAX_PATH - 8 ) return false;
		char rel[MAX_PATH], path[MAX_PATH];
		Q_snprintf( rel, sizeof( rel ), "media/%s", name );
		if ( !filesystem->RelativePathToFullPath( rel, "GAME", path, sizeof( path ) ) ) return false;
		if ( !m_Module ) m_Module = filesystem->LoadModule( "cinema.dll", "EXECUTABLE_PATH", false );
		CreateInterfaceFn get = m_Module ? Sys_GetFactory( m_Module ) : NULL;
		if ( !m_Factory && get ) m_Factory = (IPuntMovieFactory *)get( PUNT_MOVIE_FACTORY_VERSION, NULL );
		if ( !m_Player && m_Factory ) m_Player = m_Factory->Create();
		if ( !m_Player || !m_Player->Open( path, false, NULL, Gain() ) ) return false;
		m_Frame = -1;
		if ( !m_Texture )
		{
			char id[64];
			Q_snprintf( id, sizeof( id ), "_rt_PuntMovie_%d", entindex() );
			m_Texture = materials->CreateProceduralTexture( id, TEXTURE_GROUP_OTHER, m_Player->Width(),
				m_Player->Height(), IMAGE_FORMAT_RGBA8888, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT |
				TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD | TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY );
			if ( !m_Texture ) return false;
			m_Texture->SetTextureRegenerator( &m_Upload );
		}
		return true;
	}
	float Gain() const
	{
		static ConVarRef volume( "volume" ), cinema( "cinema_volume" );
		return m_bSound ? clamp( volume.GetFloat() * cinema.GetFloat(), 0.0f, 1.0f ) : 0;
	}
	void ClientThink() override
	{
		if ( m_Finished || !m_bPlaying ) return;
		if ( ( !m_Player || !m_Player->IsPlaying() ) && !Open() )
		{
			Warning( "env_movie_rt: cannot open '%s'\n", m_strMovieName );
			m_Finished = true;
			SetNextClientThink( CLIENT_THINK_NEVER );
			return;
		}
		m_Player->SetVolume( Gain() );
		if ( !m_Player->Update( clamp( gpGlobals->frametime, 0.0f, 0.25f ) ) )
		{
			m_Player->Stop();
			m_Finished = !m_bLoop;
			if ( m_Finished ) SetNextClientThink( CLIENT_THINK_NEVER );
			return;
		}
		if ( m_Frame != m_Player->Frame() )
		{
			m_Frame = m_Player->Frame();
			m_Texture->Download();
		}
	}
	char m_strMovieName[MAX_PATH];
	int m_nRestart;
	bool m_bSound, m_bLoop, m_bPlaying;
	CSysModule *m_Module;
	IPuntMovieFactory *m_Factory;
	IPuntCinema *m_Player;
	ITexture *m_Texture;
	int m_LastRestart, m_Frame;
	bool m_Finished;
};

IMPLEMENT_CLIENTCLASS_DT( C_EnvMovieRT, DT_EnvMovieRT, CEnvMovieRT )
	RecvPropString( RECVINFO( m_strMovieName ) ),
	RecvPropBool( RECVINFO( m_bPlaying ) ),
	RecvPropBool( RECVINFO( m_bLoop ) ),
	RecvPropBool( RECVINFO( m_bSound ) ),
	RecvPropInt( RECVINFO( m_nRestart ) ),
END_RECV_TABLE()

class CPuntMovieProxy : public CEntityMaterialProxy
{
public:
	bool Init( IMaterial *material, KeyValues *keys ) override
	{
		Q_strncpy( m_Name, keys->GetString( "moviename", "" ), sizeof( m_Name ) );
		bool found = false;
		m_Var = material->FindVar( "$basetexture", &found, false );
		return found;
	}
	void OnBind( C_BaseEntity * ) override
	{
		FOR_EACH_VEC( s_Movies, i )
		{
			ITexture *texture = s_Movies[i]->Texture( m_Name );
			if ( texture )
			{
				m_Var->SetTextureValue( texture );
				return;
			}
		}
	}
	IMaterial *GetMaterial() override { return m_Var->GetOwningMaterial(); }
private:
	IMaterialVar *m_Var;
	char m_Name[MAX_PATH];
};
EXPOSE_MATERIAL_PROXY( CPuntMovieProxy, MovieRT );

CON_COMMAND( punt_movie_status, "Display world movie decoder status." )
{
	FOR_EACH_VEC( s_Movies, i )
	{
		C_EnvMovieRT *movie = s_Movies[i];
		Msg( "env_movie_rt %s frame %d playing %d texture %d\n", movie->m_strMovieName, movie->m_Frame,
			movie->m_bPlaying && !movie->m_Finished, movie->m_Texture != NULL );
	}
}
