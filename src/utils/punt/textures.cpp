// PUNT texture tools, using the same VTF implementation as the renderer.
#include <windows.h>
#include <commdlg.h>
#pragma comment(lib, "comdlg32.lib")
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdio>
#include <memory>
#include <string>
#include "tier0/icommandline.h"
#include "tier1/utlbuffer.h"
#include "bitmap/tgaloader.h"
#include "bitmap/tgawriter.h"
#include "mathlib/mathlib.h"
#include "vtf/vtf.h"

static bool ReadFileBuffer(const char *path, CUtlBuffer &buf)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    if (size > 0) buf.EnsureCapacity(size);
    bool ok = size > 0 && fread(buf.Base(), 1, size, file) == size_t(size);
    fclose(file);
    if (ok) buf.SeekPut(CUtlBuffer::SEEK_HEAD, size);
    return ok;
}

#ifdef PUNT_VTEX
static bool LoadPixels(const char *path, CUtlMemory<unsigned char> &pixels, int &w, int &h)
{
    const char *ext = strrchr(path, '.');
    if (ext && !_stricmp(ext, ".tga"))
    {
        CUtlBuffer src;
        if (!ReadFileBuffer(path,src) || src.TellPut() < 18) return false;
        auto header = static_cast<unsigned char*>(src.Base());
        w = header[12] + 256*header[13];
        h = header[14] + 256*header[15];
        return w && h && w <= 8192 && h <= 8192 &&
            TGALoader::LoadRGBA8888(src, pixels, w, h) && src.IsValid();
    }

    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> convert;
    wchar_t file[MAX_PATH];
    UINT width = 0, height = 0;
    if (!MultiByteToWideChar(CP_ACP,0,path,-1,file,MAX_PATH) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateDecoderFromFilename(file,nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder)) ||
        FAILED(decoder->GetFrame(0,&frame)) || FAILED(frame->GetSize(&width,&height)) ||
        !width || !height || width > 8192 || height > 8192 ||
        FAILED(factory->CreateFormatConverter(&convert)) ||
        FAILED(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
                                    nullptr,0,WICBitmapPaletteTypeCustom))) return false;
    w = width;
    h = height;
    pixels.EnsureCapacity(w*h*4);
    return SUCCEEDED(convert->CopyPixels(nullptr,w*4,w*h*4,pixels.Base()));
}
#endif

static bool Save(const char *path, CUtlBuffer &bytes)
{
    FILE *out = fopen(path,"wb");
    if (!out) { perror(path); return false; }
    bool ok = fwrite(bytes.Base(),1,bytes.TellPut(),out) == size_t(bytes.TellPut());
    return fclose(out) == 0 && ok;
}

static bool Convert(const char *path, CUtlBuffer &result, int flags, const std::string &dest)
{
    std::unique_ptr<IVTFTexture,decltype(&DestroyVTFTexture)> tex(CreateVTFTexture(),DestroyVTFTexture);
    if (!tex) return false;
#ifdef PUNT_VTEX
    CUtlMemory<unsigned char> pixels;
    int w, h;
    if (!LoadPixels(path,pixels,w,h)) return false;
    if ((w & (w-1)) || (h & (h-1)))
    {
        fprintf(stderr,"Both texture dimensions must be powers of two.\n");
        return false;
    }
    if (!tex->Init(w,h,1,IMAGE_FORMAT_RGBA8888,flags,1,(flags & TEXTUREFLAGS_NOMIP) ? 1 : -1))
        return false;
    memcpy(tex->ImageData(0,0,0),pixels.Base(),w*h*4);
    if (!(flags & TEXTUREFLAGS_NOMIP)) tex->GenerateMipmaps();
    tex->ComputeReflectivity();
    tex->ComputeAlphaFlags();
    if (!tex->Serialize(result)) return false;
#else
    CUtlBuffer src;
    if (!ReadFileBuffer(path,src) || !tex->Unserialize(src)) return false;
    for (int level = 0; level < (flags ? tex->MipCount() : 1); ++level)
    {
        int w,h,depth;
        tex->ComputeMipLevelDimensions(level,&w,&h,&depth);
        CUtlBuffer mip;
        CUtlBuffer &out = flags ? mip : result;
        if (!TGAWriter::WriteToBuffer(tex->ImageData(0,0,level),out,w,h,
                                      tex->Format(),IMAGE_FORMAT_BGRA8888) || !out.IsValid()) return false;
        if (flags)
        {
            std::string name = dest.substr(0,dest.find_last_of('.')) + "_mip" + std::to_string(level) + ".tga";
            if (!Save(name.c_str(),out)) return false;
        }
    }
    if (flags) return true;
#endif
    printf("%dx%d, %d mip levels\n",tex->Width(),tex->Height(),tex->MipCount());
    return result.IsValid() && result.TellPut() > 0;
}

int main(int argc, char **argv)
{
    CommandLine()->CreateCmdLine(argc,argv);
    MathLib_Init(2.2f,2.2f,0.0f,2);
    const char *input = nullptr, *output = nullptr;
    int flags = 0;
    bool gui = false;
    for (int i = 1; i < argc; ++i)
    {
        if (!_stricmp(argv[i],"-gui")) gui = true;
        else if (!_stricmp(argv[i],"-i") && i+1 < argc) input = argv[++i];
        else if (!_stricmp(argv[i],"-o") && i+1 < argc) output = argv[++i];
#ifdef PUNT_VTEX
        else if (!_stricmp(argv[i],"-nomip")) flags |= TEXTUREFLAGS_NOMIP;
        else if (!_stricmp(argv[i],"-normal")) flags |= TEXTUREFLAGS_NORMAL;
        else if (!_stricmp(argv[i],"-clamp")) flags |= TEXTUREFLAGS_CLAMPS|TEXTUREFLAGS_CLAMPT;
#else
        else if (!_stricmp(argv[i],"-mip")) flags = 1;
#endif
        else if (*argv[i] == '-' || output) return 2;
        else if (!input) input = argv[i];
        else output = argv[i];
    }
#ifdef PUNT_VTEX
    const char *extension = ".vtf";
    const char *usage = "vtex [-normal] [-nomip] [-clamp] input.tga|png|bmp|jpg [output.vtf]";
#else
    const char *extension = ".tga";
    const char *usage = "vtf2tga [-i] input.vtf [-o output.tga] [-mip]";
#endif
    char from[MAX_PATH] = {}, to[MAX_PATH] = {};
    if (gui)
    {
        OPENFILENAMEA dialog = {};
        dialog.lStructSize = sizeof(dialog);
        dialog.lpstrTitle = "PUNT - Open texture";
#ifdef PUNT_VTEX
        dialog.lpstrFilter = "Source images\0*.png;*.tga;*.bmp;*.jpg;*.jpeg\0";
#else
        dialog.lpstrFilter = "Valve Texture Format\0*.vtf\0";
#endif
        dialog.lpstrFile = from;
        dialog.nMaxFile = MAX_PATH;
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameA(&dialog)) return 0;
        input = from;
        dialog.lpstrTitle = "PUNT - Save converted texture";
        dialog.lpstrFilter = nullptr;
        dialog.lpstrFile = to;
        dialog.lpstrDefExt = extension + 1;
        dialog.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameA(&dialog)) return 0;
        output = to;
    }
    if (!input) { puts(usage); return 2; }
    std::string dest(input);
    size_t dot = dest.find_last_of("./\\");
    if (dot != std::string::npos && dest[dot] == '.') dest.resize(dot);
    dest += extension;
    if (output) dest = output;
    if (!_stricmp(input,dest.c_str())) return 2;
    CUtlBuffer bytes;
    HRESULT com = CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    bool ok = Convert(input,bytes,flags,dest);
    if (SUCCEEDED(com)) CoUninitialize();
    if (!ok) { fprintf(stderr,"Conversion failed: %s\n",input); return 1; }
#ifdef PUNT_VTF2TGA
    if (flags) return 0;
#endif
    return Save(dest.c_str(),bytes) ? 0 : 1;
}
