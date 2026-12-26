// Compile in an x64 Native Tools Command Prompt as described in README.md.
#include "../source/sensors.h"
#include <cassert>

int main() {
    assert(lowClock(0, 210) == 0);
    assert(lowClock(79, 210) == 0);
    assert(lowClock(80, 310) == 1);
    assert(lowClock(100, 311) == 0);
    assert(lowClock(100, 1747) == 0);
    assert(lowClock(NA, 210) == -1);
    assert(lowClock(100, NA) == -1);

    // Test against a private synthetic mapping, never the user's GPU-Z instance.
    wchar_t key[80];
    swprintf_s(key, L"PlayTraceSensorTest-%lu", GetCurrentProcessId());
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(ZMap), key);
    assert(h && GetLastError() != ERROR_ALREADY_EXISTS);
    auto z = static_cast<ZMap*>(MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(ZMap)));
    assert(z);
    z->version = 1;
    z->update = 1;
    auto& sensor = z->sensor[6];
    sensor.value = 78.5;
    wcscpy_s(sensor.name, L"CPU Temperature");
    wcscpy_s(sensor.units, L"\u00B0C");

    CpuTemp temp;
    assert(temp.read(key) == 78.5);
    z->busy = 1;
    assert(temp.read(key) == NA);
    z->busy = 0;
    wcscpy_s(sensor.units, L"\u00B0F");
    sensor.value = 158;
    assert(temp.read(key) == 70);
    z->version = 2;
    assert(temp.read(key) == NA);
    UnmapViewOfFile(z);
    CloseHandle(h);
    assert(temp.read(key) == NA);
    puts("Sensor tests passed.");
}
