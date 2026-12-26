# PlayTrace

A small Windows tray app for tracking CPU and NVIDIA GPU performance while gaming. Press **Ctrl + Shift + F8** when a game stutters, then jump to that moment in an offline report after the session.

**Maintainer** · Ravikant Chauhan

**Platform** · Windows 10/11 x64 · C++17 · Win32

![PlayTrace dashboard showing the CPU and GPU utilization timeline with a gold marker](docs/dashboard.png)

*Dashboard preview with simulated readings.*

## Build from source

Install Visual Studio 2022 or its Build Tools with the **Desktop development with C++** workload, MSVC x64 tools and a Windows SDK. Open PowerShell at the project root and run

```powershell
.\source\build.cmd
.\PlayTrace.exe
```

The build script locates Visual Studio, compiles the resources and writes a standalone executable to the project root. Close the app before rebuilding. The NVIDIA driver supplies NVML at runtime. You can compile without an NVIDIA SDK.

## Record a session

1. Choose **1 sec** for short dips, **2 sec** for everyday recording, or **5 sec** to sample less often.
2. Click **Start session** and minimize the window to the notification area.
3. Press **Ctrl + Shift + F8** when you notice a hitch. If another app has claimed that shortcut, right-click the tray icon and choose **Mark stutter**.
4. Click the tray icon to restore the window. Choose **Stop & save**, then **Report**.
5. Select a marker under **Moments to review** to inspect CPU and GPU readings around it. Use **Folder** to revisit older sessions.

Closing the window ends the session and exits. Multiple markers between readings share the first timestamp. The first sample arrives after one interval.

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
