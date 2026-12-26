#pragma once
#include "sensors.h"
#include <shellapi.h>
#include <shlobj.h>
#include <share.h>
#include <string>
#include "report.h"
using std::wstring;
constexpr int HISTORY = 120;
struct Session {
    WindowsStats win;
    Nvidia nv;
    Point history[HISTORY];
    Point last;
    unsigned count = 0, marks = 0, low = 0;
    U64 startMs = 0, flushMs = 0;
    double pending = NA;
    wstring folder, csv, report;
    FILE* log = nullptr;
    bool failed = false, ready = false;
    bool setup(bool test) {
        if (test)
            folder = L".";
        else {
            PWSTR path = nullptr;
            if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)))
                return false;
            folder = path;
            CoTaskMemFree(path);
            folder += L"\\PlayTrace";
            if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
            folder += L"\\Sessions";
            if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
        }
        return true;
    }
    bool begin(bool test) {
        if (log || !setup(test))
            return false;
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t base[96];
        swprintf_s(base, L"\\%s%04d-%02d-%02d_%02d-%02d-%02d-%03d", test ? L"test-" : L"PlayTrace-",
                   t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        csv = folder + base + L".csv";
        report = folder + base + L".html";
        log = _wfsopen(csv.c_str(), L"wbx", _SH_DENYWR);
        ready = false;
        if (!log)
            return false;
        failed = false;
        setvbuf(log, nullptr, _IOFBF, 16384);
        fputs(
            "local_time,elapsed_s,cpu_pct,busiest_logical_cpu_pct,cpu_est_mhz,cpu_c,ram_used_mib,gpu_"
            "pct,gpu_mhz,gpu_memory_mhz,gpu_c,gpu_reported_w,vram_used_mib,ac_online,sw_power_cap,"
            "thermal_slowdown,hw_power_brake,hw_slowdown,low_clock_busy,marker_at_s,nvml_event_mask\r\n",
            log);
        if (fflush(log) != 0) {
            fclose(log);
            log = nullptr;
            return false;
        }
        last = Point{};
        count = low = marks = 0;
        pending = NA;
        nv.start();
        win.start();
        startMs = flushMs = GetTickCount64();
        return true;
    }
    void mark() {
        if (log && pending < 0) {
            pending = (GetTickCount64() - startMs) / 1000.;
            marks++;
        }
    }
    bool sample() {
        Point p;
        SYSTEMTIME t;
        GetLocalTime(&t);
        auto now = GetTickCount64();
        p.sec = (now - startMs) / 1000.;
        win.read(p);
        nv.read(p);
        p.mark = pending;
        pending = NA;
        if (p.low == 1)
            low++;
        history[count % HISTORY] = p;
        count++;
        last = p;
        fprintf(log, "%04u-%02u-%02uT%02u:%02u:%02u.%03u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                t.wSecond, t.wMilliseconds);
        auto field = [this](double x, int digits = 0) {
            fputc(',', log);
            if (x >= 0 && std::isfinite(x))
                fprintf(log, "%.*f", digits, x);
        };
        field(p.sec, 3);
        field(p.cpu, 1);
        field(p.busy, 1);
        field(p.mhz);
        field(p.ct, 1);
        field(p.ram);
        field(p.gpu);
        field(p.clk);
        field(p.mem);
        field(p.gt);
        field(p.watts, 2);
        field(p.vram);
        field(p.ac);
        field(p.cap);
        field(p.thermal);
        field(p.brake);
        field(p.slow);
        field(p.low);
        field(p.mark, 3);
        fputc(',', log);
        if (p.mask != ~0ULL)
            fprintf(log, "%llu", p.mask);
        fputs("\r\n", log);
        if (now - flushMs >= 10000 || p.mark >= 0) {
            flushMs = now;
            if (fflush(log))
                failed = true;
        }
        if (ferror(log))
            failed = true;
        return !failed;
    }
    bool makeReport() {
        FILE* in = _wfsopen(csv.c_str(), L"rb", _SH_DENYWR);
        if (!in)
            return false;
        FILE* out = _wfsopen(report.c_str(), L"wbx", _SH_DENYWR);
        if (!out) {
            fclose(in);
            return false;
        }
        fputs(reportStart, out);
        char line[640];
        bool good = fgets(line, sizeof(line), in) != nullptr;
        unsigned rows = 0;
        // Only emit generated numbers, separators and ISO local timestamps.
        while (good && fgets(line, sizeof(line), in)) {
            line[strcspn(line, "\r\n")] = 0;
            if (strspn(line, "0123456789.,T:-") != strlen(line) ||
                std::count(line, line + strlen(line), ',') != 20) {
                good = false;
                break;
            }
            fprintf(out, "%s\n", line);
            rows++;
        }
        if (ferror(in) || rows != count)
            good = false;
        fclose(in);
        fputs(reportEnd, out);
        if (ferror(out))
            good = false;
        if (fclose(out))
            good = false;
        return good;
    }
    void end() {
        if (!log)
            return;
        if (!failed && (pending >= 0 || count == 0))
            sample();
        if (fclose(log))
            failed = true;
        log = nullptr;
        win.stop();
        nv.stop();
        ready = !failed && makeReport();
    }
};
