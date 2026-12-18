#ifndef STUDIO_EXTRA_H
#define STUDIO_EXTRA_H
#pragma once

#include <stddef.h>
#include <string.h>

enum ExtraVertexAttributeType_t
{
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD0 = 0,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD1,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD2,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD3,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD4,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD5,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD6,
	STUDIO_EXTRA_ATTRIBUTE_TEXCOORD7
};

struct ExtraVertexAttributesHeader_t
{
	int m_count;
	int m_totalbytes;
};

struct ExtraVertexAttributeIndex_t
{
	ExtraVertexAttributeType_t m_type;
	int m_offset;
	int m_bytes;
};

inline bool Studio_ValidateExtraVertexData( const void *pData, size_t nBytes, int nVertices )
{
	if ( !pData || nBytes < sizeof( ExtraVertexAttributesHeader_t ) || nVertices < 0 ) return false;
	const ExtraVertexAttributesHeader_t *pHeader = (const ExtraVertexAttributesHeader_t *)pData;
	if ( pHeader->m_count < 0 || pHeader->m_count > 8 || pHeader->m_totalbytes < 0 || (size_t)pHeader->m_totalbytes > nBytes ) return false;
	const size_t nHeaderSize = sizeof( *pHeader ) + pHeader->m_count * sizeof( ExtraVertexAttributeIndex_t );
	if ( nHeaderSize > (size_t)pHeader->m_totalbytes ) return false;
	const ExtraVertexAttributeIndex_t *pIndex = (const ExtraVertexAttributeIndex_t *)( pHeader + 1 );
	unsigned int usedTypes = 0;
	for ( int i = 0; i < pHeader->m_count; ++i )
	{
		const ExtraVertexAttributeIndex_t &entry = pIndex[i];
		if ( entry.m_type < 0 || entry.m_type > STUDIO_EXTRA_ATTRIBUTE_TEXCOORD7 ||
			entry.m_bytes < 4 || entry.m_bytes > 16 || entry.m_bytes % 4 || entry.m_offset % 4 ||
			entry.m_offset < (int)nHeaderSize || entry.m_offset > pHeader->m_totalbytes ) return false;
		if ( nVertices > ( pHeader->m_totalbytes - entry.m_offset ) / entry.m_bytes ) return false;
		for ( int j = 0; j < i; ++j )
			if ( entry.m_offset < pIndex[j].m_offset + nVertices * pIndex[j].m_bytes &&
				pIndex[j].m_offset < entry.m_offset + nVertices * entry.m_bytes ) return false;
		if ( usedTypes & ( 1u << entry.m_type ) ) return false;
		usedTypes |= 1u << entry.m_type;
	}
	return true;
}

inline int Studio_ExtraVertexDataSize( const void *pData, int nVertices )
{
	const ExtraVertexAttributesHeader_t *pHeader = (const ExtraVertexAttributesHeader_t *)pData;
	const ExtraVertexAttributeIndex_t *pIndex = (const ExtraVertexAttributeIndex_t *)( pHeader + 1 );
	int bytes = sizeof( *pHeader ) + pHeader->m_count * sizeof( *pIndex );
	for ( int i = 0; i < pHeader->m_count; ++i ) bytes += pIndex[i].m_bytes * nVertices;
	return bytes;
}

inline void Studio_InitExtraVertexData( const void *pSource, void *pDestination, int nVertices )
{
	const ExtraVertexAttributesHeader_t *pSrc = (const ExtraVertexAttributesHeader_t *)pSource;
	ExtraVertexAttributesHeader_t *pDst = (ExtraVertexAttributesHeader_t *)pDestination;
	const ExtraVertexAttributeIndex_t *pSrcIndex = (const ExtraVertexAttributeIndex_t *)( pSrc + 1 );
	ExtraVertexAttributeIndex_t *pDstIndex = (ExtraVertexAttributeIndex_t *)( pDst + 1 );
	const int size = Studio_ExtraVertexDataSize( pSource, nVertices );
	memset( pDestination, 0, size );
	pDst->m_count = pSrc->m_count;
	pDst->m_totalbytes = size;
	int offset = sizeof( *pDst ) + pDst->m_count * sizeof( *pDstIndex );
	for ( int i = 0; i < pDst->m_count; ++i )
	{
		pDstIndex[i] = pSrcIndex[i];
		pDstIndex[i].m_offset = offset;
		offset += nVertices * pDstIndex[i].m_bytes;
	}
}

inline void Studio_CopyExtraVertexes( const void *pSource, void *pDestination, int firstSource, int firstDestination, int count )
{
	const ExtraVertexAttributesHeader_t *pSrc = (const ExtraVertexAttributesHeader_t *)pSource;
	const ExtraVertexAttributeIndex_t *pSrcIndex = (const ExtraVertexAttributeIndex_t *)( pSrc + 1 );
	ExtraVertexAttributeIndex_t *pDstIndex = (ExtraVertexAttributeIndex_t *)( (ExtraVertexAttributesHeader_t *)pDestination + 1 );
	for ( int i = 0; i < pSrc->m_count; ++i )
		memcpy( (unsigned char *)pDestination + pDstIndex[i].m_offset + firstDestination * pSrcIndex[i].m_bytes,
			(const unsigned char *)pSource + pSrcIndex[i].m_offset + firstSource * pSrcIndex[i].m_bytes, count * pSrcIndex[i].m_bytes );
}

#endif
