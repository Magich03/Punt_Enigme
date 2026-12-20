// PUNT texture tools, using the same VTF implementation as the renderer.
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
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
#ifdef PUNT_VTEX
#include "bitmap/bitmap.h"
#include "bitmap/psd.h"
#endif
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
static bool ValidatePSD(CUtlBuffer &data, int &w, int &h)
{
    const size_t size = data.TellPut();
    if (size < 40 || !IsPSDFile(data)) return false;
    const unsigned char *p = static_cast<const unsigned char *>(data.Base());
    auto word = [p](size_t pos) -> unsigned { return p[pos] * 256u + p[pos+1]; };
    auto dword = [word](size_t pos) -> unsigned { return (word(pos) << 16) | word(pos+2); };
    unsigned channels = word(12), mode = word(24);
    if (mode == 3 ? (channels != 3 && channels != 4) :
        (mode != 1 || (channels != 1 && channels != 2))) return false;
    if (!dword(14) || dword(14) > 8192 || !dword(18) || dword(18) > 8192) return false;
    h = dword(14);
    w = dword(18);
    if (dword(26) != 0) return false;
    size_t pos = 30;
    for (int section = 0; section < 2; ++section)
    {
        if (size-pos < 4 || dword(pos) > size-pos-4) return false;
        pos += 4 + dword(pos);
    }
    if (size-pos < 2) return false;
    unsigned compression = word(pos);
    pos += 2;
    size_t rows = channels * h;
    if (!compression) return size-pos >= rows*w;
    if (compression != 1 || size-pos < rows*2) return false;
    size_t lengths = pos;
    pos += rows*2;
    for (size_t y = 0; y < rows; ++y)
    {
        size_t bytes = word(lengths + 2*y);
        if (bytes > size-pos) return false;
        const size_t end = pos + bytes;
        int remaining = w;
        while (pos < end)
        {
            unsigned tag = p[pos++];
            if (tag == 128) return false;
            int count = tag < 128 ? tag+1 : 257-tag;
            if (count > remaining) return false;
            remaining -= count;
            pos += tag < 128 ? count : 1;
        }
        if (pos != end || remaining) return false;
    }
    return true;
}

static bool LoadPixels(const char *path, CUtlMemory<unsigned char> &pixels, int &w, int &h)
{
    const char *ext = strrchr(path, '.');
    if (ext && !_stricmp(ext, ".psd"))
    {
        CUtlBuffer src;
        Bitmap_t image;
        if (!ReadFileBuffer(path,src) || !ValidatePSD(src,w,h) ||
            !PSDReadFileRGBA8888(src,image) || !src.IsValid() ||
            !image.GetBits() || image.Width() != w || image.Height() != h) return false;
        pixels.EnsureCapacity(w*h*4);
        memcpy(pixels.Base(),image.GetBits(),w*h*4);
        return true;
    }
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

static std::string FullPath(const std::string &path)
{
    char full[MAX_PATH];
    DWORD length = GetFullPathNameA(path.c_str(), MAX_PATH, full, nullptr);
    if (!length || length >= MAX_PATH) return {};
    for (char *p = full; *p; ++p) if (*p == '\\') *p = '/';
    return full;
}

static bool Convert(const char *path, CUtlBuffer &result, int flags, const std::string &dest, bool quiet,
                    ImageFormat format = IMAGE_FORMAT_UNKNOWN)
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
    bool alpha = false;
    for (int i = 3; i < w*h*4 && !alpha; i += 4) alpha = pixels[i] != 255;
    if (format == IMAGE_FORMAT_UNKNOWN) format = alpha ? IMAGE_FORMAT_DXT5 : IMAGE_FORMAT_DXT1;
    if (format == IMAGE_FORMAT_DXT1 && alpha)
    {
        fprintf(stderr,"DXT1 would discard transparency. Use -dxt5 or -nocompress.\n");
        return false;
    }
    if (format != IMAGE_FORMAT_RGBA8888)
    {
        decltype(tex) compressed(CreateVTFTexture(),DestroyVTFTexture);
        int textureFlags = tex->Flags();
        if (alpha && !(textureFlags & (TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA)))
            textureFlags |= TEXTUREFLAGS_EIGHTBITALPHA;
        if (!compressed || !compressed->Init(w,h,1,format,textureFlags,1,tex->MipCount())) return false;
        compressed->SetReflectivity(tex->Reflectivity());
        for (int level = 0; level < tex->MipCount(); ++level)
        {
            int width, height, depth;
            tex->ComputeMipLevelDimensions(level,&width,&height,&depth);
            if (!ImageLoader::ConvertImageFormat(tex->ImageData(0,0,level),tex->Format(),
                compressed->ImageData(0,0,level),format,width,height)) return false;
        }
        tex.swap(compressed);
    }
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
    if (!quiet) printf("%dx%d, %d mip levels\n",tex->Width(),tex->Height(),tex->MipCount());
    return result.IsValid() && result.TellPut() > 0;
}


#ifdef PUNT_VTEX
struct VTexOptions
{
    std::vector<std::string> inputs;
    std::string outputDir, game, shader, params;
    ImageFormat format = IMAGE_FORMAT_UNKNOWN;
    bool mkdir = true, skipTga = false, skipPsd = false, local = false;
};

static std::string Stem(const std::string &path)
{
    size_t i = path.find_last_of("./\\");
    return i != std::string::npos && path[i] == '.' ? path.substr(0,i) : path;
}

static std::string Basename(const std::string &path)
{
    return path.substr(path.find_last_of("/\\") + 1);
}

static bool IsSource(const std::string &path)
{
    const char *ext = strrchr(path.c_str(), '.');
    return ext && (!_stricmp(ext,".tga") || !_stricmp(ext,".png") || !_stricmp(ext,".bmp") ||
                   !_stricmp(ext,".jpg") || !_stricmp(ext,".jpeg") || !_stricmp(ext,".txt") ||
                   !_stricmp(ext,".psd"));
}

static bool ExpandInputs(const std::string &path, const VTexOptions &options, std::vector<std::string> &files)
{
    if (path.find_first_of("*?") == std::string::npos)
    {
        const char *ext = strrchr(path.c_str(), '.');
        if (ext && ((options.skipTga && !_stricmp(ext,".tga")) ||
                    (options.skipPsd && !_stricmp(ext,".psd")))) return true;
        files.push_back(path);
        return true;
    }
    WIN32_FIND_DATAA data;
    HANDLE h = FindFirstFileA(path.c_str(), &data);
    if (h == INVALID_HANDLE_VALUE) return false;
    const std::string dir = path.substr(0,path.find_last_of("/\\")+1);
    do
    {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && IsSource(data.cFileName))
            ExpandInputs(dir + data.cFileName,options,files);
    } while (FindNextFileA(h,&data));
    bool ok = GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(h);
    return ok;
}

static int TextureFlag(const std::string &key)
{
    static const struct { const char *name; int flag; } flags[] =
    {
        {"clamps", TEXTUREFLAGS_CLAMPS}, {"clampt", TEXTUREFLAGS_CLAMPT}, {"clampu", TEXTUREFLAGS_CLAMPU},
        {"nomip", TEXTUREFLAGS_NOMIP}, {"nolod", TEXTUREFLAGS_NOLOD}, {"normal", TEXTUREFLAGS_NORMAL},
        {"allmips", TEXTUREFLAGS_ALL_MIPS}, {"mostmips", TEXTUREFLAGS_MOST_MIPS}, {"border", TEXTUREFLAGS_BORDER},
        {"pointsample", TEXTUREFLAGS_POINTSAMPLE}, {"trilinear", TEXTUREFLAGS_TRILINEAR},
        {"anisotropic", TEXTUREFLAGS_ANISOTROPIC}, {"srgb", TEXTUREFLAGS_SRGB}, {"ssbump", TEXTUREFLAGS_SSBUMP}
    };
    for (const auto &f : flags) if (!_stricmp(f.name,key.c_str())) return f.flag;
    return 0;
}

static ImageFormat TextureFormat(const char *key)
{
    if (!_stricmp(key,"nocompress")) return IMAGE_FORMAT_RGBA8888;
    if (!_stricmp(key,"dxt1")) return IMAGE_FORMAT_DXT1;
    if (!_stricmp(key,"dxt5")) return IMAGE_FORMAT_DXT5;
    return IMAGE_FORMAT_UNKNOWN;
}

static bool ReadTextureSettings(const std::string &path, int &flags, ImageFormat &format)
{
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    unsigned number = 0;
    while (std::getline(in,line))
    {
        ++number;
        size_t comment = line.find("//");
        if (comment != std::string::npos) line.resize(comment);
        for (char &c : line) if (c == '"') c = ' ';
        std::istringstream tokens(line);
        std::string key, value, extra;
        if (!(tokens >> key)) continue;
        int flag = TextureFlag(key);
        ImageFormat requested = TextureFormat(key.c_str());
        if (!(tokens >> value) || (tokens >> extra) || (value != "0" && value != "1") ||
            (!flag && requested == IMAGE_FORMAT_UNKNOWN))
        {
            fprintf(stderr,"%s(%u): unsupported texture setting: %s\n",path.c_str(),number,key.c_str());
            return false;
        }
        if (requested != IMAGE_FORMAT_UNKNOWN)
        {
            if (value == "1") format = requested;
            else if (format == requested) format = IMAGE_FORMAT_UNKNOWN;
        }
        else if (value == "1") flags |= flag;
        else flags &= ~flag;
    }
    return !in.bad();
}

static bool ResolveSource(std::string &path, int &flags, ImageFormat &format, const VTexOptions &options)
{
    const std::string base = Stem(path), settings = base + ".txt";
    const bool fromTxt = !_stricmp(settings.c_str(),path.c_str());
    if (fromTxt || GetFileAttributesA(settings.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        int settingsFlags = 0;
        if (!ReadTextureSettings(settings,settingsFlags,format)) return false;
        flags |= settingsFlags;
    }
    if (options.format != IMAGE_FORMAT_UNKNOWN) format = options.format;
    if (!fromTxt) return true;
    const char *extensions[] = {".tga",".png",".bmp",".jpg",".jpeg",".psd"};
    for (const char *ext : extensions)
    {
        if (options.skipTga && !_stricmp(ext,".tga")) continue;
        if (options.skipPsd && !_stricmp(ext,".psd")) continue;
        DWORD attr = GetFileAttributesA((base + ext).c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY))
        {
            path = base + ext;
            return true;
        }
    }
    fprintf(stderr,"No source image matches %s\n",path.c_str());
    return false;
}

static std::string RelativeTo(const std::string &path, const char *folder)
{
    std::string normalized = FullPath(path);
    if (normalized.empty()) return Basename(path);
    size_t part = normalized.size();
    while ((part = normalized.rfind('/',part-1)) != std::string::npos)
    {
        if (!_strnicmp(normalized.c_str() + part,folder,strlen(folder)))
            return normalized.substr(part + strlen(folder));
        if (!part) break;
    }
    return Basename(normalized);
}

static bool CreateOutputDirectory(const std::string &path, bool create)
{
    size_t slash = path.find_last_of("/\\");
    if (slash == std::string::npos) return true;
    char full[MAX_PATH];
    DWORD count = GetFullPathNameA(path.substr(0,slash+1).c_str(),MAX_PATH,full,nullptr);
    if (!count || count >= MAX_PATH) return false;
    DWORD attr = GetFileAttributesA(full);
    if (attr != INVALID_FILE_ATTRIBUTES) return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (!create) return false;
    int status = SHCreateDirectoryExA(nullptr,full,nullptr);
    return status == ERROR_SUCCESS || status == ERROR_ALREADY_EXISTS;
}

static bool ValidVmtField(const std::string &value)
{
    return !value.empty() && value.find_first_of("\"\r\n") == std::string::npos;
}

static bool WriteMaterial(const std::string &texture, const VTexOptions &options)
{
    const std::string base = Stem(texture);
    const std::string name = RelativeTo(base,"/materials/");
    if (!ValidVmtField(name)) return false;
    const std::string text = "\"" + options.shader + "\"\r\n{\r\n\t\"$basetexture\" \"" +
                             name + "\"\r\n" + options.params + "}\r\n";
    CUtlBuffer bytes;
    bytes.Put(text.data(),static_cast<int>(text.size()));
    return bytes.IsValid() && Save((base + ".vmt").c_str(),bytes);
}

struct TextureJob
{
    std::string source, target;
    int flags;
    ImageFormat format;
};

struct PathLess
{
    bool operator()(const std::string &a, const std::string &b) const
    {
        return _stricmp(a.c_str(),b.c_str()) < 0;
    }
};

static int BuildTextures(VTexOptions &options, const char *output, int flags, bool quiet)
{
    if ((!options.params.empty() && options.shader.empty()) ||
        (!options.shader.empty() && !ValidVmtField(options.shader)) ||
        (output && !options.outputDir.empty())) return 2;
    std::vector<std::string> files;
    for (const auto &arg : options.inputs)
        if (!ExpandInputs(arg,options,files)) { fprintf(stderr,"No files match %s\n",arg.c_str()); return 1; }
    if (files.empty() || (files.size() > 1 && output)) return 2;
    std::vector<TextureJob> jobs;
    std::map<std::string,std::string,PathLess> sources;
    for (const auto &file : files)
    {
        TextureJob job = {file,"",flags,IMAGE_FORMAT_UNKNOWN};
        if (!ResolveSource(job.source,job.flags,job.format,options)) return 1;
        if (output) job.target = output;
        else if (!options.outputDir.empty()) job.target = options.outputDir + "\\" + Basename(Stem(job.source)) + ".vtf";
        else if (!options.local && !options.game.empty())
            job.target = options.game + "\\materials\\" + RelativeTo(Stem(job.source),"/materialsrc/") + ".vtf";
        else job.target = Stem(job.source) + ".vtf";
        const std::string source = FullPath(job.source), target = FullPath(job.target);
        if (source.empty() || target.empty() || !_stricmp(target.c_str(),source.c_str()) ||
            !_stricmp(target.c_str(),(Stem(source)+".txt").c_str()) ||
            (!options.shader.empty() && !_stricmp(target.c_str(),(Stem(target)+".vmt").c_str()))) return 2;
        auto entry = sources.emplace(target,source);
        if (!entry.second)
        {
            if (!_stricmp(entry.first->second.c_str(),source.c_str())) continue;
            fprintf(stderr,"Two inputs produce %s\n",job.target.c_str());
            return 2;
        }
        jobs.push_back(job);
    }
    for (const auto &job : jobs)
    {
        CUtlBuffer bytes;
        if (!Convert(job.source.c_str(),bytes,job.flags,job.target,quiet,job.format) ||
            !CreateOutputDirectory(job.target,options.mkdir) || !Save(job.target.c_str(),bytes) ||
            (!options.shader.empty() && !WriteMaterial(job.target,options)))
        {
            fprintf(stderr,"Conversion failed: %s -> %s\n",job.source.c_str(),job.target.c_str());
            return 1;
        }
    }
    return 0;
}
#endif

int main(int argc, char **argv)
{
    CommandLine()->CreateCmdLine(argc,argv);
    MathLib_Init(2.2f,2.2f,0.0f,2);
    const char *input = nullptr, *output = nullptr;
    int flags = 0;
    bool gui = false, quiet = false;
#ifdef PUNT_VTEX
    VTexOptions options;
#endif
    for (int i = 1; i < argc; ++i)
    {
        if (!_stricmp(argv[i],"-gui")) gui = true;
        else if (!_stricmp(argv[i],"-quiet")) quiet = true;
        else if (!_stricmp(argv[i],"-o") && i+1 < argc && !output) output = argv[++i];
#ifdef PUNT_VTEX
        else if (!_stricmp(argv[i],"-i") && i+1 < argc) options.inputs.emplace_back(argv[++i]);
        else if (!_stricmp(argv[i],"-nopause") || !_stricmp(argv[i],"-nop4") ||
                 !_stricmp(argv[i],"-UseStandardError") || !_stricmp(argv[i],"-VTEXGUI") ||
                 !_stricmp(argv[i],"-WarningsAsErrors")) continue;
        else if (!_stricmp(argv[i],"-mkdir")) options.mkdir = true;
        else if (!_stricmp(argv[i],"-nomkdir")) options.mkdir = false;
        else if (!_stricmp(argv[i],"-dontusegamedir")) options.local = true;
        else if (!_stricmp(argv[i],"-notga")) options.skipTga = true;
        else if (!_stricmp(argv[i],"-nopsd")) options.skipPsd = true;
        else if (!_stricmp(argv[i],"-game") && i+1 < argc) options.game = argv[++i];
        else if (!_stricmp(argv[i],"-outdir") && i+1 < argc) options.outputDir = argv[++i];
        else if (!_stricmp(argv[i],"-shader") && i+1 < argc) options.shader = argv[++i];
        else if (!_stricmp(argv[i],"-vmtparam") && i+2 < argc)
        {
            std::string key = argv[++i];
            std::string value = argv[++i];
            if (!ValidVmtField(key) || !ValidVmtField(value)) return 2;
            options.params += "\t\"" + key + "\" \"" + value + "\"\r\n";
        }
        else if (*argv[i] == '-' && TextureFlag(argv[i]+1)) flags |= TextureFlag(argv[i]+1);
        else if (*argv[i] == '-' && TextureFormat(argv[i]+1) != IMAGE_FORMAT_UNKNOWN)
            options.format = TextureFormat(argv[i]+1);
        else if (!_stricmp(argv[i],"-clamp")) flags |= TEXTUREFLAGS_CLAMPS|TEXTUREFLAGS_CLAMPT;
        else if (*argv[i] == '-') { fprintf(stderr,"Unknown or incomplete option: %s\n",argv[i]); return 2; }
        else options.inputs.emplace_back(argv[i]);
#else
        else if (!_stricmp(argv[i],"-i") && i+1 < argc && !input) input = argv[++i];
        else if (!_stricmp(argv[i],"-mip")) flags = 1;
        else if (*argv[i] == '-' || output) return 2;
        else if (!input) input = argv[i];
        else output = argv[i];
#endif
    }
#ifdef PUNT_VTEX
    const char *extension = ".vtf";
    const char *usage = "vtex [-normal] [-nomip] [-clamp] [-dxt1|-dxt5|-nocompress] input.tga|png|bmp|jpg|psd|txt [output.vtf]\n"
                        "vtex [-game dir | -outdir dir] [-nomkdir] [-shader name] [-vmtparam key value] files...";
#else
    const char *extension = ".tga";
    const char *usage = "vtf2tga [-i] input.vtf [-o output.tga] [-mip]";
#endif
    char from[MAX_PATH] = {}, to[MAX_PATH] = {};
    if (gui)
    {
        if (input || output) return 2;
#ifdef PUNT_VTEX
        if (!options.inputs.empty() || !options.outputDir.empty()) return 2;
#endif
        OPENFILENAMEA dialog = {};
        dialog.lStructSize = sizeof(dialog);
        dialog.lpstrTitle = "PUNT - Open texture";
#ifdef PUNT_VTEX
        dialog.lpstrFilter = "Source images\0*.png;*.tga;*.bmp;*.jpg;*.jpeg;*.psd;*.txt\0";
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
#ifdef PUNT_VTEX
    if (input) options.inputs.insert(options.inputs.begin(),input);
    if (options.inputs.empty()) { puts(usage); return 2; }
    std::string destination;
    if (!output && options.inputs.size() == 2)
    {
        const std::string &last = options.inputs.back();
        std::string ext = last.substr(Stem(last).size());
        if (!_stricmp(ext.c_str(),".vtf") || (ext.empty() && last.find_first_of("*?") == std::string::npos))
        {
            destination = last;
            options.inputs.pop_back();
            output = destination.c_str();
        }
    }
    HRESULT com = CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    int result = BuildTextures(options,output,flags,quiet);
    if (SUCCEEDED(com)) CoUninitialize();
    return result;
#else
    if (!input) { puts(usage); return 2; }
    std::string dest(input);
    size_t dot = dest.find_last_of("./\\");
    if (dot != std::string::npos && dest[dot] == '.') dest.resize(dot);
    dest += extension;
    if (output) dest = output;
    if (!_stricmp(FullPath(input).c_str(),FullPath(dest).c_str())) return 2;
    CUtlBuffer bytes;
    HRESULT com = CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    bool ok = Convert(input,bytes,flags,dest,quiet);
    if (SUCCEEDED(com)) CoUninitialize();
    if (!ok) { fprintf(stderr,"Conversion failed: %s\n",input); return 1; }
    if (flags) return 0;
    return Save(dest.c_str(),bytes) ? 0 : 1;
#endif
}
