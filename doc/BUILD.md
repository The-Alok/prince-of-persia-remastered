# Build and test

## Linux

The Linux build uses a C compiler, make, pkg-config, SDL2, SDL2_image,
OpenSSL development headers and the system curl command for optional downloads. On Debian/Ubuntu:

```sh
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-image-dev libssl-dev curl
make -C src -j2 CC=/usr/bin/gcc
./prince
```

## Windows

Windows can be built with MinGW in an MSYS2 MINGW64 shell, or cross-compiled
with the extracted Fedora MinGW toolchain:

```sh
python tools/release/build_windows.py
# Or, from Linux:
python3 tools/release/build_windows.py --toolchain .build/toolchain \
  --sdl2 .build/SDL2-2.32.10/x86_64-w64-mingw32 --output .build/windows-release
```

The Windows script keeps its objects separate from Linux and copies the
runtime DLL dependency closure, PNG codec and applicable SDL3 compatibility
runtime. See its docstring for prerequisites.

## macOS on Apple Silicon

Install the Xcode command line tools, then run the following from the project root.

```sh
brew install pkgconf sdl2 sdl2_image sdl3 dylibbundler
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
For a reviewed new revision, use `--update-catalog`, rebuild the launcher
and test with `python3 tools/test_launcher.py --local-packs <directory>`.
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
