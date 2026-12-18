#if defined(ANDROID)
#include "togl/android/glfuncs.h"
#elif defined(LINUX) || defined(_WIN32)
#include "togl/linuxwin/glfuncs.h"
#endif
#if defined(OSX)
#include "togl/osx/glfuncs.h"
#endif

