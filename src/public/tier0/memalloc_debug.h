#pragma once

#include "tier0/platform.h"
#include "tier0/mem.h"

#if defined(_WIN32) && defined(_DEBUG) && _MSC_VER >= 1900
MEM_INTERFACE int *MemAlloc_GetDebugFlagAddress();
#endif
