#include "gles_entrypoints.h"
#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <cstring>
#include "tier0/dbg.h"

namespace portal2_android
{
bool HasExtension(const char *name)
{
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint i = 0; i < count; ++i)
    {
        const char *entry = reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS,i));
        if (entry && !std::strcmp(entry,name)) return true;
    }
    return false;
}
bool HasFunctionality(const char *name)
{
    // These desktop capability groups have equivalent GLES 3.0 implementations.
    const char *core[] = {"GL_ARB_sync", "GL_ARB_framebuffer_object",
        "GL_EXT_framebuffer_object", "GL_EXT_framebuffer_blit", "GL_EXT_framebuffer_multisample",
        "GL_ARB_map_buffer_range", "GL_ARB_vertex_buffer_object"};
    for (const char *entry : core) if (!std::strcmp(name,entry)) return true;
    if (!std::strcmp(name,"GL_EXT_draw_buffers2"))
    {
        GLint major = 0, minor = 0;
        glGetIntegerv(GL_MAJOR_VERSION,&major); glGetIntegerv(GL_MINOR_VERSION,&minor);
        return major > 3 || (major == 3 && minor >= 2);
    }
    // Only advertise extension groups implemented by the GLES path.
    return !std::strcmp(name,"GL_EXT_texture_sRGB_decode") && HasExtension(name);
}
static void ClearDepth(double value) { glClearDepthf(static_cast<float>(value)); }
static void DepthRange(double nearValue, double farValue)
{ glDepthRangef(static_cast<float>(nearValue),static_cast<float>(farValue)); }
static void DrawBuffer(GLenum value) { glDrawBuffers(1,&value); }
static void FramebufferTexture3D(GLenum target, GLenum attachment, GLenum textureTarget,
    GLuint texture, GLint level, GLint layer)
{
    if (textureTarget != GL_TEXTURE_3D) Error("GLES FramebufferTexture3D: invalid texture target\n");
    glFramebufferTextureLayer(target,attachment,texture,level,layer);
}
static void GetDoublev(GLenum name, double *values)
{
    // TOGL uses double-valued state only for the depth range and clear value.
    if (name != GL_DEPTH_RANGE && name != GL_DEPTH_CLEAR_VALUE)
        Error("GLES GetDoublev: unsupported state 0x%x\n",name);
    GLfloat result[2] = {};
    glGetFloatv(name,result);
    values[0] = result[0];
    if (name == GL_DEPTH_RANGE) values[1] = result[1];
}
void *GetProcAddress(const char *name, bool &okay, bool required, void *fallback)
{
    if (!std::strcmp(name,"glClearDepth")) return reinterpret_cast<void *>(&ClearDepth);
    if (!std::strcmp(name,"glDepthRange")) return reinterpret_cast<void *>(&DepthRange);
    if (!std::strcmp(name,"glDrawBuffer")) return reinterpret_cast<void *>(&DrawBuffer);
    if (!std::strcmp(name,"glGetDoublev")) return reinterpret_cast<void *>(&GetDoublev);
    if (!std::strcmp(name,"glFramebufferTexture3D")) return reinterpret_cast<void *>(&FramebufferTexture3D);
    if (!std::strcmp(name,"glFramebufferTexture3DEXT")) return reinterpret_cast<void *>(&FramebufferTexture3D);
    if (!std::strcmp(name,"glBeginQueryARB")) name = "glBeginQuery";
    if (!std::strcmp(name,"glBindAttribLocationARB")) name = "glBindAttribLocation";
    if (!std::strcmp(name,"glBindBufferARB")) name = "glBindBuffer";
    if (!std::strcmp(name,"glBindFramebufferEXT")) name = "glBindFramebuffer";
    if (!std::strcmp(name,"glBindRenderbufferEXT")) name = "glBindRenderbuffer";
    if (!std::strcmp(name,"glBlitFramebufferEXT")) name = "glBlitFramebuffer";
    if (!std::strcmp(name,"glBufferDataARB")) name = "glBufferData";
    if (!std::strcmp(name,"glCheckFramebufferStatusEXT")) name = "glCheckFramebufferStatus";
    if (!std::strcmp(name,"glCompileShaderARB")) name = "glCompileShader";
    if (!std::strcmp(name,"glDeleteBuffersARB")) name = "glDeleteBuffers";
    if (!std::strcmp(name,"glDeleteFramebuffersEXT")) name = "glDeleteFramebuffers";
    if (!std::strcmp(name,"glDeleteQueriesARB")) name = "glDeleteQueries";
    if (!std::strcmp(name,"glDeleteRenderbuffersEXT")) name = "glDeleteRenderbuffers";
    if (!std::strcmp(name,"glEndQueryARB")) name = "glEndQuery";
    if (!std::strcmp(name,"glFramebufferRenderbufferEXT")) name = "glFramebufferRenderbuffer";
    if (!std::strcmp(name,"glFramebufferTexture2DEXT")) name = "glFramebufferTexture2D";
    if (!std::strcmp(name,"glGenBuffersARB")) name = "glGenBuffers";
    if (!std::strcmp(name,"glGenFramebuffersEXT")) name = "glGenFramebuffers";
    if (!std::strcmp(name,"glGenQueriesARB")) name = "glGenQueries";
    if (!std::strcmp(name,"glGenRenderbuffersEXT")) name = "glGenRenderbuffers";
    if (!std::strcmp(name,"glGetProgramivARB")) name = "glGetProgramiv";
    if (!std::strcmp(name,"glGetQueryObjectuivARB")) name = "glGetQueryObjectuiv";
    if (!std::strcmp(name,"glGetUniformLocationARB")) name = "glGetUniformLocation";
    if (!std::strcmp(name,"glLinkProgramARB")) name = "glLinkProgram";
    if (!std::strcmp(name,"glRenderbufferStorageMultisampleEXT")) name = "glRenderbufferStorageMultisample";
    if (!std::strcmp(name,"glShaderSourceARB")) name = "glShaderSource";
    if (!std::strcmp(name,"glUniform1iARB")) name = "glUniform1i";
    if (!std::strcmp(name,"glDrawRangeElementsBaseVertex"))
    {
        GLint major = 0, minor = 0;
        glGetIntegerv(GL_MAJOR_VERSION,&major); glGetIntegerv(GL_MINOR_VERSION,&minor);
        if (major < 3 || (major == 3 && minor < 2))
        {
            if (HasExtension("GL_OES_draw_elements_base_vertex")) name = "glDrawRangeElementsBaseVertexOES";
            else if (HasExtension("GL_EXT_draw_elements_base_vertex")) name = "glDrawRangeElementsBaseVertexEXT";
            else { okay = false; return nullptr; }
        }
    }
    if (!std::strcmp(name,"glColorMaskIndexedEXT")) name = "glColorMaski";
    if (!std::strcmp(name,"glEnableIndexedEXT")) name = "glEnablei";
    if (!std::strcmp(name,"glDisableIndexedEXT")) name = "glDisablei";
    if (!std::strcmp(name,"glGetBooleanIndexedvEXT")) name = "glGetBooleani_v";
    void *result = reinterpret_cast<void *>(eglGetProcAddress(name));
    if (!result) result = fallback;
    okay = okay && result != nullptr;
    return result;
}
}
