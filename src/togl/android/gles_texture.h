#pragma once
#include <GLES3/gl3.h>
#include "bitmap/imageformat.h"
#include <cstddef>
#include <string>

namespace portal2_android
{
struct TextureFormat
{
    GLenum internal, layout, type;
    bool convert, floating, depth;
};
bool GetTextureFormat(ImageFormat format, bool srgb, TextureFormat &result, std::string &error);
struct TextureRegion { int x, y, z, width, height, depth; };
// Uploads one tightly packed mip of the currently bound texture. Cube targets are individual faces.
// For updates, pixels still addresses the full mip; only region is copied to existing GPU storage.
bool UploadTextureMip(GLenum target, int level, int width, int height, int depth,
    ImageFormat format, bool srgb, const void *pixels, size_t byteCount, std::string &error,
    const TextureRegion *region = nullptr);
bool ReadTextureMip(GLuint texture, GLenum target, int level, int width, int height, int depth,
    ImageFormat format, void *pixels, size_t byteCount, std::string &error);
}
