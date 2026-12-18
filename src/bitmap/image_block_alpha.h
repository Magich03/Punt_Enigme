#pragma once

// Internal, platform-independent block encoding. Arrays contain sixteen alpha
// samples and eight output bytes respectively; no engine ABI is exposed here.
namespace Portal2TextureCodec
{
void EncodeDXT3Alpha(const unsigned char samples[16], unsigned char output[8]);
void EncodeDXT5Alpha(const unsigned char samples[16], unsigned char output[8]);
}
