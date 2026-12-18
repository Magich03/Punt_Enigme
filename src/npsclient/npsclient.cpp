// Windows driver boundary for the NaturalPoint Simple Game Client API.
// Protocol and call ordering verified against the SDK archive; see migration evidence.
#include <windows.h>
#include <cstring>
#include <string>
#include <vector>
#include "NPSClient.h"

namespace {
struct Signature { char dll[200]; char application[200]; };
using NoArgs = NPRESULT (__stdcall*)();
using Window = NPRESULT (__stdcall*)(HWND);
using Word = NPRESULT (__stdcall*)(unsigned short);
using Version = NPRESULT (__stdcall*)(unsigned short*);
using Data = NPRESULT (__stdcall*)(LPTRACKIRDATA);
using Sign = NPRESULT (__stdcall*)(Signature*);
HMODULE driver = nullptr;
Window registerWindow = nullptr;
NoArgs unregisterWindow = nullptr, startCursor = nullptr, stopCursor = nullptr;
NoArgs recenter = nullptr, startTransmission = nullptr, stopTransmission = nullptr;
Word registerProfile = nullptr, requestData = nullptr;
Version queryVersion = nullptr;
Data getData = nullptr;
Sign getSignature = nullptr;
const char dllSignature[] = "precise head tracking\n put your head into the game\n now go look around\n\n Copyright EyeControl Technologies";
const char applicationSignature[] = "hardware camera\n software processing data\n track user movement\n\n Copyright EyeControl Technologies";

bool DriverLocation(std::string &path)
{
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\NaturalPoint\\NATURALPOINT\\NPClient Location",
                      0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    DWORD bytes = 0, type = 0;
    LONG result = RegQueryValueExA(key, "Path", nullptr, &type, nullptr, &bytes);
    std::vector<char> value;
    if (result == ERROR_SUCCESS && bytes && bytes < 32768 && type == REG_SZ)
    {
        value.resize(bytes + 1, 0);
        result = RegQueryValueExA(key, "Path", nullptr, &type,
                                 reinterpret_cast<BYTE*>(value.data()), &bytes);
    }
    RegCloseKey(key);
    if (result != ERROR_SUCCESS || value.empty()) return false;
    path.assign(value.data());
    return true;
}
}

extern "C" {
#define NP_FORWARD0(name, target) \
NPRESULT __stdcall name() { return target ? target() : NP_ERR_DLL_NOT_FOUND; }
#define NP_FORWARD1(name, target, type) \
NPRESULT __stdcall name(type value) { return target ? target(value) : NP_ERR_DLL_NOT_FOUND; }
NP_FORWARD1(NP_RegisterWindowHandle, registerWindow, HWND)
NP_FORWARD0(NP_UnregisterWindowHandle, unregisterWindow)
NP_FORWARD1(NP_RegisterProgramProfileID, registerProfile, unsigned short)
NP_FORWARD1(NP_QueryVersion, queryVersion, unsigned short*)
NP_FORWARD1(NP_RequestData, requestData, unsigned short)
NP_FORWARD1(NP_GetData, getData, LPTRACKIRDATA)
NP_FORWARD1(NP_GetSignature, getSignature, Signature*)
NP_FORWARD0(NP_StartCursor, startCursor)
NP_FORWARD0(NP_StopCursor, stopCursor)
NP_FORWARD0(NP_ReCenter, recenter)
NP_FORWARD0(NP_StartDataTransmission, startTransmission)
NP_FORWARD0(NP_StopDataTransmission, stopTransmission)
#undef NP_FORWARD0
#undef NP_FORWARD1

NPRESULT __stdcall NPClient_Init(const char *directory)
{
    if (!directory) return NP_ERR_DLL_NOT_FOUND;
    std::string path(directory);
    if (!path.empty()) path += '\\';
    path += "NPClient.dll";
    HMODULE loaded = LoadLibraryA(path.c_str());
    if (!loaded) return NP_ERR_DLL_NOT_FOUND;
    auto signatureFunction = reinterpret_cast<Sign>(GetProcAddress(loaded,"NP_GetSignature"));
    Signature signature = {};
    if (!signatureFunction || signatureFunction(&signature) != NP_OK ||
        std::strncmp(signature.dll, dllSignature, sizeof(signature.dll)) ||
        std::strncmp(signature.application, applicationSignature, sizeof(signature.application)))
    {
        FreeLibrary(loaded);
        return NP_ERR_DLL_NOT_FOUND;
    }
    // Keep the driver resident, as callers may retain driver-owned state between
    // Shutdown and Init. Shutdown stops transmission, not the DLL lifetime.
    if (driver == loaded) FreeLibrary(loaded);
    else if (driver) FreeLibrary(driver);
    driver = loaded;
    getSignature = signatureFunction;
#define NP_LOAD(target, name) target = reinterpret_cast<decltype(target)>(GetProcAddress(driver, name))
    NP_LOAD(registerWindow,"NP_RegisterWindowHandle");
    NP_LOAD(unregisterWindow,"NP_UnregisterWindowHandle");
    NP_LOAD(registerProfile,"NP_RegisterProgramProfileID");
    NP_LOAD(queryVersion,"NP_QueryVersion");
    NP_LOAD(requestData,"NP_RequestData");
    NP_LOAD(getData,"NP_GetData");
    NP_LOAD(startCursor,"NP_StartCursor");
    NP_LOAD(stopCursor,"NP_StopCursor");
    NP_LOAD(recenter,"NP_ReCenter");
    NP_LOAD(startTransmission,"NP_StartDataTransmission");
    NP_LOAD(stopTransmission,"NP_StopDataTransmission");
#undef NP_LOAD
    return NP_OK;
}

NPRESULT __stdcall NPS_Init(HWND window)
{
    std::string path;
    if (!DriverLocation(path)) return NP_ERR_DLL_NOT_FOUND;
    NPRESULT result = NPClient_Init(path.c_str());
    if (result != NP_OK) return result;
    result = NP_RegisterWindowHandle(window);
    if (result != NP_OK) return result;
    unsigned short version = 0;
    NP_QueryVersion(&version);
    NP_RequestData(0x77);
    NP_RegisterProgramProfileID(0x1e7e);
    NP_StopCursor();
    return NP_StartDataTransmission();
}
NPRESULT __stdcall NPS_Shutdown()
{
    NP_StopDataTransmission();
    NP_UnregisterWindowHandle();
    return NP_OK;
}
NPRESULT __stdcall NPS_GetData(LPTRACKIRDATA data) { return NP_GetData(data); }
}
static_assert(sizeof(TRACKIRDATA) == 68, "TrackIR driver packet ABI");
static_assert(sizeof(Signature) == 400, "TrackIR signature ABI");
