#include "image_block_alpha.h"
#include <cstdint>
#include <cstring>
#include <limits>

namespace
{
void AlphaPalette(unsigned a, unsigned b, unsigned palette[8])
{
    palette[0] = a;
    palette[1] = b;
    if (a > b)
    {
        for (unsigned i = 2; i < 8; ++i)
            palette[i] = ((8 - i) * a + (i - 1) * b) / 7;
    }
    else
    {
        for (unsigned i = 2; i < 6; ++i)
            palette[i] = ((6 - i) * a + (i - 1) * b) / 5;
        palette[6] = 0;
        palette[7] = 255;
    }
}

unsigned Nearest(unsigned value, const unsigned palette[8], unsigned &index)
{
    unsigned best = std::numeric_limits<unsigned>::max();
    for (unsigned i = 0; i < 8; ++i)
    {
        const int delta = static_cast<int>(value) - static_cast<int>(palette[i]);
        const unsigned error = static_cast<unsigned>(delta * delta);
        if (error < best) { best = error; index = i; }
    }
    return best;
}
}

void Portal2TextureCodec::EncodeDXT3Alpha(const unsigned char samples[16], unsigned char output[8])
{
    unsigned char encoded[8];
    for (unsigned i = 0; i < 8; ++i)
    {
        // Nearest of the sixteen uniformly spaced decoded alpha values.
        const unsigned low = (unsigned(samples[2 * i]) + 8) / 17;
        const unsigned high = (unsigned(samples[2 * i + 1]) + 8) / 17;
        encoded[i] = static_cast<unsigned char>(low | (high << 4));
    }
    std::memcpy(output, encoded, sizeof(encoded));
}

void Portal2TextureCodec::EncodeDXT5Alpha(const unsigned char samples[16], unsigned char output[8])
{
    unsigned values[16], counts[16], unique = 0;
    for (unsigned i = 0; i < 16; ++i)
    {
        unsigned j = 0;
        for (; j < unique && values[j] != samples[i]; ++j) {}
        if (j == unique) { values[unique] = samples[i]; counts[unique++] = 0; }
        ++counts[j];
    }

    unsigned best = std::numeric_limits<unsigned>::max(), bestA = 0, bestB = 0;
    // Exhaustive endpoint search minimizes integer-decoded squared alpha error.
    // Repeated samples are counted once; a partial error cannot improve once it
    // reaches the incumbent. This is an offline texture encoder, not frame work.
    for (unsigned a = 0; a < 256 && best; ++a)
    {
        for (unsigned b = 0; b < 256 && best; ++b)
        {
            unsigned palette[8]; AlphaPalette(a, b, palette);
            unsigned error = 0, ignored = 0;
            for (unsigned i = 0; i < unique && error < best; ++i)
                error += counts[i] * Nearest(values[i], palette, ignored);
            if (error < best) { best = error; bestA = a; bestB = b; }
        }
    }

    unsigned palette[8]; AlphaPalette(bestA, bestB, palette);
    std::uint64_t indices = 0;
    for (unsigned i = 0; i < 16; ++i)
    {
        unsigned index = 0; Nearest(samples[i], palette, index);
        indices |= std::uint64_t(index) << (3 * i);
    }
    unsigned char encoded[8] = { static_cast<unsigned char>(bestA), static_cast<unsigned char>(bestB) };
    for (unsigned i = 0; i < 6; ++i)
        encoded[i + 2] = static_cast<unsigned char>(indices >> (8 * i));
    std::memcpy(output, encoded, sizeof(encoded));
}
