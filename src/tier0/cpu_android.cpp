#include "tier0/platform.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/system_properties.h>
#include <limits.h>

#if !defined(__ANDROID__) || !defined(__aarch64__)
#error This CPU implementation is for Android ARM64.
#endif

namespace
{
bool ReadNumber(const char* path, int64& value)
{
    FILE* file = fopen(path, "r");
    if (!file) return false;
    long long number = 0;
    bool ok = fscanf(file, "%lld", &number) == 1;
    fclose(file);
    if (ok) value = number;
    return ok;
}

CPUInformation QueryCPUInformation()
{
    CPUInformation info;
    memset(&info, 0, sizeof(info));
    info.m_Size = sizeof(info);
    long count = sysconf(_SC_NPROCESSORS_CONF);
    if (count < 1) count = 1;
    if (count > UINT8_MAX) count = UINT8_MAX;
    info.m_nLogicalProcessors = static_cast<uint8>(count);

    struct Core { int64 package, id; } cores[UINT8_MAX];
    int coreCount = 0;
    bool haveTopology = true;
    char path[160];
    for (long cpu = 0; cpu < count; ++cpu)
    {
        int64 package = -1, id = -1, maxKHz = 0;
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%ld/topology/physical_package_id", cpu);
        bool havePackage = ReadNumber(path, package) && package >= 0;
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%ld/topology/core_id", cpu);
        bool haveCore = ReadNumber(path, id) && id >= 0;
        if (!havePackage || !haveCore) haveTopology = false;
        else
        {
            bool duplicate = false;
            for (int i = 0; i < coreCount; ++i)
                if (cores[i].package == package && cores[i].id == id) duplicate = true;
            if (!duplicate) cores[coreCount++] = {package, id};
        }
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%ld/cpufreq/cpuinfo_max_freq", cpu);
        if (ReadNumber(path, maxKHz) && maxKHz > 0 && maxKHz <= INT64_MAX / 1000)
            if (maxKHz * 1000 > info.m_Speed) info.m_Speed = maxKHz * 1000;
    }
    // When topology is hidden, retain the legacy one-core-per-processor fallback.
    info.m_nPhysicalProcessors = haveTopology ? static_cast<uint8>(coreCount) : info.m_nLogicalProcessors;
    info.m_bHT = haveTopology && coreCount < count;

    static char vendor[PROP_VALUE_MAX];
    if (!__system_property_get("ro.soc.manufacturer", vendor) &&
        !__system_property_get("ro.hardware", vendor))
        strcpy(vendor, "AArch64");
    info.m_szProcessorID = vendor;
    // x86 capability flags remain false. m_Speed is zero if sysfs hides frequency.
    return info;
}
}

const CPUInformation& GetCPUInformation()
{
    static const CPUInformation info = QueryCPUInformation();
    return info;
}

const tchar* GetProcessorVendorId() { return GetCPUInformation().m_szProcessorID; }
int LogicalProcessorsPerCore()
{
    const CPUInformation& info = GetCPUInformation();
    return info.m_nLogicalProcessors / info.m_nPhysicalProcessors;
}

bool CheckSSE3Technology() { return false; }
bool CheckSSSE3Technology() { return false; }
bool CheckSSE4aTechnology() { return false; }
bool CheckSSE41Technology() { return false; }
bool CheckSSE42Technology() { return false; }
