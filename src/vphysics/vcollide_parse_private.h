//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef VCOLLIDE_PARSE_PRIVATE_H
#define VCOLLIDE_PARSE_PRIVATE_H
#ifdef _WIN32
#pragma once
#endif

#include "vcollide_parse.h"

#define MAX_KEYVALUE	1024

class IVPhysicsKeyParser;
class CPackedPhysicsDescription;

const char			*ParseKeyvalue( const char *pBuffer, char *key, char *value );
IVPhysicsKeyParser	*CreateVPhysicsKeyParser( const char *pKeyData, bool bIsPacked );
void				DestroyVPhysicsKeyParser( IVPhysicsKeyParser * );
const char			*PackVCollideText( const char *pTextIn, int textSize, int *pSizeOut );

#endif // VCOLLIDE_PARSE_PRIVATE_H
