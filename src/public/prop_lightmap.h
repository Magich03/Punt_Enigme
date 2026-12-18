#ifndef PROP_LIGHTMAP_H
#define PROP_LIGHTMAP_H
#pragma once

#include <stddef.h>
#include <string.h>

struct PropLightmapFileHeader_t
{
	unsigned int m_Magic;
	int m_Version;
	int m_ImageFormat;
	int m_MeshCount;
	int m_ModelChecksum;
	int m_Reserved[3];
};

struct PropLightmapMeshHeader_t
{
	unsigned int m_Magic;
	int m_Reserved0;
	int m_DataBytes;
	int m_Width;
	int m_Height;
	int m_Reserved[3];
};

struct PropLightmapMeshView_t
{
	int m_MeshIndex;
	int m_Width;
	int m_Height;
	const unsigned char *m_pSlices;
};

inline bool ReadPropLightmap( const void *pData, size_t nBytes, int checksum,
	PropLightmapMeshView_t *pMeshes, int meshCapacity, int *pMeshCount )
{
	if ( pMeshCount ) *pMeshCount = 0;
	if ( !pData || nBytes < sizeof( PropLightmapFileHeader_t ) || meshCapacity < 0 ) return false;
	PropLightmapFileHeader_t header;
	memcpy( &header, pData, sizeof( header ) );
	if ( header.m_Magic != 0x4d4c504c || header.m_Version != 3 || header.m_ImageFormat != 0 ||
		header.m_ModelChecksum != checksum || header.m_MeshCount < 1 || header.m_MeshCount > meshCapacity || !pMeshes ) return false;
	const unsigned char *bytes = (const unsigned char *)pData;
	size_t offset = sizeof( header );
	for ( int i = 0; i < header.m_MeshCount; ++i )
	{
		if ( nBytes - offset < sizeof( PropLightmapMeshHeader_t ) ) return false;
		PropLightmapMeshHeader_t mesh;
		memcpy( &mesh, bytes + offset, sizeof( mesh ) );
		offset += sizeof( mesh );
		if ( mesh.m_Magic != 0x4853454d ||
			mesh.m_Width < 1 || mesh.m_Height < 4 || mesh.m_Height % 4 || mesh.m_DataBytes < 0 ||
			(size_t)mesh.m_DataBytes > nBytes - offset ) return false;
		if ( (size_t)mesh.m_Width > (size_t)mesh.m_DataBytes / 4 / mesh.m_Height ||
			(size_t)mesh.m_Width * mesh.m_Height * 4 != (size_t)mesh.m_DataBytes ) return false;
		pMeshes[i].m_MeshIndex = i;
		pMeshes[i].m_Width = mesh.m_Width;
		pMeshes[i].m_Height = mesh.m_Height / 4;
		pMeshes[i].m_pSlices = bytes + offset;
		offset += mesh.m_DataBytes;
	}
	if ( pMeshCount ) *pMeshCount = header.m_MeshCount;
	return true;
}

#endif
