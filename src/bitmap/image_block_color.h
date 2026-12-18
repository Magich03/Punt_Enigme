#pragma once

namespace Portal2TextureCodec
{
// Alpha is encoded separately. BC2/BC3 always use a four-color palette.
void EncodeColor(const unsigned char rgba[64], unsigned char output[8], bool fourColorOnly);
}
