//========= Copyright Valve Corporation, All rights reserved. ============//
//
// PUNT shader shards, see shadershards.h.
//
// Shard file:  uint32 version | uint8 iv[16] | AES-256-CTR( HLSL source )
//   key = the 32 ASCII bytes "C74CD27FFC4F5EBC9F8A3F9CF521FAE3" (counter incremented big-endian,
//   as tiny-AES does). Lookup by shader family as PUNT does: "<base>_ps" or "<base>_vs" followed
//   by 2x, 30, 20b, 20, xx.
// Compile: D3DCompile( source, "main", profile ) with one define per combo (dynamic combos first,
//   then static, values from the mixed-radix combo index) plus SHADER_MODEL_<PROFILE>=1.
// Cache:   shadershards.cache in the game directory, entries appended as combos get compiled.
//
//=====================================================================================//

#include "shadershards.h"
#include "filesystem.h"
#include "tier0/dbg.h"
#include "tier1/strtools.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlstringmap.h"
#include "tier1/utlstring.h"
#include "tier1/utldict.h"
#include "tier0/icommandline.h"
#include "tier0/platform.h"
#include "tier1/checksum_crc.h"
#include "shaderlib/shadercombosemantics.h"
#ifdef _WIN32
#include "winlite.h"
#else
#include <mutex>
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

namespace
{

//-----------------------------------------------------------------------------
// AES-256 (encryption only, for CTR mode)
//-----------------------------------------------------------------------------
const uint8 s_Sbox[256] =
{
	0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
	0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
	0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
	0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
	0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
	0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
	0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
	0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
	0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
	0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
	0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
	0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
	0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
	0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
	0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
	0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
};

const uint8 s_Rcon[11] = { 0x8d, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36 };
const int AES_ROUNDS = 14;

void AesExpandKey( const uint8 *pKey, uint8 *pRoundKeys /* 240 bytes */ )
{
	memcpy( pRoundKeys, pKey, 32 );
	for ( int i = 8; i < 4 * ( AES_ROUNDS + 1 ); i++ )
	{
		uint8 t[4];
		memcpy( t, pRoundKeys + ( i - 1 ) * 4, 4 );
		if ( i % 8 == 0 )
		{
			uint8 u = t[0];
			t[0] = s_Sbox[t[1]] ^ s_Rcon[i / 8];
			t[1] = s_Sbox[t[2]];
			t[2] = s_Sbox[t[3]];
			t[3] = s_Sbox[u];
		}
		else if ( i % 8 == 4 )
		{
			for ( int j = 0; j < 4; j++ )
				t[j] = s_Sbox[t[j]];
		}
		for ( int j = 0; j < 4; j++ )
			pRoundKeys[i * 4 + j] = pRoundKeys[( i - 8 ) * 4 + j] ^ t[j];
	}
}

inline uint8 XTime( uint8 x )
{
	return (uint8)( ( x << 1 ) ^ ( ( x & 0x80 ) ? 0x1b : 0 ) );
}

void AesEncryptBlock( const uint8 *pRoundKeys, uint8 *s )
{
	for ( int i = 0; i < 16; i++ )
		s[i] ^= pRoundKeys[i];
	for ( int r = 1; r <= AES_ROUNDS; r++ )
	{
		uint8 t[16];
		for ( int i = 0; i < 16; i++ )
			s[i] = s_Sbox[s[i]];
		// shift rows: state is column major, s[c*4+row]
		for ( int c = 0; c < 4; c++ )
			for ( int row = 0; row < 4; row++ )
				t[c * 4 + row] = s[( ( c + row ) % 4 ) * 4 + row];
		if ( r != AES_ROUNDS )
		{
			for ( int c = 0; c < 4; c++ )
			{
				uint8 *a = t + c * 4;
				uint8 all = a[0] ^ a[1] ^ a[2] ^ a[3];
				uint8 a0 = a[0];
				a[0] ^= all ^ XTime( a[0] ^ a[1] );
				a[1] ^= all ^ XTime( a[1] ^ a[2] );
				a[2] ^= all ^ XTime( a[2] ^ a[3] );
				a[3] ^= all ^ XTime( a[3] ^ a0 );
			}
		}
		for ( int i = 0; i < 16; i++ )
			s[i] = t[i] ^ pRoundKeys[r * 16 + i];
	}
}

void AesCtrXcrypt( uint8 *pData, int nSize, const uint8 *pKey, const uint8 *pIV )
{
	uint8 roundKeys[240];
	AesExpandKey( pKey, roundKeys );
	uint8 counter[16], keyStream[16];
	memcpy( counter, pIV, 16 );
	for ( int i = 0; i < nSize; i++ )
	{
		if ( ( i & 15 ) == 0 )
		{
			memcpy( keyStream, counter, 16 );
			AesEncryptBlock( roundKeys, keyStream );
			for ( int j = 15; j >= 0; j-- )
			{
				if ( ++counter[j] )
					break;
			}
		}
		pData[i] ^= keyStream[i & 15];
	}
}

const char s_ShardKey[] = "C74CD27FFC4F5EBC9F8A3F9CF521FAE3";

//-----------------------------------------------------------------------------
// D3DCompile, loaded from d3dcompiler_47 at first use (no SDK headers needed)
//-----------------------------------------------------------------------------
#ifdef _WIN32
struct ShardMacro_t
{
	const char *Name;
	const char *Definition;
};

// ID3DBlob: IUnknown's three methods followed by GetBufferPointer/GetBufferSize (vtable layout)
struct IShardBlob
{
	virtual HRESULT STDMETHODCALLTYPE QueryInterface( const GUID &riid, void **ppvObject ) = 0;
	virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
	virtual ULONG STDMETHODCALLTYPE Release() = 0;
	virtual void * STDMETHODCALLTYPE GetBufferPointer() = 0;
	virtual SIZE_T STDMETHODCALLTYPE GetBufferSize() = 0;
};

typedef HRESULT ( WINAPI *D3DCompileFn )( const void *pSrcData, SIZE_T nSrcDataSize, const char *pSourceName,
	const ShardMacro_t *pDefines, void *pInclude, const char *pEntryPoint, const char *pTarget,
	UINT nFlags1, UINT nFlags2, IShardBlob **ppCode, IShardBlob **ppErrorMsgs );

D3DCompileFn GetD3DCompile()
{
	static D3DCompileFn s_pfn = NULL;
	static bool s_bTried = false;
	if ( !s_bTried )
	{
		s_bTried = true;
		const char *pDlls[] = { "d3dcompiler_47.dll", "d3dcompiler_46.dll", "d3dcompiler_43.dll" };
		for ( int i = 0; i < ARRAYSIZE( pDlls ) && !s_pfn; i++ )
		{
			HMODULE hModule = LoadLibraryA( pDlls[i] );
			if ( hModule )
			{
				s_pfn = (D3DCompileFn)GetProcAddress( hModule, "D3DCompile" );
			}
		}
		if ( !s_pfn )
		{
			Warning( "Shader shards: no d3dcompiler DLL with D3DCompile found, PUNT shaders can't be compiled\n" );
		}
	}
	return s_pfn;
}

//-----------------------------------------------------------------------------
#endif

// Shards and the compiled-combo cache
//-----------------------------------------------------------------------------
struct Shard_t
{
	bool		m_bExists;
	bool		m_bLoaded;
	bool		m_bPlainSource;	// shaders/src/*.fxc (this tree's flattened sources) instead of an encrypted shard
	CUtlString	m_Path;
	uint32		m_nVersion;
	CUtlBuffer	m_Source;
};

CUtlStringMap< Shard_t > s_Shards;					// key: <vcs name>|<v or p>|<shard or source>
CUtlStringMap< CUtlVector< uint8 > > s_CompiledCache;	// key: <vcs name>|<version>|<combo>
bool s_bCacheLoaded = false;

const char *CACHE_FILE = "shadershards.cache";
const uint32 CACHE_MAGIC = 0x31435353;	// "SSC1"

void CacheKey( char *pOut, int nOutSize, const char *pShaderName, uint32 nVersion, uint32 nCombo )
{
	V_snprintf( pOut, nOutSize, "%s|%08x|%u", pShaderName, nVersion, nCombo );
}

void LoadCache()
{
	if ( s_bCacheLoaded )
		return;
	s_bCacheLoaded = true;

	CUtlBuffer buf;
	if ( !g_pFullFileSystem->ReadFile( CACHE_FILE, "MOD", buf ) )
		return;
	if ( buf.TellPut() < 4 || buf.GetUnsignedInt() != CACHE_MAGIC )
		return;
	while ( buf.GetBytesRemaining() > 12 )
	{
		char szKey[256];
		buf.GetString( szKey, sizeof( szKey ) );
		uint32 nSize = buf.GetUnsignedInt();
		if ( !buf.IsValid() || (int)nSize > buf.GetBytesRemaining() )
			break;
		CUtlVector< uint8 > &code = s_CompiledCache[szKey];
		code.SetCount( nSize );
		buf.Get( code.Base(), nSize );
	}
}

void AppendCache( const char *pKey, const void *pData, int nSize )
{
	bool bNew = !g_pFullFileSystem->FileExists( CACHE_FILE, "MOD" );
	FileHandle_t hFile = g_pFullFileSystem->Open( CACHE_FILE, bNew ? "wb" : "ab", "MOD" );
	if ( hFile == FILESYSTEM_INVALID_HANDLE )
		return;
	if ( bNew )
	{
		g_pFullFileSystem->Write( &CACHE_MAGIC, sizeof( CACHE_MAGIC ), hFile );
	}
	g_pFullFileSystem->Write( pKey, V_strlen( pKey ) + 1, hFile );
	uint32 nSize32 = nSize;
	g_pFullFileSystem->Write( &nSize32, sizeof( nSize32 ), hFile );
	g_pFullFileSystem->Write( pData, nSize, hFile );
	g_pFullFileSystem->Close( hFile );
}

Shard_t &FindShard( const char *pShaderName, bool bVertexShader, bool bPlainSource )
{
	char szKey[MAX_PATH];
	V_snprintf( szKey, sizeof( szKey ), "%s|%c|%c", pShaderName, bVertexShader ? 'v' : 'p', bPlainSource ? 's' : 'e' );
	if ( s_Shards.Defined( szKey ) )
		return s_Shards[szKey];

	// Source-owned Punt shaders take precedence over the original shard.
	if ( !bPlainSource && !V_strnicmp( pShaderName, "punt_", 5 ) )
	{
		Shard_t &source = FindShard( pShaderName, bVertexShader, true );
		if ( source.m_bExists )
			return source;
	}

	Shard_t &shard = s_Shards[szKey];
	shard.m_bExists = shard.m_bLoaded = false;
	shard.m_bPlainSource = bPlainSource;
	shard.m_nVersion = 0;

	// PUNT shaders are registered by the PUNT shader DLL as "punt_<vcs name>" so they never take
	// the place of a Portal 2 shader of the same name (whose combo layout differs). Only those use
	// the encrypted shards; the plain sources serve Portal 2 shaders' missing .vcs combos.
	static const char s_szPuntPrefix[] = "punt_";
	if ( !bPlainSource )
	{
		if ( V_strnicmp( pShaderName, s_szPuntPrefix, sizeof( s_szPuntPrefix ) - 1 ) )
			return shard;
		pShaderName += sizeof( s_szPuntPrefix ) - 1;
	}

	// family name: everything before the last '_', then _ps / _vs and the version suffixes
	char szBase[MAX_PATH];
	V_strncpy( szBase, pShaderName, sizeof( szBase ) );
	char *pUnderscore = V_strrchr( szBase, '_' );
	if ( pUnderscore )
		*pUnderscore = 0;
	const char *pSuffixes[] = { "2x", "30", "20b", "20", "xx" };
	for ( int i = 0; i < ARRAYSIZE( pSuffixes ); i++ )
	{
		char szPath[MAX_PATH];
		V_snprintf( szPath, sizeof( szPath ), bPlainSource ? "shaders\\src\\%s_%s%s.fxc" : "shaders\\shards\\%s_%s%s.sshard",
			szBase, bVertexShader ? "vs" : "ps", pSuffixes[i] );
		if ( g_pFullFileSystem->FileExists( szPath, "PLATFORM" ) )
		{
			shard.m_bExists = true;
			shard.m_Path = szPath;
			break;
		}
	}
	return shard;
}

bool LoadShardSource( Shard_t &shard )
{
	if ( shard.m_bLoaded )
		return shard.m_Source.TellPut() > 0;
	shard.m_bLoaded = true;

	CUtlBuffer raw;
	if ( !g_pFullFileSystem->ReadFile( shard.m_Path.Get(), "PLATFORM", raw ) || raw.TellPut() <= 20 )
	{
		Warning( "Failed to load Shard at %s\n", shard.m_Path.Get() );
		return false;
	}
	if ( shard.m_bPlainSource )
	{
		// plain HLSL: the version is a checksum of the text, so the cache follows source changes
		shard.m_nVersion = CRC32_ProcessSingleBuffer( raw.Base(), raw.TellPut() );
		shard.m_Source.Put( raw.Base(), raw.TellPut() );
		return true;
	}
	const uint8 *pRaw = (const uint8 *)raw.Base();
	shard.m_nVersion = *(const uint32 *)pRaw;
	int nSize = raw.TellPut() - 20;
	shard.m_Source.EnsureCapacity( nSize + 1 );
	shard.m_Source.Put( pRaw + 20, nSize );
	AesCtrXcrypt( (uint8 *)shard.m_Source.Base(), nSize, (const uint8 *)s_ShardKey, pRaw + 4 );
	return true;
}

const char *ShaderProfile( const char *pShaderName, bool bVertexShader )
{
	// as PUNT maps them (ps20 is compiled as ps_2_0)
	if ( bVertexShader )
	{
		if ( V_stristr( pShaderName, "vs20" ) )		return "vs_2_0";
		if ( V_stristr( pShaderName, "vs11" ) )		return "vs_1_1";
		if ( V_stristr( pShaderName, "vs14" ) )		return "vs_1_1";
		if ( V_stristr( pShaderName, "vs30" ) )		return "vs_3_0";
		return NULL;
	}
	if ( V_stristr( pShaderName, "ps20b" ) )		return "ps_2_b";
	if ( V_stristr( pShaderName, "ps20" ) )			return "ps_2_0";
	if ( V_stristr( pShaderName, "ps11" ) )			return "ps_1_1";
	if ( V_stristr( pShaderName, "ps14" ) )			return "ps_1_4";
	if ( V_stristr( pShaderName, "ps30" ) )			return "ps_3_0";
	return NULL;
}

} // namespace


bool ShaderShards::Exists( const char *pShaderName, bool bVertexShader )
{
	return FindShard( pShaderName, bVertexShader, false ).m_bExists;
}

bool ShaderShards::SourceExists( const char *pShaderName, bool bVertexShader )
{
	return FindShard( pShaderName, bVertexShader, true ).m_bExists;
}

int ShaderShards::NumDynamicCombos( const ShaderComboSemantics_t *pSemantics )
{
	int nCount = 1;
	for ( int i = 0; i < pSemantics->nDynamicShaderComboArrayCount; i++ )
	{
		const ShaderComboInformation_t &combo = pSemantics->pDynamicShaderComboArray[i];
		nCount *= combo.m_nComboMax - combo.m_nComboMin + 1;
	}
	return nCount;
}

//-----------------------------------------------------------------------------
// Compiling, on the calling thread or on worker threads.
//
// D3DCompile takes 0.1 to 1.5 s for one combo of the big shaders, so compiling a combo when it is
// first drawn stalls the game. When a material's shaders get created (material precache, i.e. while
// a level or the menu loads) Prefetch queues the dynamic combos that static combo will most likely
// use; worker threads compile them in parallel and FinishPending (end of CacheUsedMaterials) waits
// for the ones queued with load priority. Unusual combos (water fog, morphing, ...) keep compiling
// in the background afterwards. Everything is written to shadershards.cache, so a level that was
// loaded once doesn't compile anything again.
//-----------------------------------------------------------------------------
namespace
{

enum
{
	PRIORITY_LOAD = 0,		// the level load waits for these
	PRIORITY_BACKGROUND,	// compiled after the load ones, nobody waits unless the combo gets drawn
	NUM_PRIORITIES,
};

const int MAX_PREFETCH_PER_STATIC_COMBO = 64;
const int MAX_LOAD_PREFETCH_PER_STATIC_COMBO = 24;

struct CompileRequest_t
{
	CUtlString m_Key;
	CUtlString m_Name;
	const char *m_pProfile;
	const char *m_pSource;		// the shard's decrypted source, alive until Shutdown
	int m_nSourceSize;
	int m_nStaticIndex;
	int m_nDynamicIndex;
	CUtlVector< CUtlString > m_MacroNames;
	CUtlVector< CUtlString > m_MacroValues;
};

#ifdef _WIN32
struct ShardJob_t : public CompileRequest_t
{
	bool m_bRunning;
	int m_nPriority;
};

// guards the shard table, the compiled cache, the cache file and the job lists
CRITICAL_SECTION s_Lock;
CONDITION_VARIABLE s_WorkCV;		// a job was queued (or quit)
CONDITION_VARIABLE s_DoneCV;		// a job finished
bool s_bLockInitialized = false;
bool s_bQuit = false;
CUtlVector< HANDLE > s_Workers;
CUtlVector< ShardJob_t * > s_Queue[NUM_PRIORITIES];
CUtlDict< ShardJob_t *, int > s_Jobs;	// queued or running jobs by cache key
int s_nPending[NUM_PRIORITIES];			// queued + running
int s_nCompiled = 0;					// compiled by the workers since the last FinishPending

void InitLock()
{
	if ( s_bLockInitialized )
		return;
	s_bLockInitialized = true;
	InitializeCriticalSection( &s_Lock );
	InitializeConditionVariable( &s_WorkCV );
	InitializeConditionVariable( &s_DoneCV );
}

// The window shows "not responding" when its thread checks no messages for 5 seconds; peeking
// is enough to prevent that without dispatching anything in the middle of a load.
void KeepWindowResponsive()
{
	MSG msg;
	PeekMessage( &msg, NULL, 0, 0, PM_NOREMOVE );
}

#else
std::mutex s_CacheMutex;
#endif

// call with s_Lock held
bool BuildRequest( CompileRequest_t &req, const char *pShaderName, bool bVertexShader, const ShaderComboSemantics_t *pSemantics,
	int nStaticIndex, int nDynamicIndex, bool bPlainSource )
{
	Shard_t &shard = FindShard( pShaderName, bVertexShader, bPlainSource );
	if ( !shard.m_bExists || !LoadShardSource( shard ) )
		return false;
	const char *pProfile = ShaderProfile( pShaderName, bVertexShader );
	if ( !pProfile )
		return false;

	uint32 nCombo = (uint32)( nStaticIndex + nDynamicIndex );
	char szKey[512];
	CacheKey( szKey, sizeof( szKey ), pShaderName, shard.m_nVersion, nCombo );
	req.m_Key = szKey;
	req.m_Name = pShaderName;
	req.m_pProfile = pProfile;
	req.m_pSource = (const char *)shard.m_Source.Base();
	req.m_nSourceSize = shard.m_Source.TellPut();
	req.m_nStaticIndex = nStaticIndex;
	req.m_nDynamicIndex = nDynamicIndex;

	// one define per combo: dynamic combos first, then static (mixed radix over the combo index)
	int nCombos = pSemantics->nDynamicShaderComboArrayCount + pSemantics->nStaticShaderComboArrayCount;
	req.m_MacroNames.SetCount( nCombos + 1 );
	req.m_MacroValues.SetCount( nCombos + 1 );
	uint32 nRemaining = nCombo;
	for ( int i = 0; i < nCombos; i++ )
	{
		const ShaderComboInformation_t &combo = ( i < pSemantics->nDynamicShaderComboArrayCount )
			? pSemantics->pDynamicShaderComboArray[i]
			: pSemantics->pStaticShaderComboArray[i - pSemantics->nDynamicShaderComboArrayCount];
		uint32 nRange = combo.m_nComboMax - combo.m_nComboMin + 1;
		char szValue[16];
		V_snprintf( szValue, sizeof( szValue ), "%d", (int)( nRemaining % nRange ) + combo.m_nComboMin );
		nRemaining /= nRange;
		req.m_MacroNames[i] = combo.m_pComboName;
		req.m_MacroValues[i] = szValue;
	}
	char szShaderModel[64];
	V_snprintf( szShaderModel, sizeof( szShaderModel ), "SHADER_MODEL_%s", pProfile );
	V_strupr( szShaderModel );
	req.m_MacroNames[nCombos] = szShaderModel;
	req.m_MacroValues[nCombos] = "1";
	return true;
}

#ifdef _WIN32
// no lock needed: works on the request's own data
bool RunCompile( const CompileRequest_t &req, CUtlVector< uint8 > &byteCode )
{
	D3DCompileFn pfnCompile = GetD3DCompile();
	if ( !pfnCompile )
		return false;

	CUtlVector< ShardMacro_t > macros;
	macros.SetCount( req.m_MacroNames.Count() + 1 );
	for ( int i = 0; i < req.m_MacroNames.Count(); i++ )
	{
		macros[i].Name = req.m_MacroNames[i].Get();
		macros[i].Definition = req.m_MacroValues[i].Get();
	}
	macros.Tail().Name = NULL;
	macros.Tail().Definition = NULL;

	IShardBlob *pCode = NULL, *pErrors = NULL;
	HRESULT hr = pfnCompile( req.m_pSource, req.m_nSourceSize, req.m_Name.Get(), macros.Base(),
		NULL, "main", req.m_pProfile, 0, 0, &pCode, &pErrors );
	if ( FAILED( hr ) || !pCode )
	{
		Warning( "Failed to compile ShaderShard %s\nInto static idx %i dynamic idx %i\n%s\n", req.m_Name.Get(), req.m_nStaticIndex,
			req.m_nDynamicIndex, pErrors ? (const char *)pErrors->GetBufferPointer() : "" );
		if ( pErrors )
			pErrors->Release();
		if ( pCode )
			pCode->Release();
		return false;
	}
	if ( pErrors )
		pErrors->Release();

	byteCode.SetCount( (int)pCode->GetBufferSize() );
	memcpy( byteCode.Base(), pCode->GetBufferPointer(), byteCode.Count() );
	pCode->Release();
	return true;
}

// call with s_Lock held
void StoreResult( const CompileRequest_t &req, bool bOk, const CUtlVector< uint8 > &byteCode )
{
	if ( !bOk )
	{
		s_CompiledCache[req.m_Key.Get()].Purge();	// remember the failure for this run
	}
	else
	{
		s_CompiledCache[req.m_Key.Get()] = byteCode;
		AppendCache( req.m_Key.Get(), byteCode.Base(), byteCode.Count() );
	}
	WakeAllConditionVariable( &s_DoneCV );
}

// call with s_Lock held; takes the job out of the job lists and frees it
void RemoveJob( ShardJob_t *pJob )
{
	if ( !pJob->m_bRunning )
	{
		s_Queue[pJob->m_nPriority].FindAndRemove( pJob );
	}
	int nIndex = s_Jobs.Find( pJob->m_Key.Get() );
	if ( nIndex != s_Jobs.InvalidIndex() )
	{
		s_Jobs.RemoveAt( nIndex );
	}
	s_nPending[pJob->m_nPriority]--;
	delete pJob;
}

DWORD WINAPI ShardWorkerThread( void * )
{
	EnterCriticalSection( &s_Lock );
	for ( ;; )
	{
		ShardJob_t *pJob = NULL;
		while ( !s_bQuit )
		{
			for ( int p = 0; p < NUM_PRIORITIES && !pJob; p++ )
			{
				if ( s_Queue[p].Count() )
				{
					pJob = s_Queue[p][0];
					s_Queue[p].Remove( 0 );
				}
			}
			if ( pJob )
				break;
			SleepConditionVariableCS( &s_WorkCV, &s_Lock, INFINITE );
		}
		if ( !pJob )
			break;

		pJob->m_bRunning = true;
		LeaveCriticalSection( &s_Lock );
		CUtlVector< uint8 > byteCode;
		bool bOk = RunCompile( *pJob, byteCode );
		EnterCriticalSection( &s_Lock );

		StoreResult( *pJob, bOk, byteCode );
		s_nCompiled++;
		RemoveJob( pJob );
	}
	LeaveCriticalSection( &s_Lock );
	return 0;
}

// call with s_Lock held
bool StartWorkers()
{
	if ( s_Workers.Count() )
		return true;
	if ( !GetD3DCompile() )	// resolve it on this thread, before any worker uses it
		return false;

	SYSTEM_INFO info;
	GetSystemInfo( &info );
	int nThreads = clamp( (int)info.dwNumberOfProcessors - 1, 1, 8 );
	for ( int i = 0; i < nThreads; i++ )
	{
		HANDLE hThread = CreateThread( NULL, 0, ShardWorkerThread, NULL, 0, NULL );
		if ( !hThread )
			break;
		// below the game's threads, so background compiles don't take time from a running level
		SetThreadPriority( hThread, THREAD_PRIORITY_BELOW_NORMAL );
		s_Workers.AddToTail( hThread );
	}
	return s_Workers.Count() > 0;
}

// Combos a level never or rarely needs, by name (the generated .inc files share these names)
bool IsNeverUsedCombo( const char *pName )
{
	return !V_stricmp( pName, "LIGHTING_PREVIEW" ) ||	// Hammer only
		!V_stricmp( pName, "STATICLIGHT3" );
}

bool IsRareCombo( const char *pName )
{
	return !V_stricmp( pName, "WRITE_WATER_FOG_TO_DEST_ALPHA" ) ||
		!V_stricmp( pName, "WRITEWATERFOGTODESTALPHA" ) ||
		!V_stricmp( pName, "DOWATERFOG" ) ||
		!V_stricmp( pName, "PIXELFOGTYPE" ) ||
		!V_stricmp( pName, "WRITE_DEPTH_TO_DESTALPHA" ) ||
		!V_stricmp( pName, "CSM_CAUSTICS" ) ||
		!V_stricmp( pName, "MORPHING" );
}

#endif
} // namespace

#ifdef _WIN32
bool ShaderShards::Compile( const char *pShaderName, bool bVertexShader, const ShaderComboSemantics_t *pSemantics,
	int nStaticIndex, int nDynamicIndex, CUtlVector< uint8 > &byteCode, bool bPlainSource )
{
	InitLock();
	EnterCriticalSection( &s_Lock );

	bool bOk = false;
	CompileRequest_t req;
	if ( BuildRequest( req, pShaderName, bVertexShader, pSemantics, nStaticIndex, nDynamicIndex, bPlainSource ) )
	{
		LoadCache();
		for ( ;; )
		{
			if ( s_CompiledCache.Defined( req.m_Key.Get() ) )
			{
				byteCode = s_CompiledCache[req.m_Key.Get()];
				bOk = byteCode.Count() > 0;
				break;
			}

			int nJob = s_Jobs.Find( req.m_Key.Get() );
			if ( nJob != s_Jobs.InvalidIndex() && s_Jobs[nJob]->m_bRunning )
			{
				// a worker has it: wait for it instead of compiling it twice
				SleepConditionVariableCS( &s_DoneCV, &s_Lock, 100 );
				KeepWindowResponsive();
				continue;
			}

			// nobody has started it: compile it right here
			if ( nJob != s_Jobs.InvalidIndex() )
			{
				RemoveJob( s_Jobs[nJob] );
			}
			LeaveCriticalSection( &s_Lock );
			double flStart = Plat_FloatTime();
			CUtlVector< uint8 > code;
			bool bCompiled = RunCompile( req, code );
			DevMsg( "Shader shards: %s combo %d compiled while drawing (%.0f ms)\n", pShaderName, nStaticIndex + nDynamicIndex,
				( Plat_FloatTime() - flStart ) * 1000.0 );
			EnterCriticalSection( &s_Lock );
			StoreResult( req, bCompiled, code );
		}
	}

	LeaveCriticalSection( &s_Lock );
	return bOk;
}

void ShaderShards::Prefetch( const char *pShaderName, bool bVertexShader, const ShaderComboSemantics_t *pSemantics,
	int nStaticIndex, bool bPlainSource, bool bBakedLightingOnly )
{
	static int s_nEnabled = -1;
	if ( s_nEnabled < 0 )
	{
		s_nEnabled = CommandLine()->FindParm( "-noshardprecompile" ) ? 0 : 1;
	}
	if ( !s_nEnabled || !pSemantics )
		return;

	InitLock();
	EnterCriticalSection( &s_Lock );
	if ( StartWorkers() )
	{
		LoadCache();

		int nDynamicCombos = NumDynamicCombos( pSemantics );
		int nQueued = 0, nQueuedLoad = 0;
		for ( int nDynamic = 0; nDynamic < nDynamicCombos && nQueued < MAX_PREFETCH_PER_STATIC_COMBO; nDynamic++ )
		{
			// the dynamic combo values of this index (dynamic combos come first in the mixed radix)
			int nPriority = PRIORITY_LOAD;
			bool bSkip = false;
			bool bStaticLight3 = false;
			int nRemaining = nDynamic;
			for ( int i = 0; i < pSemantics->nDynamicShaderComboArrayCount && !bSkip; i++ )
			{
				const ShaderComboInformation_t &combo = pSemantics->pDynamicShaderComboArray[i];
				int nRange = combo.m_nComboMax - combo.m_nComboMin + 1;
				int nValue = nRemaining % nRange;	// 0 = the combo's minimum
				nRemaining /= nRange;
				if ( bBakedLightingOnly && !V_stricmp( combo.m_pComboName, "STATICLIGHT3" ) )
				{
					bStaticLight3 = nValue + combo.m_nComboMin == 1;
					bSkip = !bStaticLight3;
					continue;
				}
				if ( nValue == 0 )
					continue;
				if ( bBakedLightingOnly )
					bSkip = !bVertexShader || V_stricmp( combo.m_pComboName, "COMPRESSED_VERTS" ) != 0;
				else if ( IsNeverUsedCombo( combo.m_pComboName ) )
					bSkip = true;
				else if ( IsRareCombo( combo.m_pComboName ) )
					nPriority = PRIORITY_BACKGROUND;
			}
			if ( bSkip || ( bBakedLightingOnly && !bStaticLight3 ) )
				continue;
			if ( nPriority == PRIORITY_LOAD && nQueuedLoad >= MAX_LOAD_PREFETCH_PER_STATIC_COMBO )
			{
				nPriority = PRIORITY_BACKGROUND;
			}

			ShardJob_t *pJob = new ShardJob_t;
			if ( !BuildRequest( *pJob, pShaderName, bVertexShader, pSemantics, nStaticIndex, nDynamic, bPlainSource ) ||
				s_CompiledCache.Defined( pJob->m_Key.Get() ) || s_Jobs.Find( pJob->m_Key.Get() ) != s_Jobs.InvalidIndex() )
			{
				delete pJob;
				continue;
			}
			pJob->m_bRunning = false;
			pJob->m_nPriority = nPriority;
			s_Queue[nPriority].AddToTail( pJob );
			s_Jobs.Insert( pJob->m_Key.Get(), pJob );
			s_nPending[nPriority]++;
			nQueued++;
			if ( nPriority == PRIORITY_LOAD )
				nQueuedLoad++;
		}
		if ( nQueued )
		{
			WakeAllConditionVariable( &s_WorkCV );
		}
	}
	LeaveCriticalSection( &s_Lock );
}

void ShaderShards::FinishPending()
{
	if ( !s_bLockInitialized )
		return;

	double flStart = Plat_FloatTime();
	EnterCriticalSection( &s_Lock );
	int nWaitedFor = s_nPending[PRIORITY_LOAD];
	while ( s_nPending[PRIORITY_LOAD] > 0 )
	{
		SleepConditionVariableCS( &s_DoneCV, &s_Lock, 100 );
		KeepWindowResponsive();
	}
	int nCompiled = s_nCompiled;
	int nBackground = s_nPending[PRIORITY_BACKGROUND];
	s_nCompiled = 0;
	LeaveCriticalSection( &s_Lock );

	if ( nCompiled || nWaitedFor || nBackground )
	{
		Msg( "Shader shards: %d combos compiled (waited %.1f s for %d), %d more compiling in the background\n",
			nCompiled, Plat_FloatTime() - flStart, nWaitedFor, nBackground );
	}
}

void ShaderShards::Shutdown()
{
	if ( s_bLockInitialized )
	{
		EnterCriticalSection( &s_Lock );
		s_bQuit = true;
		for ( int p = 0; p < NUM_PRIORITIES; p++ )
		{
			while ( s_Queue[p].Count() )
			{
				RemoveJob( s_Queue[p][0] );
			}
		}
		WakeAllConditionVariable( &s_WorkCV );
		LeaveCriticalSection( &s_Lock );

		// running compiles finish (at most a second or two) before the sources go away
		if ( s_Workers.Count() )
		{
			WaitForMultipleObjects( s_Workers.Count(), s_Workers.Base(), TRUE, INFINITE );
		}
		for ( int i = 0; i < s_Workers.Count(); i++ )
		{
			CloseHandle( s_Workers[i] );
		}
		s_Workers.Purge();
		s_Jobs.RemoveAll();
		s_bQuit = false;
	}
	s_Shards.Purge();
	s_CompiledCache.Purge();
	s_bCacheLoaded = false;
}

#else
bool ShaderShards::Compile( const char *pShaderName, bool bVertexShader, const ShaderComboSemantics_t *pSemantics,
    int nStaticIndex, int nDynamicIndex, CUtlVector< uint8 > &byteCode, bool bPlainSource )
{
    std::lock_guard< std::mutex > lock( s_CacheMutex );
    byteCode.Purge();
    if ( !pSemantics )
        return false;
    CompileRequest_t req;
    if ( !BuildRequest( req, pShaderName, bVertexShader, pSemantics, nStaticIndex, nDynamicIndex, bPlainSource ) )
        return false;
    LoadCache();
    if ( !s_CompiledCache.Defined( req.m_Key.Get() ) )
    {
        Warning( "Shader shards: missing precompiled combo %s. Prepare shadershards.cache on a Windows build host. Runtime HLSL compilation is unavailable on this platform.\n", req.m_Key.Get() );
        return false;
    }
    byteCode = s_CompiledCache[req.m_Key.Get()];
    return byteCode.Count() > 0;
}

void ShaderShards::Prefetch( const char *, bool, const ShaderComboSemantics_t *, int, bool, bool )
{
    std::lock_guard< std::mutex > lock( s_CacheMutex );
    LoadCache();
}

void ShaderShards::FinishPending()
{
    // Cache loading is synchronous on platforms without D3DCompile.
    std::lock_guard< std::mutex > lock( s_CacheMutex );
}

void ShaderShards::Shutdown()
{
    std::lock_guard< std::mutex > lock( s_CacheMutex );
    s_Shards.Purge();
    s_CompiledCache.Purge();
    s_bCacheLoaded = false;
}
#endif
