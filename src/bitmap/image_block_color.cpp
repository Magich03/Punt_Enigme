// Portal 2 texture color blocks. See third_party/icbc/LICENSE for ICBC terms.
#include "image_block_color.h"
#include <mutex>
#include <cstdint>
#include <cmath>

#define ICBC_IMPLEMENTATION
#define ICBC_SIMD 0
#include "../third_party/icbc/icbc.h"

namespace
{
// Score the bytes the decoder will see, including endpoint quantization and
// integer palette interpolation. This does not read any reference output.
static double ScoreBlock(const std::uint32_t *input, unsigned a, unsigned b, unsigned char *output, bool fourColorOnly)
{
    // Canonical descending endpoints also keep the SDK's historical decoder
    // on its four-color path when decoding BC2/BC3 color data.
    if(fourColorOnly && a<b){const unsigned temporary=a;a=b;b=temporary;}
    int palette[4][3]={};
    const unsigned endpoints[]={a,b};
    for(int i=0;i<2;++i){unsigned v=endpoints[i];int r=(v>>11)&31,g=(v>>5)&63,blue=v&31;
        palette[i][0]=(r<<3)|(r>>2);palette[i][1]=(g<<2)|(g>>4);palette[i][2]=(blue<<3)|(blue>>2);}
    int points=fourColorOnly || a>b ? 4:3;
    for(int c=0;c<3;++c){palette[2][c]=points==4?(2*palette[0][c]+palette[1][c])/3:(palette[0][c]+palette[1][c])/2;
        palette[3][c]=(palette[0][c]+2*palette[1][c])/3;}
    const double weights[]={0.3086000084877014,0.6093999743461609,0.0820000022649765};
    double total=0;std::uint32_t bits=0;
    for(int pixel=0;pixel<16;++pixel){double best=1e100;int index=0;
        for(int j=0;j<points;++j){double error=0;for(int c=0;c<3;++c){int d=int((input[pixel]>>(16-8*c))&255)-palette[j][c];error+=weights[c]*d*d;}
            if(error<best){best=error;index=j;}}
        total+=best;bits|=std::uint32_t(index)<<(2*pixel);}
    output[0]=static_cast<unsigned char>(a);output[1]=static_cast<unsigned char>(a>>8);
    output[2]=static_cast<unsigned char>(b);output[3]=static_cast<unsigned char>(b>>8);
    for(int i=0;i<4;++i)output[4+i]=static_cast<unsigned char>(bits>>(8*i));
    return total;
}
static bool EncodeBlock(const std::uint32_t *input,unsigned char *output, bool fourColorOnly)
{
    float pixels[64], weights[16];
    // ICBC scales residual vectors by these values before squaring.
    const float metric[3]={std::sqrt(0.3086000084877014f),std::sqrt(0.6093999743461609f),std::sqrt(0.0820000022649765f)};
    for(int i=0;i<16;++i){pixels[4*i]=((input[i]>>16)&255)/255.0f;pixels[4*i+1]=((input[i]>>8)&255)/255.0f;pixels[4*i+2]=(input[i]&255)/255.0f;pixels[4*i+3]=1.0f;weights[i]=1.0f;}
    double best=1e100;
    for(int quality=0;quality<=9;++quality)for(int mode=0;mode<(fourColorOnly?1:2);++mode){
        unsigned char candidate[8],packed[8];
        icbc::compress_bc1(static_cast<icbc::Quality>(quality),pixels,weights,metric,mode!=0,false,candidate);
        unsigned a=candidate[0]|(unsigned(candidate[1])<<8),b=candidate[2]|(unsigned(candidate[3])<<8);
        double error=ScoreBlock(input,a,b,packed,fourColorOnly);
        if(error<best){best=error;for(int i=0;i<8;++i)output[i]=packed[i];}
    }
    // Refine quantized endpoints against the actual integer BC1 palette.
    // This uses input pixels only; the legacy output is never consulted.
    bool improved=true;
    while(improved){
        improved=false;
        unsigned endpoints[2]={unsigned(output[0])|(unsigned(output[1])<<8),unsigned(output[2])|(unsigned(output[3])<<8)};
        unsigned char chosen[8];
        for(int endpoint=0;endpoint<2;++endpoint)for(int channel=0;channel<3;++channel)for(int direction=-1;direction<=1;direction+=2){
            const int shifts[3]={11,5,0},limits[3]={31,63,31};int shift=shifts[channel];
            int value=int((endpoints[endpoint]>>shift)&limits[channel])+direction;
            if(value<0||value>limits[channel])continue;
            unsigned trial[2]={endpoints[0],endpoints[1]};
            trial[endpoint]=(trial[endpoint]&~(unsigned(limits[channel])<<shift))|(unsigned(value)<<shift);
            unsigned char packed[8];double error=ScoreBlock(input,trial[0],trial[1],packed,fourColorOnly);
            if(error<best){best=error;improved=true;for(int i=0;i<8;++i)chosen[i]=packed[i];}
        }
        if(improved)for(int i=0;i<8;++i)output[i]=chosen[i];
    }
    return true;
}

} // namespace

void Portal2TextureCodec::EncodeColor(const unsigned char rgba[64], unsigned char output[8], bool fourColorOnly)
{
    static std::once_flag initialized;
    std::call_once(initialized, [] { icbc::init(icbc::Decoder_D3D10); });
    std::uint32_t input[16];
    for (unsigned i=0;i<16;++i)
        input[i]=(std::uint32_t(rgba[4*i])<<16)|(std::uint32_t(rgba[4*i+1])<<8)|rgba[4*i+2];
    bool greenOnly=fourColorOnly;
    for (unsigned i=0;i<16;++i)greenOnly=greenOnly && rgba[4*i]==0 && rgba[4*i+2]==0;
    if (greenOnly)
    {
        // A DXT5-GA color block has only a six-bit green axis. Searching its
        // endpoint grid minimizes the actual decoded normal-component error.
        double best=1e100;
        for(unsigned a=0;a<64 && best>0;++a)for(unsigned b=0;b<64 && best>0;++b)
        {
            unsigned char packed[8];const double error=ScoreBlock(input,a<<5,b<<5,packed,true);
            if(error<best){best=error;for(unsigned i=0;i<8;++i)output[i]=packed[i];}
        }
        return;
    }
    EncodeBlock(input,output,fourColorOnly);
}
