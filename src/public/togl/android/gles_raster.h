#pragma once
#include "togl/android/gles_types.h"
#include <EGL/egl.h>
#include <cstring>

namespace portal2_android
{
inline PFNGLPOLYGONMODENVPROC PolygonModeFunction()
{
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint i = 0; i < count; ++i)
    {
        const char *name = reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS, i));
        if (name && !std::strcmp(name, "GL_NV_polygon_mode"))
            return reinterpret_cast<PFNGLPOLYGONMODENVPROC>(eglGetProcAddress("glPolygonModeNV"));
    }
    return nullptr;
}

inline bool SupportsPolygonMode(GLenum mode)
{
    return mode == GL_FILL_NV ||
        ((mode == GL_POINT_NV || mode == GL_LINE_NV) && PolygonModeFunction());
}

inline bool SetPolygonMode(GLenum front, GLenum back)
{
    if (front != back) return false;
    if (auto setMode = PolygonModeFunction())
    {
        setMode(GL_FRONT_AND_BACK, front);
        return true;
    }
    // GLES without NV_polygon_mode always rasterizes filled polygons.
    return front == GL_FILL_NV;
}

inline void GetPolygonMode(GLenum *values)
{
    if (PolygonModeFunction())
    {
        GLint mode[2] = {};
        glGetIntegerv(GL_POLYGON_MODE_NV, mode);
        values[0] = mode[0]; values[1] = mode[1];
    }
    else values[0] = values[1] = GL_FILL_NV;
}
}
