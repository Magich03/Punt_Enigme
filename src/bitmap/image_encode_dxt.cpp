#include <cmath>
#include "bitmap/imageformat.h"
#include "image_block_color.h"
#include "image_block_alpha.h"
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace ImageLoader
{
bool EncodeDXT(const unsigned char *source, unsigned char *destination,
    ImageFormat sourceFormat, ImageFormat format, int width, int height)
{
    if (sourceFormat != IMAGE_FORMAT_RGB888 && sourceFormat != IMAGE_FORMAT_RGBA8888 && sourceFormat != IMAGE_FORMAT_BGRA8888 && sourceFormat != IMAGE_FORMAT_BGRX8888)
        return false;
    if (format != IMAGE_FORMAT_DXT1 && format != IMAGE_FORMAT_DXT3 && format != IMAGE_FORMAT_DXT5)
        return false;
    // Tiny power-of-two mips tile their valid pixels through the block. Other
    // partial edges still need characterization against the legacy size API.
    if (!source || !destination || width <= 0 || height <= 0 ||
        (width != 1 && width != 2 && width % 4) || (height != 1 && height != 2 && height % 4))
        return false;
    const std::size_t pixels = std::size_t(width) * std::size_t(height);
    if (pixels / std::size_t(width) != std::size_t(height) || pixels > std::size_t(std::numeric_limits<int>::max()) / 4)
        return false;
    const unsigned pixelBytes = sourceFormat == IMAGE_FORMAT_RGB888 ? 3 : 4;
    const unsigned blockBytes = format == IMAGE_FORMAT_DXT1 ? 8 : 16;
    const unsigned blocksWide = width < 4 ? 1 : width / 4;
    const unsigned blocksHigh = height < 4 ? 1 : height / 4;
    try
    {
        // Commit only after successful encoding; source and destination may overlap.
        std::vector<unsigned char> encoded(std::size_t(blocksWide) * blocksHigh * blockBytes);
        for (int y = 0; y < height; y += 4)
        {
            for (int x = 0; x < width; x += 4)
            {
                unsigned char rgba[64], alpha[16];
                for (unsigned row = 0; row < 4; ++row) for (unsigned column = 0; column < 4; ++column)
                {
                    const unsigned sy = (y + row) % height, sx = (x + column) % width;
                    const unsigned char *pixel = source + (std::size_t(sy) * width + sx) * pixelBytes;
                    unsigned char *out = rgba + (row * 4 + column) * 4;
                    out[0] = pixel[(sourceFormat == IMAGE_FORMAT_RGBA8888 || sourceFormat == IMAGE_FORMAT_RGB888) ? 0 : 2];
                    out[1] = pixel[1];
                    out[2] = pixel[(sourceFormat == IMAGE_FORMAT_RGBA8888 || sourceFormat == IMAGE_FORMAT_RGB888) ? 2 : 0];
                    out[3] = (sourceFormat == IMAGE_FORMAT_BGRX8888 || sourceFormat == IMAGE_FORMAT_RGB888) ? 255 : pixel[3];
                }
                for (unsigned i = 0; i < 16; ++i) alpha[i] = rgba[i * 4 + 3];
                unsigned char *block = encoded.data() + ((std::size_t(y) / 4) * blocksWide + x / 4) * blockBytes;
                if (format == IMAGE_FORMAT_DXT3) Portal2TextureCodec::EncodeDXT3Alpha(alpha, block);
                if (format == IMAGE_FORMAT_DXT5) Portal2TextureCodec::EncodeDXT5Alpha(alpha, block);
                Portal2TextureCodec::EncodeColor(rgba, block + (blockBytes == 16 ? 8 : 0), blockBytes == 16);
            }
        }
        std::memcpy(destination, encoded.data(), encoded.size());
        return true;
    }
    catch (const std::bad_alloc &) { return false; }
}
}
