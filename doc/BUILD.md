# Build and test

## Launcher updater

Use Go 1.25 or newer on the build machine. Players do not need Go. With Go
on PATH, `make -C src -j2` builds the native helper as well. Without it the
development build can still run the game. Packaging always builds the helper.
Run `./prince --updates` for the launcher update screen. Source checkouts can
check versions and update artwork. Only packaged games can replace binaries.

For stable releases, increase REMASTERED_VERSION, build each platform, and
publish the normal versioned tar.gz, ZIP and DMG together as a stable GitHub
release. The helper reads the repository's latest release over HTTPS. It
requires a matching platform filename, size and GitHub SHA-256 asset digest.
The digest is supplied by GitHub. There is no separate publisher signature.
Keep the existing names and the packaged `runtime/version.txt` file.

The helper stages files on the same filesystem, checks the staged launcher
and engine with `--version`, then asks the launcher for permission to commit.
It restores replaced files in reverse order on installation errors. Keep the
game in a user-writable directory. On macOS the updated copy is in Application
Support and a version check prevents the app from reinstalling an older copy.
On Windows the temporary helper waits for the launcher to exit.

To test the update process with disposable profiles, use the following from
the project root. Set the two absolute paths to freshly packaged archives.

```sh
export PPR_TEST_ARCHIVE=/path/to/linux-release.tar.gz
export PPR_TEST_ZIP=/path/to/windows-release.zip
(cd tools/updater && CGO_ENABLED=0 go test -count=1 -v .)
python3 tools/test_launcher.py --output .build/launcher-tests --local-packs /path/to/staged-packs
```

## Linux

The Linux build uses a C compiler, make, pkg-config, SDL2, SDL2_image,
OpenSSL development headers and either the Go helper or curl for pack downloads. On Debian/Ubuntu:

```sh
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-image-dev libssl-dev curl
make -C src -j2 CC=/usr/bin/gcc
./prince
```

### Portable Linux release

Use Debian 12 x86-64 with the development packages above plus libpng-dev,
zlib1g-dev, binutils and Go. The portable build uses Steam Linux Runtime
**scout**'s SDL2 classic library, which loads platform drivers on demand.
Point `--scout` at its `steam-runtime/usr` if Steam is installed elsewhere.
Unpack the official SDL2_image 2.8.12 source archive from libsdl.org. Only
PNG and BMP codecs are enabled. Do not copy the development binaries into
the release.

```sh
python3 tools/release/build_linux.py --sdl-image .build/SDL2_image-2.8.12
python3 tools/release/build_release.py --platform linux --local --output .build/preview
```

A Debian 12 sysroot is also supported with `--sysroot`. Use relative loader
symlinks inside the sysroot. Supply `--apache-license` if the build host
stores the Apache 2.0 license elsewhere. The packager rejects unresolved
libraries, host SDL or crypto dependencies, and glibc requirements newer
than 2.36. Check the archive on hardware separately. Omit `--local` only
for a release built from its matching commit.

## Windows

Windows can be built with MinGW in an MSYS2 MINGW64 shell, or cross-compiled
with the extracted Fedora MinGW toolchain:

```sh
python tools/release/build_windows.py
# Or, from Linux:
python3 tools/release/build_windows.py --toolchain .build/toolchain \
  --sdl2 .build/SDL2-2.32.10/x86_64-w64-mingw32 --output .build/windows-release
```

Package with `python3 tools/release/build_release.py --platform windows --windows-runtime .build/windows-release/runtime --local --output .build/preview` for the cross-build above.

The Windows script keeps its objects separate from Linux and copies the
runtime DLL dependency closure, PNG codec and applicable SDL3 compatibility
runtime. See its docstring for prerequisites.

## macOS on Apple Silicon

Install the Xcode command line tools, then run the following from the project root.

```sh
brew install go pkgconf sdl2 sdl2_image sdl3 dylibbundler
bash tools/release/build_macos_dmg.sh
```

## Graphics packs

Maintainers with all five optional packs installed can run
`python3 tools/release/stage_graphics_pages.py` to create a fresh upload
directory and check the launcher catalog. Only deploy the directory printed
by that command. Keep existing download paths available to older launchers.
Supply the original v1.1.1 add-on with `--previous-sands PATH` if it is
not cached in `.build/pack-manager/live-sands-time.ppr`. Supply the v1.1.2/v1.1.3 add-on
with `--standing-sands PATH` if it is not cached in
`.build/pack-manager/standing-sands-time.ppr`. The staging script checks the
[v1.1.1](https://prince-remastered-packs.pages.dev/23813cbba19a/sands-time.ppr)
and [v1.1.2/v1.1.3](https://prince-remastered-packs.pages.dev/7f5281fbb20c/sands-time.ppr)
downloads against their published SHA-256 hashes and preserves both paths.
For a reviewed new revision, use `--update-catalog`. This regenerates both
`src/pack_downloads.inc` and `tools/updater/packs.json`, including the prior
output hashes. Keep the DOS base and pack IDs stable. Test with
`python3 tools/test_launcher.py --local-packs <directory>`. Preserve older
hosted add-ons, deploy the new content-addressed files first, then publish
the reviewed catalog files on master. Launchers fetch packs.json from the
repository independently of game releases. Keep incompatible format changes
off this feed. Only publish artwork that works with all clients using it.
After publishing, run `python3 tools/test_launcher.py --live-packs`.

The display shortcut test needs at least two installed packs. The full renderer
suite uses local Macintosh artwork. Install the three SNES packs before running
the lifecycle tests.

<details>
<summary>Optional Macintosh renderer tests</summary>

Developers can still use `tools/build_mac_graphics_pack.py` for a manual import.
HQX/SIT/ISO developer imports use the built native launcher; raw HFS imports
remain available through the independent Python reader. The format/safety tests do not
require game assets:

```sh
python3 tools/test_mac_disk_import.py
python3 tools/test_mac_archives.py
python3 tools/test_launcher.py
# After building, with locally generated Macintosh resources:
python3 tools/mac_native_renderer/test_display_controls.py
```

For image/renderer regression, install Pillow and generate private fixtures
from your disk into the initially empty, Git-ignored `tools/mac_reference/`
directory. This also generates the optional Mac pack:

```sh
python3 -m pip install Pillow
python3 tools/build_mac_graphics_pack.py "/path/to/PoP1.dsk" \
  --test-assets tools/mac_reference
make -C src -j2 CC=/usr/bin/gcc
python3 tools/mac_native_renderer/test_climb_overlay.py \
  --floors --architecture --palace --props --combat --world --ui --cutscenes
```

Existing nonempty fixture directories are not overwritten. These local files
contain extracted game resources and must not be committed or redistributed.

</details>
