#include "gles_texture.h"
#include "mathlib/compressed_vector.h"
#include <climits>
#include <cstring>
#include <vector>

namespace portal2_android
{
bool ReadTextureMip(GLuint texture, GLenum target, int level, int width, int height, int depth,
    ImageFormat format, void *pixels, size_t byteCount, std::string &error)
{
    error.clear();
    const bool volume = target == GL_TEXTURE_3D;
    const bool cube = target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z;
    if (!texture || !pixels || (!volume && !cube && target != GL_TEXTURE_2D) ||
        level < 0 || level >= 31 || width <= 0 || height <= 0 || depth <= 0 ||
        (!volume && depth != 1) || (cube && width != height) ||
        static_cast<uint64_t>(width) * height * depth > INT_MAX / 16)
    { error = "Invalid texture readback request"; return false; }
    bool floating = false;
    switch (format)
    {
    case IMAGE_FORMAT_RGBA16161616F: case IMAGE_FORMAT_RGBA32323232F:
    case IMAGE_FORMAT_RGB323232F: case IMAGE_FORMAT_R32F:
    case IMAGE_FORMAT_RG1616F: case IMAGE_FORMAT_RG3232F: floating = true; break;
    case IMAGE_FORMAT_RGBA8888: case IMAGE_FORMAT_RGB888: case IMAGE_FORMAT_BGRA8888:
    case IMAGE_FORMAT_BGRX8888: case IMAGE_FORMAT_ABGR8888: case IMAGE_FORMAT_ARGB8888:
    case IMAGE_FORMAT_BGR888: case IMAGE_FORMAT_RGB565: case IMAGE_FORMAT_BGR565:
    case IMAGE_FORMAT_BGRA4444: case IMAGE_FORMAT_BGRA5551: case IMAGE_FORMAT_BGRX5551:
    case IMAGE_FORMAT_I8: case IMAGE_FORMAT_IA88: case IMAGE_FORMAT_A8: break;
    default: error = "Texture readback format is not implemented"; return false;
    }
    const int required = ImageLoader::GetMemRequired(width,height,depth,format,false);
    if (required <= 0 || byteCount < static_cast<size_t>(required))
    { error = "Texture readback destination is too small"; return false; }
    const size_t layerBytes = static_cast<size_t>(width) * height * (floating ? 16 : 4);
    std::vector<unsigned char> data(layerBytes * depth), converted(required);
    GLint oldFramebuffer, oldBuffer, packValues[4];
    constexpr GLenum packNames[] = {GL_PACK_ALIGNMENT,GL_PACK_ROW_LENGTH,GL_PACK_SKIP_PIXELS,GL_PACK_SKIP_ROWS};
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldFramebuffer);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&oldBuffer);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    for (int i = 0; i < 4; ++i)
    {
        glGetIntegerv(packNames[i],&packValues[i]);
        glPixelStorei(packNames[i],i == 0 ? 1 : 0);
    }
    GLuint framebuffer;
    glGenFramebuffers(1,&framebuffer); glBindFramebuffer(GL_READ_FRAMEBUFFER,framebuffer);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    bool passed = true;
    for (int layer = 0; layer < depth; ++layer)
    {
        if (volume) glFramebufferTextureLayer(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,texture,level,layer);
        else glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,target,texture,level);
        if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        { error = "Texture cannot be attached for readback"; passed = false; break; }
        glReadPixels(0,0,width,height,GL_RGBA,floating ? GL_FLOAT : GL_UNSIGNED_BYTE,data.data() + layerBytes * layer);
        if (glGetError() != GL_NO_ERROR)
        { error = "GLES texture readback failed"; passed = false; break; }
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER,oldFramebuffer); glDeleteFramebuffers(1,&framebuffer);
    for (int i = 0; i < 4; ++i) glPixelStorei(packNames[i],packValues[i]);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,oldBuffer);
    if (!passed) return false;
    const int destinationLayerBytes = required / depth;
    for (int layer = 0; layer < depth; ++layer)
    {
        if (floating)
        {
            const int channels = format == IMAGE_FORMAT_R32F ? 1 :
                (format == IMAGE_FORMAT_RG1616F || format == IMAGE_FORMAT_RG3232F ? 2 :
                (format == IMAGE_FORMAT_RGB323232F ? 3 : 4));
            const bool half = format == IMAGE_FORMAT_RGBA16161616F || format == IMAGE_FORMAT_RG1616F;
            for (int pixel = 0; pixel < width * height; ++pixel)
                for (int channel = 0; channel < channels; ++channel)
                {
                    float value;
                    std::memcpy(&value,data.data() + layerBytes * layer + (pixel*4+channel)*sizeof(float),sizeof(value));
                    unsigned char *destination = converted.data() + destinationLayerBytes * layer +
                        (pixel*channels+channel) * (half ? sizeof(uint16_t) : sizeof(float));
                    if (half)
                    {
                        float16 component; component.SetFloat(value);
                        const uint16_t bits = component.GetBits();
                        std::memcpy(destination,&bits,sizeof(bits));
                    }
                    else std::memcpy(destination,&value,sizeof(value));
                }
            continue;
        }
        if (!ImageLoader::ConvertImageFormat(data.data() + layerBytes * layer,
            floating ? IMAGE_FORMAT_RGBA32323232F : IMAGE_FORMAT_RGBA8888,
            converted.data() + destinationLayerBytes * layer,format,width,height))
        { error = "Texture readback conversion failed"; return false; }
    }
    std::memcpy(pixels,converted.data(),required);
    return true;
}

bool GetTextureFormat(ImageFormat format, bool srgb, TextureFormat &result, std::string &error)
{
    error.clear();
    result = {};
    GLenum internal = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    GLenum layout = GL_RGBA, type = GL_UNSIGNED_BYTE;
    bool convert = false, floating = false, depthFormat = false;
    switch (format)
    {
    case IMAGE_FORMAT_RGBA8888: break;
    case IMAGE_FORMAT_RGB888: internal = srgb ? GL_SRGB8 : GL_RGB8; layout = GL_RGB; break;
    case IMAGE_FORMAT_RGBA16161616F: internal = GL_RGBA16F; type = GL_HALF_FLOAT; floating = true; break;
    case IMAGE_FORMAT_RGBA32323232F: internal = GL_RGBA32F; type = GL_FLOAT; floating = true; break;
    case IMAGE_FORMAT_RGB323232F: internal = GL_RGB32F; layout = GL_RGB; type = GL_FLOAT; floating = true; break;
    case IMAGE_FORMAT_R32F: internal = GL_R32F; layout = GL_RED; type = GL_FLOAT; floating = true; break;
    case IMAGE_FORMAT_RG1616F: internal = GL_RG16F; layout = GL_RG; type = GL_HALF_FLOAT; floating = true; break;
    case IMAGE_FORMAT_RG3232F: internal = GL_RG32F; layout = GL_RG; type = GL_FLOAT; floating = true; break;
    case IMAGE_FORMAT_D16: case IMAGE_FORMAT_D16_SHADOW:
        internal = GL_DEPTH_COMPONENT16; layout = GL_DEPTH_COMPONENT; type = GL_UNSIGNED_SHORT; depthFormat = true; break;
    case IMAGE_FORMAT_D24X8: case IMAGE_FORMAT_D24X8_SHADOW:
        internal = GL_DEPTH_COMPONENT24; layout = GL_DEPTH_COMPONENT; type = GL_UNSIGNED_INT; depthFormat = true; break;
    case IMAGE_FORMAT_D24S8:
        internal = GL_DEPTH24_STENCIL8; layout = GL_DEPTH_STENCIL; type = GL_UNSIGNED_INT_24_8; depthFormat = true; break;
    case IMAGE_FORMAT_BGRA8888: case IMAGE_FORMAT_BGRX8888: case IMAGE_FORMAT_ABGR8888:
    case IMAGE_FORMAT_ARGB8888: case IMAGE_FORMAT_BGR888: case IMAGE_FORMAT_RGB565:
    case IMAGE_FORMAT_BGR565: case IMAGE_FORMAT_BGRA4444: case IMAGE_FORMAT_BGRA5551:
    case IMAGE_FORMAT_BGRX5551: case IMAGE_FORMAT_I8: case IMAGE_FORMAT_IA88: case IMAGE_FORMAT_A8:
    case IMAGE_FORMAT_DXT1: case IMAGE_FORMAT_DXT1_ONEBITALPHA: case IMAGE_FORMAT_DXT3: case IMAGE_FORMAT_DXT5:
        convert = true; break;
    default: error = "Texture format has no GLES upload implementation"; return false;
    }
    if (floating && srgb) { error = "sRGB decoding is not valid for floating-point texture formats"; return false; }
    if (depthFormat && srgb) { error = "sRGB decoding is not valid for depth textures"; return false; }
    result = {internal, layout, type, convert, floating, depthFormat};
    return true;
}

bool UploadTextureMip(GLenum target, int level, int width, int height, int depth,
    ImageFormat format, bool srgb, const void *pixels, size_t byteCount, std::string &error,
    const TextureRegion *region)
{
    error.clear();
    const bool volume = target == GL_TEXTURE_3D;
    const bool cube = target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z;
    if ((!volume && !cube && target != GL_TEXTURE_2D) || level < 0 || width <= 0 || height <= 0 ||
        depth <= 0 || (!volume && depth != 1) || (cube && width != height))
    { error = "Invalid texture target or dimensions"; return false; }
    if (region && (!pixels || region->x < 0 || region->y < 0 || region->z < 0 ||
        region->width <= 0 || region->height <= 0 || region->depth <= 0 ||
        region->x > width || region->width > width - region->x ||
        region->y > height || region->height > height - region->y ||
        region->z > depth || region->depth > depth - region->z))
    { error = "Invalid texture update region"; return false; }
    GLint limit = 0;
    glGetIntegerv(volume ? GL_MAX_3D_TEXTURE_SIZE : (cube ? GL_MAX_CUBE_MAP_TEXTURE_SIZE : GL_MAX_TEXTURE_SIZE), &limit);
    if (level >= 31 || width > (limit >> level) || height > (limit >> level) || (volume && depth > (limit >> level)) ||
        static_cast<uint64_t>(width) * height * depth > INT_MAX / 16)
    { error = "Texture exceeds GLES or upload size limit"; return false; }

    TextureFormat gpuFormat;
    if (!GetTextureFormat(format, srgb, gpuFormat, error)) return false;
    const GLenum internal = gpuFormat.internal, layout = gpuFormat.layout, type = gpuFormat.type;
    const bool convert = gpuFormat.convert, depthFormat = gpuFormat.depth;
    if (depthFormat && pixels && format != IMAGE_FORMAT_D16 && format != IMAGE_FORMAT_D16_SHADOW)
    { error = "Packed depth CPU upload is not implemented"; return false; }
    const int sourceBytes = ImageLoader::GetMemRequired(width, height, depth, format, false);
    if (sourceBytes <= 0 || (pixels && byteCount < static_cast<size_t>(sourceBytes)))
    { error = "Truncated texture data"; return false; }
    std::vector<unsigned char> decoded;
    if (convert && pixels)
    {
        const size_t layerBytes = static_cast<size_t>(width) * height * 4;
        decoded.resize(layerBytes * depth);
        const int sourceLayerBytes = ImageLoader::GetMemRequired(width, height, 1, format, false);
        for (int layer = 0; layer < depth; ++layer)
        {
            if (!ImageLoader::ConvertImageFormat(static_cast<const unsigned char *>(pixels) + layer * sourceLayerBytes,
                format, decoded.data() + layer * layerBytes, IMAGE_FORMAT_RGBA8888, width, height))
            { error = "Texture format conversion failed"; return false; }
        }
        pixels = decoded.data();
    }

    constexpr GLenum unpackNames[] = { GL_UNPACK_ALIGNMENT, GL_UNPACK_ROW_LENGTH, GL_UNPACK_IMAGE_HEIGHT,
        GL_UNPACK_SKIP_PIXELS, GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_IMAGES };
    GLint unpackValues[6], unpackBuffer = 0;
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBuffer);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    for (size_t i = 0; i < 6; ++i)
    {
        glGetIntegerv(unpackNames[i], &unpackValues[i]);
        glPixelStorei(unpackNames[i], i == 0 ? 1 : 0);
    }
    if (region)
    {
        glPixelStorei(GL_UNPACK_ROW_LENGTH,width);
        glPixelStorei(GL_UNPACK_IMAGE_HEIGHT,height);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,region->x);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,region->y);
        glPixelStorei(GL_UNPACK_SKIP_IMAGES,region->z);
        if (volume) glTexSubImage3D(target,level,region->x,region->y,region->z,
            region->width,region->height,region->depth,layout,type,pixels);
        else glTexSubImage2D(target,level,region->x,region->y,region->width,region->height,layout,type,pixels);
    }
    else if (volume) glTexImage3D(target, level, internal, width, height, depth, 0, layout, type, pixels);
    else glTexImage2D(target, level, internal, width, height, 0, layout, type, pixels);
    const GLenum result = glGetError();
    for (size_t i = 0; i < 6; ++i) glPixelStorei(unpackNames[i], unpackValues[i]);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, unpackBuffer);
    if (result != GL_NO_ERROR)
    { error = "GLES texture upload error " + std::to_string(result); return false; }
    return true;
}
}
