# PlayTrace

Mark a stutter while you play, then see what your CPU and NVIDIA GPU were doing at that moment. PlayTrace runs in the Windows tray and saves an interactive report you can open offline.

**[Download for Windows x64](https://github.com/ravikantchauhan246/PlayTrace/releases/latest/download/PlayTrace-win-x64.zip)** · [Release notes and checksums](https://github.com/ravikantchauhan246/PlayTrace/releases/latest) · [Report a bug](https://github.com/ravikantchauhan246/PlayTrace/issues/new)

## Get started

1. Download **PlayTrace-win-x64.zip** and extract the folder.
2. Open `PlayTrace.exe`. The portable app runs as a regular user without an installer.
3. Click **Start session**, minimize to the tray and play. Press **Ctrl + Shift + F8** when you feel a hitch.
4. Open PlayTrace from the tray. Choose **Stop & save** and **Report**, then select a marker to inspect the readings around it.

**Requirements** · Windows 10 or 11 x64. GPU readings require an NVIDIA driver with NVML support. CPU temperature is optional and requires a compatible GPU-Z sensor. The current executable is unsigned.

![PlayTrace dashboard showing the CPU and GPU utilization timeline with a gold marker](docs/dashboard.png)

*Dashboard preview with simulated readings.*

## Recording tips

- Choose **1 sec** for short dips, **2 sec** for general recording or **5 sec** for fewer wake-ups.
- If another app uses the shortcut, right-click the tray icon and choose **Mark stutter**.
- Use **Folder** to revisit older sessions. Closing the window saves the current session and exits.
- Multiple marker presses between readings share the first timestamp. The first sample arrives after one interval.

## What the readings mean

| Reading | Source and interpretation |
| --- | --- |
| CPU | Windows system time and performance counters provide total load, the busiest logical processor and an estimated clock across processors. |
| CPU temperature | Optional. Keep GPU-Z open with sensor refresh enabled. PlayTrace reads a compatible shared memory mapping and recognizes English CPU sensor names. Unsupported or stale readings stay blank. |
| GPU | NVIDIA Management Library (NVML) supplies utilization, graphics and memory clocks, temperature, reported watts and VRAM use for the first NVIDIA GPU. |
| GPU limits | Separate flags record software power caps, thermal slowdown, hardware slowdown and external power brake events when available. |
| Memory and power | Windows reports used physical RAM and whether the system is plugged in. Memory values are in MiB. |

At idle, 210 MHz can be normal. PlayTrace flags a sample only when GPU utilization reaches **80% or more** and the graphics clock is **310 MHz or lower**. Check nearby markers and temperature readings before drawing conclusions. Driver-reported power can be inaccurate.

PlayTrace samples system-wide activity. It does not capture game FPS or individual frame times. Brief events may fall between readings. A dash in the dashboard or an empty CSV field means a reading was unavailable.

## Local files and overhead

Each session creates a timestamped CSV and a self-contained HTML report under `%LOCALAPPDATA%\PlayTrace\Sessions`. The report runs offline in a browser with JavaScript enabled. The files contain local timestamps and hardware readings. PlayTrace does not upload data or capture game names, window titles or screen contents.

The app runs in user mode at below-normal priority and uses existing drivers. It installs no kernel driver, injects no code into games and changes no power limits. The live chart keeps up to 120 readings in memory. CSV writes are buffered for roughly ten seconds and flushed on a marker's next sample. An interrupted capture may leave only a CSV.

Polling a laptop GPU can keep it awake. Stop recording when you finish playing.

## Build from source

Install Visual Studio 2022 or its Build Tools with the **Desktop development with C++** workload, MSVC x64 tools and a Windows SDK. Open PowerShell at the project root and run

```powershell
.\source\build.cmd
.\PlayTrace.exe
```

The build script locates Visual Studio, compiles the resources and writes a standalone executable to the project root. Close the app before rebuilding. The NVIDIA driver supplies NVML at runtime. You can compile without an NVIDIA SDK.

## Tests

After building, run the end-to-end check from PowerShell

```powershell
.\tests\smoke.ps1
```

It records ten samples over about twenty seconds, adds a simulated marker and checks the CSV and HTML. Its files stay in a new temporary folder. The test skips the tray and global hotkey. A longer recording is available by running `PlayTrace.exe --benchmark` from a writable working directory.

To test the warning thresholds and optional temperature reader with synthetic readings, run these commands in an **x64 Native Tools Command Prompt** at the project root

```bat
cl /nologo /W4 /std:c++17 /EHsc /utf-8 tests\sensors.cpp /Fe:sensors-test.exe
sensors-test.exe
```

## Project map

| File | Responsibility |
| --- | --- |
| [PlayTrace.cpp](source/PlayTrace.cpp) | Win32 window, chart, tray controls, hotkey and timers |
| [sensors.h](source/sensors.h) | Windows, NVIDIA and optional GPU-Z readings |
| [session.h](source/session.h) | Sample history, markers, CSV writing and report generation |
| [report.h](source/report.h) | Embedded HTML, CSS and JavaScript for the interactive report |
| [PlayTrace.rc](source/PlayTrace.rc) and [playtrace.ico](source/playtrace.ico) | Windows version information and application icon |
| [build.cmd](source/build.cmd) | MSVC build script |
| [tests](tests/) | Sensor checks and end-to-end recording test |

## Feedback

[Open an issue](https://github.com/ravikantchauhan246/PlayTrace/issues/new) with your PlayTrace version, Windows version, GPU model, NVIDIA driver version and steps to reproduce the issue. Check any logs for timestamps or other details you prefer to keep private before posting them.

Maintained by [Ravikant Chauhan](https://github.com/ravikantchauhan246).

