#pragma once

// Relative to the game root for engine modules and to each mod for game modules.
#if defined( _WIN64 )
#define PUNT_BIN_DIR "bin\\x64"
#else
#define PUNT_BIN_DIR "bin"
#endif
