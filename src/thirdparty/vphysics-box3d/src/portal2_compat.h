// portal2-engine: force-included (/FI) into every vphysics_box3d C++ file.
//
// Portal 2's tier0/platform.h defines INT64_MAX as (((int64)~0) >> 1), which is -1 (arithmetic
// shift of a negative value). <ratio>/<chrono> (pulled in by <mutex>/<thread>) then fail with
// "integer arithmetic overflow". Load platform.h once here and put the correct value back.
#pragma once

#include "tier0/platform.h"

#undef INT64_MAX
#define INT64_MAX 0x7fffffffffffffffi64
