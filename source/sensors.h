#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <pdh.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
using U64 = unsigned long long;
constexpr double NA = -1;
struct Point {
    double cpu = NA, busy = NA, mhz = NA, ct = NA, ram = NA;
    double gpu = NA, clk = NA, mem = NA, gt = NA, watts = NA, vram = NA;
    int ac = -1, cap = -1, thermal = -1, brake = -1, slow = -1, low = -1;
    U64 mask = ~0ULL;
    double mark = NA, sec = 0;
};
inline U64 ticks(FILETIME t) {
    return (U64(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}
inline int lowClock(double load, double mhz) {
    if (load < 0 || mhz <= 0)
        return -1;
    return load >= 80 && mhz <= 310;
}

// Optional read-only access to the packed GPU-Z v1 public sensor mapping.
#pragma pack(push, 1)
struct ZSensor {
    wchar_t name[256], units[8];
    DWORD digits;
    double value;
};
struct ZMap {
    DWORD version;
    BYTE busy;
    DWORD update;
    BYTE data[128 * 1024];
    ZSensor sensor[128];
};
#pragma pack(pop)
static_assert(sizeof(ZSensor) == 540 && sizeof(ZMap) == 200201);
struct CpuTemp {
    DWORD stamp = 0;
    U64 newest = 0, nextTry = 0;
    bool seen = false;
    double read(const wchar_t* mapping = L"GPUZShMem") {
        U64 now = GetTickCount64();
        if (now < nextTry)
            return NA;
        HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, mapping);
        if (!h) {
            nextTry = now + 10000;
            seen = false;
            return NA;
        }
        auto z = (const volatile ZMap*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(ZMap));
        double result = NA;
        if (z && z->version == 1 && !z->busy) {
            DWORD start = z->update;
            if (!seen || stamp != start) {
                seen = true;
                newest = now;
                stamp = start;
            }
            if (now - newest <= 7000)
                for (int i = 0; i < 128; i++) {
                    const volatile auto& r = z->sensor[i];
                    if (!r.name[0])
                        continue;
                    wchar_t name[64] = {}, unit[8] = {};
                    for (int k = 0; k < 63 && r.name[k]; k++)
                        name[k] = r.name[k];
                    for (int k = 0; k < 7 && r.units[k]; k++)
                        unit[k] = r.units[k];
                    if (!_wcsicmp(name, L"CPU Temperature") || !_wcsicmp(name, L"CPU (Tctl/Tdie)") ||
                        !_wcsicmp(name, L"CPU Package")) {
                        double x = r.value;
                        if (wcschr(unit, L'F'))
                            x = (x - 32) * 5 / 9;
                        else if (!wcschr(unit, L'C'))
                            continue;
                        if (x > 0 && x <= 125)
                            result = x;
                        break;
                    }
                }
            if (z->busy || z->update != start)
                result = NA;
        }
        if (z)
            UnmapViewOfFile((const void*)z);
        CloseHandle(h);
        return result;
    }
};

struct WindowsStats {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER perf = nullptr, busiest = nullptr;
    DWORD base = 0;
    U64 prevIdle = 0, prevTotal = 0;
    CpuTemp temp;
    alignas(8) BYTE counters[16384];
    void start() {
        prevTotal = 0;
        temp = {};
        perf = busiest = nullptr;
        DWORD bytes = sizeof(base);
        base = 0;
        RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"~MHz",
                     RRF_RT_REG_DWORD, nullptr, &base, &bytes);
        if (!PdhOpenQueryW(nullptr, 0, &query)) {
            if (PdhAddEnglishCounterW(query, L"\\Processor Information(_Total)\\% Processor Performance",
                                      0, &perf))
                perf = nullptr;
            if (PdhAddEnglishCounterW(query, L"\\Processor(*)\\% Processor Time", 0, &busiest))
                busiest = nullptr;
            PdhCollectQueryData(query);
        }
        Point unused;
        cpuLoad(unused);
    }
    void cpuLoad(Point& p) {
        FILETIME i, k, u;
        if (!GetSystemTimes(&i, &k, &u))
            return;
        U64 idle = ticks(i), total = ticks(k) + ticks(u);
        if (prevTotal && total > prevTotal && idle >= prevIdle)
            p.cpu = std::clamp(100.0 - 100.0 * (idle - prevIdle) / (total - prevTotal), 0.0, 100.0);
        prevIdle = idle;
        prevTotal = total;
    }
    void read(Point& p) {
        cpuLoad(p);
        if (query && !PdhCollectQueryData(query)) {
            PDH_FMT_COUNTERVALUE val{};
            if (perf && base &&
                !PdhGetFormattedCounterValue(perf, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, nullptr, &val) &&
                val.CStatus <= 1 && val.doubleValue > 0 && val.doubleValue < 500)
                p.mhz = round(base * val.doubleValue / 100);
            DWORD bytes = sizeof(counters), n = 0;
            auto items = (PDH_FMT_COUNTERVALUE_ITEM_W*)counters;
            if (busiest && !PdhGetFormattedCounterArrayW(busiest, PDH_FMT_DOUBLE, &bytes, &n, items))
                for (DWORD j = 0; j < n; j++) {
                    auto& v = items[j].FmtValue;
                    wchar_t c = items[j].szName[0];
                    if (c >= L'0' && c <= L'9' && v.CStatus <= 1)
                        p.busy = std::max(p.busy, std::clamp(v.doubleValue, 0.0, 100.0));
                }
        }
        MEMORYSTATUSEX m{};
        m.dwLength = sizeof(m);
        if (GlobalMemoryStatusEx(&m))
            p.ram = double((m.ullTotalPhys - m.ullAvailPhys) >> 20);
        SYSTEM_POWER_STATUS ps{};
        if (GetSystemPowerStatus(&ps) && ps.ACLineStatus <= 1)
            p.ac = ps.ACLineStatus;
        p.ct = temp.read();
    }
    void stop() {
        if (query)
            PdhCloseQuery(query);
        query = nullptr;
    }
};

// NVML is shipped with NVIDIA drivers. Resolve read-only functions at run time.
struct Nvidia {
    using Device = void*;
    struct Util {
        unsigned gpu, memory;
    };
    struct Memory {
        U64 total, free, used;
    };
    HMODULE dll = nullptr;
    Device dev = nullptr;
    bool initialized = false;
    int (*shutdown)() = nullptr;
    int (*clock)(Device, unsigned, unsigned*) = nullptr;
    int (*temperature)(Device, unsigned, unsigned*) = nullptr;
    int (*power)(Device, unsigned*) = nullptr;
    int (*util)(Device, Util*) = nullptr;
    int (*memory)(Device, Memory*) = nullptr;
    int (*events)(Device, U64*) = nullptr;
    template <typename F> void bind(F& f, const char* name) {
        auto proc = GetProcAddress(dll, name);
        static_assert(sizeof(f) == sizeof(proc));
        memcpy(&f, &proc, sizeof(f));
    }
    void start() {
        dll = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll)
            return;
        int (*init)();
        int (*get)(unsigned, Device*);
        bind(init, "nvmlInit_v2");
        bind(shutdown, "nvmlShutdown");
        bind(get, "nvmlDeviceGetHandleByIndex_v2");
        if (!init || !shutdown || !get || init() != 0)
            return;
        initialized = true;
        if (get(0, &dev) != 0) {
            dev = nullptr;
            return;
        }
        bind(clock, "nvmlDeviceGetClockInfo");
        bind(util, "nvmlDeviceGetUtilizationRates");
        bind(temperature, "nvmlDeviceGetTemperature");
        bind(power, "nvmlDeviceGetPowerUsage");
        bind(memory, "nvmlDeviceGetMemoryInfo");
        bind(events, "nvmlDeviceGetCurrentClocksEventReasons");
        if (!events)
            bind(events, "nvmlDeviceGetCurrentClocksThrottleReasons");
    }
    void read(Point& p) {
        if (!dev)
            return;
        unsigned x = 0;
        Util u{};
        Memory m{};
        U64 bits;
        if (util && !util(dev, &u) && u.gpu <= 100)
            p.gpu = u.gpu;
        if (clock && !clock(dev, 0, &x) && x > 0 && x < 20000)
            p.clk = x;
        if (clock && !clock(dev, 2, &x) && x > 0 && x < 50000)
            p.mem = x;
        if (temperature && !temperature(dev, 0, &x) && x > 0 && x < 150)
            p.gt = x;
        if (power && !power(dev, &x) && x < 5000000)
            p.watts = x / 1000.0;
        if (memory && !memory(dev, &m) && m.total && m.used <= m.total)
            p.vram = double(m.used >> 20);
        if (events && !events(dev, &bits)) {
            p.mask = bits;
            p.cap = !!(bits & 4);
            p.thermal = !!(bits & 0x60);
            p.brake = !!(bits & 0x80);
            p.slow = !!(bits & 8);
        }
        p.low = lowClock(p.gpu, p.clk);
    }
    void stop() {
        if (initialized)
            shutdown();
        if (dll)
            FreeLibrary(dll);
        *this = Nvidia{};
    }
};
