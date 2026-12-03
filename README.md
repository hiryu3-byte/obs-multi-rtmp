# obs-multi-rtmp — Multiple RTMP Output for OBS Studio

[Homepage](https://sorayuki.github.io/obs-multi-rtmp)

Stream to several platforms at once from a single OBS Studio instance. The plugin adds a
**Multiple output** dock where each streaming target (RTMP, SRT/RIST or WebRTC/WHIP) can
either reuse OBS's own streaming/recording encoder or run its own scene, resolution,
encoder and audio track. Targets can start and stop together with OBS's main stream, and
there are hotkeys for starting/stopping all targets.

**Requires OBS Studio 33.0 or newer.** Builds for OBS 33 will not load in OBS 32 or older
(OBS refuses plugins built against a newer libobs). Use an older release for older OBS.

## Announcement

This plugin is free. The author does not charge for it. Someone has been reselling it
online; please don't buy it. If you paid for it, ask the seller for a refund.

## Install

Download the latest package from the
[releases page](https://github.com/sorayuki/obs-multi-rtmp/releases/).

### Windows

**Installer:** run `obs-multi-rtmp-*-windows-x64-Installer.exe` and keep the default
folder (`C:\ProgramData\obs-studio\plugins`). Run the installer again and choose **No** to
uninstall.

**Zip:** extract the zip into `C:\ProgramData\obs-studio\plugins` so that you end up with:

```
C:\ProgramData\obs-studio\plugins\obs-multi-rtmp\obs-multi-rtmp.dll
C:\ProgramData\obs-studio\plugins\obs-multi-rtmp\data\...
```

`ProgramData` is hidden by default — type `%ProgramData%` into Explorer's address bar.

> **Upgrading from an older version?** OBS 33 changed where plugins live. Delete any old
> copies so OBS doesn't flag them as *Legacy* in **Tools → Plugin Manager**:
> - `C:\ProgramData\obs-studio\plugins\obs-multi-rtmp\bin\` (old installer layout — the new installer removes this for you)
> - `C:\Program Files\obs-studio\obs-plugins\64bit\obs-multi-rtmp.dll` and
>   `C:\Program Files\obs-studio\data\obs-plugins\obs-multi-rtmp\` (old portable zip layout)

### macOS

Run the `.pkg`, or copy `obs-multi-rtmp.plugin` into
`~/Library/Application Support/obs-studio/plugins/`.

### Linux

- **Ubuntu 26.04 (.deb):** `sudo apt install ./obs-multi-rtmp-*.deb`.
  Files go to `/usr/lib/<arch>/obs-modules/plugins/` and
  `/usr/share/obs/obs-modules/plugins/obs-multi-rtmp/`.
- **Per-user (.tar.xz or self-built):** place the files as
  `~/.local/share/obs-studio/plugins/obs-multi-rtmp/obs-multi-rtmp.so` and
  `~/.local/share/obs-studio/plugins/obs-multi-rtmp/data/`.
- **Flatpak:** see [FLATPAK.md](FLATPAK.md).

Ubuntu 24.04 is no longer supported by OBS Studio 33.

## FAQ

**The Multiple output dock disappeared and *Docks → Reset Docks* doesn't bring it back.**

Check **Docks → Multiple output** first. If it's still missing:

1. Close OBS.
2. Open `%APPDATA%\obs-studio` (Windows), `~/Library/Application Support/obs-studio`
   (macOS) or `~/.config/obs-studio` (Linux).
3. Open `user.ini` (or `global.ini` on older installs) in a text editor.
4. Delete the line that starts with `DockState=` and save.

**How do I confirm the plugin loaded?** Open **Help → Log Files → View Current Log** and
search for `obs-multi-rtmp`, or check **Tools → Plugin Manager**.

## Donate

If you find this tool useful and want to donate, here is the link. Donations are not a
channel for feature requests.

- [PayPal](https://paypal.me/sorayuki0)

## Build

This project is based on
[obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate); see it for
details. In short:

```sh
# Windows (Visual Studio 2022 or newer)
cmake --preset windows-x64
cmake --build --preset windows-x64 --config RelWithDebInfo

# macOS (Xcode)
cmake --preset macos
cmake --build --preset macos --config RelWithDebInfo

# Linux (needs OBS 33 development files, e.g. libobs-dev on Ubuntu 26.04)
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64
```

On Windows and macOS, configuring downloads OBS Studio 33.0.3 sources plus the matching
obs-deps and Qt packages listed in `buildspec.json`. If the OBS source hash in
`buildspec.json` is empty, CMake prints the downloaded file's SHA-256 as a warning — paste
it into `buildspec.json` to pin it.
