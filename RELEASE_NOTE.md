# GRM Guitar 0.6.1: CLAP everywhere, and LV2 on Linux

GRM Guitar now builds as a CLAP plugin on Windows, macOS and Linux, and as an LV2 bundle on Linux, alongside VST3, AU and Standalone — so native and open-source hosts can load it directly without bridges or wrappers.

## Formats

- **CLAP (Windows, macOS, Linux)**: extract `GRM-Guitar-<platform>-clap.zip` and copy `GRM Guitar.clap` into your system or user CLAP folder (`~/.clap` on Linux, `~/Library/Audio/Plug-Ins/CLAP` on macOS, `C:\Program Files\Common Files\CLAP` on Windows) for Bitwig Studio, REAPER and other CLAP-compatible hosts.
- **LV2 (Linux)**: extract `GRM-Guitar-linux-lv2.zip` and copy `GRM Guitar.lv2` into `~/.lv2` (or `/usr/local/lib/lv2`) for Ardour, Carla, Qtractor and REAPER.

## Good to know

- Linux binaries are built on Ubuntu 22.04 so they load on current and older distributions without requiring a newer glibc.
- macOS builds are not notarised: the first time, right-click the plugin or the app and choose Open, or allow it in System Settings > Privacy & Security.