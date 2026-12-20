//===== Copyright (c) Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#include "tier2/tier2.h"
#include "bsplib.h"
#include "ibsppack.h"
#include "cmdlib.h"
#include "lzma/lzma.h"

#include "filesystem.h"
#include "zip_utils.h"
#include "zip_uncompressed.h"
#include "tier1/checksum_crc.h"
#ifdef _WIN32
#include "winlite.h"
#endif

class CBSPPack : public IBSPPackUpdate
{
public:
	bool BeginUpdate( IFileSystem *fs, const char *path, CUtlBuffer &map );
	bool CommitUpdate( const char *path, CUtlBuffer &map );
	void LoadBSPFile( IFileSystem *pFileSystem, char *filename );
	void WriteBSPFile( char *filename );
	void ClearPackFile( void );
	void AddFileToPack( const char *relativename, const char *fullpath );
	void AddBufferToPack( const char *relativename, void *data, int length, bool bTextMode );
	void SetHDRMode( bool bHDR );
	bool SwapBSPFile( IFileSystem *pFileSystem, const char *filename, const char *swapFilename, bool bSwapOnLoad, VTFConvertFunc_t pVTFConvertFunc, VHVFixupFunc_t pVHVFixupFunc, StudioConvertFunc_t pStudioConvertFunc, CompressFunc_t pCompressFunc, char const *szPlatform );
	bool GetPakFileLump( IFileSystem *pFileSystem, const char *pBSPFilename, void **pPakData, int *pPakSize );
	bool SetPakFileLump( IFileSystem *pFileSystem, const char *pBSPFilename, const char *pNewFilename, void *pPakData, int pakSize );
	bool GetBSPDependants( IFileSystem *pFileSystem, const char *pBSPFilename, CUtlVector< CUtlString > *pList );
	virtual void AddBufferToPackAndLZMACompress( const char *relativename, void *data, int length );
	virtual void RemoveFileFromPack( char const *relativename );
};

void CBSPPack::LoadBSPFile( IFileSystem *pFileSystem, char *filename )
{
	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f );
	
	// This is shady, but the engine is the only client here and we want the same search paths it has.
	g_pFileSystem = g_pFullFileSystem = pFileSystem;
	
	::LoadBSPFile( filename );
}

void CBSPPack::WriteBSPFile( char *filename )
{
	::WriteBSPFile( filename );
}

void CBSPPack::ClearPackFile( void )
{
	::ClearPakFile( GetPakFile() );
}

void CBSPPack::AddFileToPack( const char *relativename, const char *fullpath )
{
	::AddFileToPak( GetPakFile(), relativename, fullpath );
}

void CBSPPack::AddBufferToPack( const char *relativename, void *data, int length, bool bTextMode )
{
	::AddBufferToPak( GetPakFile(), relativename, data, length, bTextMode );
}

void CBSPPack::RemoveFileFromPack( char const *relativename )
{
	::RemoveFileFromPak( GetPakFile(), relativename );
}

void CBSPPack::AddBufferToPackAndLZMACompress( const char *relativename, void *data, int length )
{
	unsigned int compressedSize = 0;
	byte *compressed = LZMA_Compress( (byte *)data, length, &compressedSize );
	if ( compressed )
	{
		::AddBufferToPak( GetPakFile(), relativename, compressed, compressedSize, false );
		free( compressed );
	}
	else
	{
		::AddBufferToPak( GetPakFile(), relativename, data, length, false );
	}
}


void CBSPPack::SetHDRMode( bool bHDR )
{
	::SetHDRMode( bHDR );
}

bool CBSPPack::SwapBSPFile( 
IFileSystem			*pFileSystem, 
const char			*filename, 
const char			*swapFilename, 
bool				bSwapOnLoad, 
VTFConvertFunc_t	pVTFConvertFunc,
VHVFixupFunc_t		pVHVFixupFunc,
StudioConvertFunc_t pStudioConvertFunc,
CompressFunc_t		pCompressFunc,
char const *szPlatform )
{
	// This is shady, but the engine is the only client here and we want the same search paths it has.
	g_pFileSystem = g_pFullFileSystem = pFileSystem;

	return ::SwapBSPFile( filename, swapFilename, bSwapOnLoad, pVTFConvertFunc, pVHVFixupFunc, pStudioConvertFunc, pCompressFunc, szPlatform );
}

bool CBSPPack::GetPakFileLump( IFileSystem *pFileSystem, const char *pBSPFilename, void **pPakData, int *pPakSize )
{
	g_pFileSystem = g_pFullFileSystem = pFileSystem;

	return ::GetPakFileLump( pBSPFilename, pPakData, pPakSize );
}

bool CBSPPack::SetPakFileLump( IFileSystem *pFileSystem, const char *pBSPFilename, const char *pNewFilename, void *pPakData, int pakSize )
{
	g_pFileSystem = g_pFullFileSystem = pFileSystem;

	return ::SetPakFileLump( pBSPFilename, pNewFilename, pPakData, pakSize );
}

bool CBSPPack::GetBSPDependants( IFileSystem *pFileSystem, const char *pBSPFilename, CUtlVector< CUtlString > *pList )
{
	g_pFileSystem = g_pFullFileSystem = pFileSystem;

	return ::GetBSPDependants( pBSPFilename, pList );
}

// Read only the embedded, uncompressed Source ZIP. A full tools-side BSP
// round trip can change absolute game lump offsets and PUNT's two extra lumps.
static bool ImportPak( IZip *zip, unsigned char *data, int length )
{
	if ( !length )
		return true;
	for ( int i = length - (int)sizeof( ZIP_EndOfCentralDirRecord ); i >= 0 && i >= length - 65557; --i )
	{
		const ZIP_EndOfCentralDirRecord &end = *reinterpret_cast<ZIP_EndOfCentralDirRecord *>( data+i );
		if ( end.signature != PKID( 5, 6 ) )
			continue;
		if ( end.numberOfThisDisk || end.numberOfTheDiskWithStartOfCentralDirectory ||
			 end.nCentralDirectoryEntries_Total != end.nCentralDirectoryEntries_ThisDisk ||
			 end.startOfCentralDirOffset > (unsigned)i || end.centralDirectorySize != i - end.startOfCentralDirOffset )
			return false;

		unsigned int pos = end.startOfCentralDirOffset;
		for ( int index = 0; index < end.nCentralDirectoryEntries_Total; ++index )
		{
			if ( i - pos < sizeof( ZIP_FileHeader ) )
				return false;
			const ZIP_FileHeader &entry = *reinterpret_cast<ZIP_FileHeader *>( data+pos );
			pos += sizeof( entry );
			const unsigned int bytes = entry.fileNameLength + entry.extraFieldLength + entry.fileCommentLength;
			const unsigned int local = entry.relativeOffsetOfLocalHeader;
			if ( entry.signature != PKID( 1, 2 ) || entry.compressionMethod || (entry.flags & 1) ||
				 entry.compressedSize != entry.uncompressedSize || !entry.fileNameLength ||
				 entry.fileNameLength >= MAX_PATH || bytes > i - pos ||
				 local > end.startOfCentralDirOffset || end.startOfCentralDirOffset - local < sizeof( ZIP_LocalFileHeader ) )
				return false;
			char name[MAX_PATH];
			memcpy( name, data+pos, entry.fileNameLength );
			name[entry.fileNameLength] = 0;
			pos += bytes;
			const ZIP_LocalFileHeader &header = *reinterpret_cast<ZIP_LocalFileHeader *>( data+local );
			const unsigned int start = local + sizeof( header ) + header.fileNameLength + header.extraFieldLength;
			if ( header.signature != PKID( 3, 4 ) || header.fileNameLength != entry.fileNameLength ||
				 start > end.startOfCentralDirOffset || entry.compressedSize > end.startOfCentralDirOffset - start ||
				 V_strlen( name ) != entry.fileNameLength || V_stricmp( name, PRELOAD_SECTION_NAME ) == 0 ||
				 zip->FileExistsInZip( name ) || CRC32_ProcessSingleBuffer( data+start, entry.compressedSize ) != entry.crc32 )
				return false;
			zip->AddBufferToZip( name, data+start, entry.compressedSize, false );
		}
		return pos == (unsigned)i;
	}
	return false;
}

bool CBSPPack::BeginUpdate( IFileSystem *fs, const char *path, CUtlBuffer &map )
{
	g_pFileSystem = g_pFullFileSystem = fs;
	ClearPackFile();
	if ( !fs->ReadFile( path, NULL, map ) || map.TellPut() < (int)sizeof( BSPHeaderLoaded_t ) )
		return false;
	const BSPHeaderLoaded_t &header = *static_cast<BSPHeaderLoaded_t *>( map.Base() );
	if ( header.ident != IDBSPHEADER || !BSPVersionIsLoadable( header.m_nVersion ) )
		return false;
	const lump_t &pak = header.lumps[LUMP_PAKFILE];
	const int count = BSPHeaderLumpCount( header.m_nVersion );
	const int minOffset = 12 + count * sizeof( lump_t );
	for ( int i = 0; i < count; ++i )
	{
		const lump_t &lump = header.lumps[i];
		if ( !lump.filelen )
			continue;
		if ( lump.filelen < 0 || lump.fileofs < minOffset || lump.fileofs > map.TellPut() - lump.filelen )
			return false;
	}
	if ( !pak.filelen )
		return true;
	for ( int i = 0; i < count; ++i )
	{
		const lump_t &lump = header.lumps[i];
		if ( i != LUMP_PAKFILE && lump.filelen && lump.fileofs < pak.fileofs + pak.filelen &&
			 lump.fileofs + lump.filelen > pak.fileofs )
			return false;
	}
	return ImportPak( GetPakFile(), static_cast<unsigned char *>( map.Base() ) + pak.fileofs, pak.filelen );
}

bool CBSPPack::CommitUpdate( const char *path, CUtlBuffer &map )
{
	CUtlBuffer zip;
	GetPakFile()->SaveToBuffer( zip );
	if ( !zip.IsValid() || zip.TellPut() < (int)sizeof( ZIP_EndOfCentralDirRecord ) )
		return false;
	lump_t &pak = static_cast<BSPHeaderLoaded_t *>( map.Base() )->lumps[LUMP_PAKFILE];
	int offset = map.TellPut();
	const bool last = pak.filelen && pak.fileofs + pak.filelen == offset;
	if ( last )
		offset = pak.fileofs;
	else if ( pak.filelen )
	{
		memset( static_cast<unsigned char *>( map.Base() ) + pak.fileofs, 0, pak.filelen );
		if ( zip.TellPut() <= pak.filelen )
			offset = pak.fileofs;
	}
	if ( offset > INT_MAX - zip.TellPut() - 4 )
		return false;
	if ( offset == map.TellPut() )
		offset = AlignValue( offset, 4 );
	pak.fileofs = offset;
	pak.filelen = zip.TellPut();
	const int total = last ? offset + zip.TellPut() : MAX( offset + zip.TellPut(), map.TellPut() );
	map.EnsureCapacity( total + 1 );
	if ( offset > map.TellPut() )
		memset( (unsigned char *)map.Base() + map.TellPut(), 0, offset - map.TellPut() );
	memcpy( (unsigned char *)map.Base() + offset, zip.Base(), zip.TellPut() );

	char temp[MAX_PATH];
	if ( V_strlen( path ) + 12 >= sizeof( temp ) )
		return false;
	V_snprintf( temp, sizeof( temp ), "%s.cubemap.tmp", path );
	if ( g_pFileSystem->FileExists( temp ) )
		return false;
	FileHandle_t file = g_pFileSystem->Open( temp, "wb" );
	if ( file == FILESYSTEM_INVALID_HANDLE )
		return false;
	bool ok = g_pFileSystem->Write( map.Base(), total, file ) == total;
	g_pFileSystem->Close( file );
#ifdef _WIN32
	if ( ok && MoveFileExA( temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
		return true;
#else
	if ( ok && rename( temp, path ) == 0 )
		return true;
#endif
	g_pFullFileSystem->RemoveFile( temp );
	return false;
}

static CBSPPack s_BSPPack;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CBSPPack, IBSPPack, IBSPPACK_VERSION_STRING, s_BSPPack );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CBSPPack, IBSPPackUpdate, IBSPPACK_UPDATE_VERSION, s_BSPPack );
