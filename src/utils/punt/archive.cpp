// PUNT archive tools. The same file I/O and extraction rules apply to both formats.
#include <windows.h>
#include <zlib.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace std;
using Bytes = vector<unsigned char>;
using Files = map<string, Bytes>;

static void Require(bool ok, const char *why = "Invalid archive")
{
    if (!ok) throw runtime_error(why);
}

static uint32_t Size(size_t n)
{
    Require(n <= INT32_MAX, "Archive too large for this tool");
    return uint32_t(n);
}

static Bytes Read(const fs::path &file, uint64_t start = 0, int64_t count = -1)
{
    ifstream in(file, ios::binary | ios::ate);
    if (!in) throw runtime_error("Cannot open " + file.string());
    uint64_t end = in.tellg();
    Require(start <= end);
    if (count < 0) count = end - start;
    Require(count <= INT32_MAX && count <= end - start);
    Bytes b(size_t(count), 0);
    in.seekg(start);
    if (count) Require(bool(in.read((char*)b.data(), count)), "Read failed");
    return b;
}

static void Write(const fs::path &path, const Bytes &b)
{
    fs::path temp = path;
    temp += ".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    Require(file != INVALID_HANDLE_VALUE, "Cannot create temporary output");
    DWORD n = 0;
    bool ok = WriteFile(file, b.data(), Size(b.size()), &n, nullptr) && n == b.size();
    ok = CloseHandle(file) && ok;
    if (!ok || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
    {
        DeleteFileW(temp.c_str());
        throw runtime_error("Cannot write " + path.string());
    }
}

static string SafeName(string name)
{
    replace(name.begin(), name.end(), '\\', '/');
    Require(!name.empty() && name.find_first_of(":*?<>\"|") == string::npos &&
        name.find('\0') == string::npos && !fs::path(name).has_root_path(), "Invalid archive path");
    for (auto &component : fs::path(name))
    {
        auto s = component.string();
        Require(!s.empty() && s.back() != '.' && s.back() != ' ', "Unsafe archive path");
        s = component.stem().string();
        for (char &c : s) c = char(toupper((unsigned char)c));
        Require(s != "COM" && s != "CON" && s != "AUX" && s != "PRN" && s != "NUL" &&
            !(s.size() == 4 && (s.substr(0,3) == "COM" || s.substr(0,3) == "LPT")), "Reserved name");
    }
    return name;
}

static void Extract(const fs::path &root, const string &name, const Bytes &b)
{
    fs::create_directories(root);
    fs::path dir = root, rel(SafeName(name));
    for (auto &part : rel.parent_path())
    {
        dir /= part;
        fs::create_directory(dir);
        Require(!(GetFileAttributesW(dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT), "Directory link refused");
    }
    Require(!fs::exists(dir / rel.filename()), "Extraction target already exists");
    Write(dir / rel.filename(), b);
}

static uint32_t CRC(const Bytes &b) { return crc32(0, b.data(), Size(b.size())); }
static uint32_t Get(const Bytes &b, size_t i, int n = 4)
{
    uint32_t x = 0;
    Require(i <= b.size() && n <= b.size()-i);
    memcpy(&x, b.data()+i, n);
    return x;
}
static void Put(Bytes &b, uint32_t x, int n = 4)
{
    auto p = (unsigned char*)&x;
    b.insert(b.end(), p, p+n);
}
static void Append(Bytes &b, const Bytes &data) { b.insert(b.end(), data.begin(), data.end()); }

#ifndef PUNT_BSPZIP
static void Pack(fs::path root, fs::path out)
{
    map<string, map<string, map<string, fs::path>>> tree;
    for (auto &item : fs::recursive_directory_iterator(root))
    {
        Require(!(GetFileAttributesW(item.path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT), "Link refused");
        if (!item.is_regular_file()) continue;
        fs::path rel(SafeName(item.path().lexically_relative(root).generic_string()));
        string dir = rel.parent_path().generic_string(), ext = rel.extension().string();
        tree[ext.empty() ? " " : ext.substr(1)][dir.empty() ? " " : dir][rel.stem().string()] = item.path();
    }
    Bytes index, data;
    auto str = [&](const string &s) { index.insert(index.end(), s.begin(), s.end()); index.push_back(0); };
    for (auto &[ext, dirs] : tree)
    {
        str(ext);
        for (auto &[dir, entries] : dirs)
        {
            str(dir);
            for (auto &[stem, path] : entries)
            {
                str(stem);
                Bytes file = Read(path);
                Put(index, CRC(file)); Put(index, 0, 2); Put(index, 0x7fff, 2);
                Put(index, Size(data.size())); Put(index, Size(file.size())); Put(index, 0xffff, 2);
                Append(data, file);
            }
            str("");
        }
        str("");
    }
    str("");
    Bytes vpk;
    Put(vpk, 0x55aa1234); Put(vpk, 1); Put(vpk, Size(index.size()));
    Append(vpk, index); Append(vpk, data);
    Write(out, vpk);
}

static void Unpack(fs::path path, string mode, fs::path dest)
{
    Bytes h = Read(path, 0, 12);
    unsigned version = Get(h, 4), header = version == 2 ? 28 : 12;
    Require(Get(h, 0) == 0x55aa1234 && (version == 1 || version == 2));
    Bytes t = Read(path, header, Get(h, 8));
    size_t i = 0;
    auto str = [&]() {
        size_t start = i;
        while (i < t.size() && t[i]) ++i;
        Require(i < t.size());
        return string((char*)t.data()+start, i++ - start);
    };
    for (string ext; !(ext = str()).empty();)
        for (string dir; !(dir = str()).empty();)
            for (string stem; !(stem = str()).empty();)
            {
                string name = (dir == " " ? "" : dir + "/") + stem + (ext == " " ? "" : "." + ext);
                uint32_t crc = Get(t,i), n = Get(t,i+4,2), chunk = Get(t,i+6,2);
                uint64_t offset = Get(t,i+8), count = Get(t,i+12);
                Require(Get(t,i+16,2) == 0xffff);
                i += 18;
                Require(n <= t.size()-i);
                Bytes file(t.begin()+i,t.begin()+i+n);
                i += n;
                cout << name << "\n";
                if (mode == "l") continue;
                fs::path source = path;
                if (chunk == 0x7fff) offset += header + t.size();
                else
                {
                    string base = path.stem().string();
                    Require(base.size() > 4 && base.substr(base.size()-4) == "_dir");
                    char suffix[20];
                    sprintf(suffix, "_%03u.vpk", chunk);
                    source = path.parent_path() / (base.substr(0,base.size()-4) + suffix);
                }
                if (count) Append(file, Read(source,offset,count));
                Require(CRC(file) == crc, "VPK checksum mismatch");
                if (mode == "x") Extract(dest,name,file);
            }
}

static void Run(int argc, char **argv)
{
    if (argc == 2 && fs::is_directory(argv[1]))
    {
        fs::path root = fs::absolute(argv[1]);
        if (root.filename().empty()) root = root.parent_path();
        Pack(root,root.string()+".vpk");
        return;
    }
    if (argc >= 3 && argc <= 4)
    {
        string mode = argv[1];
        if (mode == "l" || mode == "x" || mode == "v")
            return Unpack(argv[2], mode, argc == 4 ? argv[3] : ".");
    }
    throw runtime_error("vpk <folder> | vpk l|v|x <file.vpk> [output folder]");
}
#else
static Files ReadZip(const Bytes &zip)
{
    Files files;
    if (zip.empty()) return files;
    Require(zip.size() >= 22);
    size_t end = zip.size()-22;
    while (Get(zip,end) != 0x06054b50)
    {
        Require(end > 0 && zip.size()-end < 131072, "ZIP directory missing");
        --end;
    }
    size_t i = Get(zip,end+16);
    for (unsigned left = Get(zip,end+10,2); left; --left)
    {
        Require(Get(zip,i) == 0x02014b50 && !(Get(zip,i+8,2)&1));
        unsigned method = Get(zip,i+10,2), crc = Get(zip,i+16);
        unsigned len = Get(zip,i+20), raw = Get(zip,i+24), n = Get(zip,i+28,2);
        size_t local = Get(zip,i+42);
        Require(i+46+n <= end);
        string name((char*)zip.data()+i+46,n);
        i += 46+n+Get(zip,i+30,2)+Get(zip,i+32,2);
        Require(i <= end && !name.empty());
        if (name.back() == '/') continue;
        Require(Get(zip,local) == 0x04034b50);
        size_t start = local+30+Get(zip,local+26,2)+Get(zip,local+28,2);
        Require(start <= zip.size() && len <= zip.size()-start && raw <= INT32_MAX);
        Bytes &file = files[SafeName(name)];
        if (method == 0)
        {
            Require(len == raw);
            file.assign(zip.begin()+start,zip.begin()+start+len);
        }
        else
        {
            Require(method == 8, "Unsupported ZIP compression");
            file.resize(raw+1);
            z_stream stream{};
            stream.next_in = const_cast<Bytef*>(zip.data()+start);
            stream.avail_in = len;
            stream.next_out = file.data();
            stream.avail_out = raw+1;
            Require(inflateInit2(&stream,-MAX_WBITS) == Z_OK);
            int result = inflate(&stream,Z_FINISH);
            inflateEnd(&stream);
            Require(result == Z_STREAM_END && stream.total_out == raw);
            file.resize(raw);
        }
        Require(CRC(file) == crc,"ZIP checksum mismatch");
    }
    return files;
}

static Bytes MakeZip(const Files &files)
{
    Bytes result, dir;
    Require(files.size() < 65535);
    for (const auto &[name,file] : files)
    {
        unsigned offset = Size(result.size()), crc = CRC(file);
        Require(name.size() < 65535);
        Put(result,0x04034b50);
        Put(dir,0x02014b50); Put(dir,20,2);
        for (auto *b : { &result,&dir })
        {
            Put(*b,20,2); Put(*b,0,2); Put(*b,0,2); Put(*b,0,2); Put(*b,33,2);
            Put(*b,crc); Put(*b,Size(file.size())); Put(*b,Size(file.size()));
            Put(*b,Size(name.size()),2); Put(*b,0,2);
            if (b == &dir) { Put(dir,0); Put(dir,0,2); Put(dir,0); Put(dir,offset); }
            b->insert(b->end(),name.begin(),name.end());
        }
        Append(result,file);
    }
    unsigned start = Size(result.size());
    Append(result,dir);
    Put(result,0x06054b50); Put(result,0);
    Put(result,Size(files.size()),2); Put(result,Size(files.size()),2);
    Put(result,Size(dir.size())); Put(result,start); Put(result,0,2);
    return result;
}

static string FoldName(string name)
{
    for (char &c : name) c = char(tolower((unsigned char)c));
    return name;
}

static bool IsCubemap(const string &name, const Bytes &file)
{
    // Keep parallax tables, ordinary textures and custom environment maps intact.
    if (file.size() < 24 || Get(file,0) != 0x00465456 || !(Get(file,20) & 0x4000)) return false;
    string path = FoldName(name);
    if (path.compare(0,15,"materials/maps/") || fs::path(path).extension() != ".vtf") return false;
    string stem = fs::path(path).stem().string();
    if (stem.size() >= 4 && stem.compare(stem.size()-4,4,".hdr") == 0) stem.resize(stem.size()-4);
    if (stem == "cubemapdefault") return true;
    if (stem.compare(0,12,"env_cubemap_") == 0)
        return stem.size() > 12 && stem.find_first_not_of("0123456789",12) == string::npos;
    // Legacy maps use c<x>_<y>_<z> instead of numbered samples.
    if (stem.empty() || stem[0] != 'c') return false;
    size_t i = 1;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (axis && (i == stem.size() || stem[i++] != '_')) return false;
        if (i < stem.size() && stem[i] == '-') ++i;
        size_t first = i;
        while (i < stem.size() && isdigit((unsigned char)stem[i])) ++i;
        if (i == first) return false;
    }
    return i == stem.size();
}

static void AddList(Files &files, const char *list, const char *prefix, bool update)
{
    ifstream in(list);
    Require(bool(in),"List file missing");
    map<string,string> names;
    if (update)
        for (const auto &entry : files) names.emplace(FoldName(entry.first),entry.first);
    string name,path;
    while (getline(in,name))
    {
        if (name.empty()) continue;
        if (prefix)
        {
            path = name;
            name = (fs::path(prefix) / fs::path(path).filename()).generic_string();
        }
        else Require(bool(getline(in,path)),"Expected disk path after archive name");
        name = SafeName(name);
        if (update) name = names.emplace(FoldName(name),name).first->second;
        files[name] = Read(path);
    }
    Require(in.eof() && !in.bad(),"Error reading file list");
}

static void Run(int argc, char **argv)
{
    const char *usage = "bspzip -dir map.bsp | -extract map.bsp out.zip | -extractfiles map.bsp [folder]\n"
                        "       -extractcubemaps map.bsp folder | -deletecubemaps map.bsp\n"
                        "       -addfile map.bsp path diskfile out.bsp | -addfiles map.bsp prefix list.txt out.bsp\n"
                        "       -addlist map.bsp list.txt out.bsp | -addorupdatelist map.bsp list.txt out.bsp";
    Require(argc >= 3,usage);
    string mode = FoldName(argv[1]);
    Bytes map = Read(argv[2]);
    constexpr size_t pak = 8+16*40;
    const unsigned version = Get(map,4);
    const unsigned lumps = (version == 32 || version == 33) ? 66 : 64;
    const size_t header = 8+16*lumps+4;
    Require(map.size() >= header && Get(map,0) == 0x50534256,"Expected a VBSP map");
    size_t pos = Get(map,pak), len = Get(map,pak+4);
    Require(pos <= map.size() && len <= map.size()-pos && (!len || pos >= header));
    Bytes zip(map.begin()+pos,map.begin()+pos+len);
    if (mode == "-extract" && argc == 4) return Write(argv[3],zip);
    Files files = ReadZip(zip);
    if ((mode == "-dir" && argc == 3) || (mode == "-extractfiles" && (argc == 3 || argc == 4)) ||
        (mode == "-extractcubemaps" && argc == 4))
    {
        for (const auto &[name,file] : files)
        {
            if (mode == "-extractcubemaps" && !IsCubemap(name,file)) continue;
            cout << name << "\n";
            if (mode != "-dir") Extract(argc == 4 ? argv[3] : ".",name,file);
        }
        return;
    }
    if (mode == "-addfile" && argc == 6) files[SafeName(argv[3])] = Read(argv[4]);
    else if (mode == "-addfiles" && argc == 6) AddList(files,argv[4],argv[3],false);
    else if ((mode == "-addlist" || mode == "-addorupdatelist") && argc == 5)
        AddList(files,argv[3],nullptr,mode == "-addorupdatelist");
    else if (mode == "-deletecubemaps" && argc == 3)
    {
        size_t before = files.size();
        for (auto it = files.begin(); it != files.end();)
        {
            if (IsCubemap(it->first,it->second)) it = files.erase(it);
            else ++it;
        }
        if (before == files.size()) return;
    }
    else throw runtime_error(usage);

    // Keep absolute game-lump offsets intact even if the pak is not the final lump.
    zip = MakeZip(files);
    if (len)
    {
        bool last = true;
        for (unsigned i = 0; i < lumps; ++i)
        {
            if (i == 40) continue;
            size_t start = Get(map,8+16*i), size = Get(map,12+16*i);
            Require(!size || start >= pos+len || (start <= pos && size <= pos-start),"Overlapping BSP lumps");
            if (size && start >= pos+len) last = false;
        }
        if (last && map.size()-pos-len < 4 &&
            all_of(map.begin()+pos+len,map.end(),[](unsigned char value){ return value == 0; }))
            map.resize(pos);
        else fill(map.begin()+pos,map.begin()+pos+len,0);
    }
    if (pos+len <= map.size() && zip.size() <= len)
        copy(zip.begin(),zip.end(),map.begin()+pos);
    else
    {
        while (map.size()%4) map.push_back(0);
        pos = map.size();
        Require(pos <= INT32_MAX && zip.size() <= INT32_MAX-pos,"BSP too large");
        Append(map,zip);
    }
    uint32_t fields[] = { Size(pos),Size(zip.size()) };
    memcpy(map.data()+pak,fields,sizeof(fields));
    Write(argv[argc-1],map);
}
#endif

int main(int argc, char **argv)
{
    try { Run(argc,argv); return 0; }
    catch (const exception &e) { cerr << e.what() << "\n"; return 1; }
}
