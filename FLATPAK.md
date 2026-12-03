# Building and installing OBS Multi RTMP as a Flatpak

This document explains how to build this repository as an OBS Studio Flatpak plugin
extension and produce a single-file bundle that can be installed with `flatpak install`.
The steps were originally verified on 2026-07-31 under openSUSE Tumbleweed x86_64 in WSL2
(against OBS 32.2.1); the manifest has since been updated for OBS Studio 33.

## How official OBS is built

The OBS sources maintain the Flatpak manifest in
[`build-aux/com.obsproject.Studio.json`](https://github.com/obsproject/obs-studio/blob/master/build-aux/com.obsproject.Studio.json).
Key settings as of OBS 33:

- The app ID is `com.obsproject.Studio`.
- The base runtime and SDK are `org.freedesktop.Platform//26.08` and
  `org.freedesktop.Sdk//26.08`. `26.08` is the Freedesktop runtime branch, not an OBS
  version (OBS 32 used `25.08`).
- OBS declares the `com.obsproject.Studio.Plugin` extension point rooted at
  `/app/plugins`, with versions `stable;test`.
- Each plugin extension gets its own subdirectory. OBS merges its
  `lib/obs-modules/plugins` and `share/obs/obs-modules/plugins` (OBS 33 layout) as well as
  the legacy `lib/obs-plugins` and `share/obs/obs-plugins` into the app-visible tree, and
  adds `lib` to the library search path.
- Official OBS is compiled with CMake/Ninja inside the Flatpak sandbox, with OBS's
  dependencies and Qt shipped in the app/runtime.

Existing Flathub plugins (for example
[`AitumMultistream`](https://github.com/flathub/com.obsproject.Studio.Plugin.AitumMultistream))
follow the same pattern: `com.obsproject.Studio//stable` as runtime, the matching
Freedesktop SDK for compiling, and `build-extension: true`. This project is therefore
packaged as a plugin extension rather than as another copy of the OBS app.

This repository's manifest is
`flatpak/com.obsproject.Studio.Plugin.MultiRTMP.yml`; the extension ID is
`com.obsproject.Studio.Plugin.MultiRTMP` and the install prefix is
`/app/plugins/MultiRTMP`. The manifest sets `CMAKE_INSTALL_LIBDIR=lib` so the plugin ends
up in `lib/obs-modules/plugins` as the extension point expects, rather than the multiarch
directory used by the Ubuntu .deb.

## Preparing openSUSE WSL

Install the tools as root:

```powershell
wsl -u root -e zypper --non-interactive install flatpak flatpak-builder git cmake ninja
```

Some minimal openSUSE WSL root filesystems have no `/etc/mtab`, which makes
`flatpak-builder` fail while cleaning up `rofiles-fuse`. If the file is missing, add the
standard link:

```powershell
wsl -u root -e sh -lc 'test -e /etc/mtab || ln -s /proc/self/mounts /etc/mtab'
```

Add the user-level Flathub remote and install official OBS:

```powershell
wsl -e sh -lc 'flatpak --user remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo'
wsl -e sh -lc 'flatpak --user install -y flathub com.obsproject.Studio'
```

`flatpak-builder --install-deps-from=flathub` installs the missing
`org.freedesktop.Sdk//26.08` automatically from the manifest. OBS and the SDK must stay on
the same base runtime branch; when OBS moves to a new branch, update `sdk` in the plugin
manifest too.

## Building the bundle

Run the script in the repository from Windows PowerShell:

```powershell
wsl -e bash /mnt/d/dev/obs-dev/obs-multi-rtmp/flatpak/build.sh
```

The script:

1. Checks the local remote list for the user-level Flathub remote and only adds it if
   it's missing.
2. Compiles the local sources inside the Flatpak SDK sandbox.
3. Exports a temporary OSTree repository into the WSL user cache.
4. Produces the single-file bundle `release/obs-multi-rtmp.flatpak`.

The temporary build/state/OSTree repo lives in `~/.cache/obs-multi-rtmp-flatpak` inside
WSL and can be deleted wholesale before rebuilding. Don't put these directories under
`/mnt/c` or `/mnt/d`: flatpak-builder's `rofiles-fuse` can't mount on WSL DrvFS. The final
bundle goes into the `release` directory, which `.gitignore` already excludes.

## GitHub Actions build

`flatpak-build` in `.github/workflows/build-project.yaml` is a separate job, not part of
the native Ubuntu package matrix. It runs in Flathub's privileged `freedesktop-26.08`
container and uses the `flatpak-github-actions/flatpak-builder` action pinned to a fixed
commit to build this manifest.

The action detects `build-extension: true` in the manifest, builds a plugin-extension
bundle with `--runtime`, and uploads a workflow artifact named
`obs-multi-rtmp-<version>-flatpak-x86_64-<commit>`.

For tag builds, `.github/workflows/push.yaml` downloads that artifact, adds the
`.flatpak` to `CHECKSUMS.txt`, and attaches it to the draft GitHub Release. A plain
workflow dispatch only produces the Actions artifact and doesn't create a release.

## Installing and updating the plugin

Install a freshly built bundle:

```powershell
wsl -e flatpak --user install -y /mnt/d/dev/obs-dev/obs-multi-rtmp/release/obs-multi-rtmp.flatpak
```

Reinstall over it after rebuilding:

```powershell
wsl -e flatpak --user install --reinstall -y /mnt/d/dev/obs-dev/obs-multi-rtmp/release/obs-multi-rtmp.flatpak
```

Check OBS and the plugin extension:

```powershell
wsl -e flatpak --user info com.obsproject.Studio
wsl -e flatpak --user info com.obsproject.Studio.Plugin.MultiRTMP
wsl -e flatpak --user list --runtime
```

If WSLg is available you can run:

```powershell
wsl -e flatpak run com.obsproject.Studio
```

Search for `obs-multi-rtmp` in OBS's **Help → Log Files → View Current Log** to confirm
that the library and locale files were loaded.

## Results of the original verification (OBS 32.2.1)

- Official `com.obsproject.Studio` version: `32.2.1`.
- Plugin ref: `runtime/com.obsproject.Studio.Plugin.MultiRTMP/x86_64/stable`.
- Plugin extension commit:
  `bae08da49d950dcb900ae5d0d353e558531bbb80c1078eb9994d5c0b4a970bba`.
- Bundle: `release/obs-multi-rtmp.flatpak`, about 3.1 MB; about 13.6 MB once installed.
- Bundle SHA-256:
  `ACFEA2C23D1392E99D8C723D9F254246104FBBCD3CAA4EC7289C728F32DB908C`.
- `appstreamcli validate --no-net` passed.
- `ldd` inside the sandbox showed no missing dependencies; libobs, obs-frontend-api and
  Qt6 all resolved from the official OBS runtime's `/app/lib`.
- After a time-limited OBS launch, the log listed
  `com.obsproject.Studio.Plugin.MultiRTMP`, loaded `obs-multi-rtmp.so`, reported plugin
  version `0.7.4.0`, and reached `Startup complete`.

These results have not yet been repeated against OBS 33.

## Changes needed for publishing

The current manifest uses a `type: dir` source that reads the working tree, which suits
local development and bundle builds. For a Flathub submission, switch the source to a Git
source pinned to a `tag` and `commit`, and keep the release version and date in
`flatpak/com.obsproject.Studio.Plugin.MultiRTMP.metainfo.xml` in sync with the official
release. Flathub usually also needs a separate packaging repository and a `flathub.json`
whose `only-arches` matches the architectures that were actually tested.
