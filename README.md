# Prince of Persia Remastered

An unofficial remaster built on [SDLPoP](https://github.com/NagyD/SDLPoP). Play the original adventure with six graphics styles and switch between them with **F8**.

## Downloads

| Platform | Download | Start |
| --- | --- | --- |
| Windows x64 | [v1.0.6 ZIP](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.0.6/prince-of-persia-remastered-v1.0.6-windows-x86_64.zip) | Extract and open `prince.exe` |
| Linux x64 | [v1.0.6 tar.gz](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.0.6/prince-of-persia-remastered-v1.0.6-linux-x86_64.tar.gz) | Extract and run `./prince` |
| macOS Apple Silicon | [v1.0.6 DMG](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.0.6/prince-of-persia-remastered-v1.0.6-macos-arm64.dmg) | Drag the app to Applications |

[v1.0.6 release notes](https://github.com/The-Alok/prince-of-persia-remastered/releases/tag/v1.0.6) · [v1.0.6 SHA-256 checksums](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.0.6/SHA256SUMS-v1.0.6.txt)

## Graphics packs

**DOS Classic** is included and works offline. For another look, open **Graphics Packs**, select a preview, then choose **Download & install → Use this pack**.

![The launcher previews Sands Reimagined and lists all six graphics packs, with DOS Classic active](doc/images/graphics-manager.png)

| Pack | Style |
| --- | --- |
| **DOS Classic** | Original DOS pixel art |
| **Macintosh Classic** | Native 640×400 Macintosh artwork |
| **SNES Crimson** | Console artwork with a red-clad Prince |
| **SNES Emerald** | Console artwork with a green-clad Prince |
| **SNES Midnight** | Dark blue dungeons and deeper shadows |
| **Sands Reimagined** | Redrawn characters, torchlit stone and Persian palace halls |

<details>
<summary>Compare dungeon and palace screenshots</summary>

| Graphics pack | Dungeon | Palace |
| --- | --- | --- |
| **Macintosh Classic** | ![Macintosh Classic dungeon](doc/images/gameplay-level1-mac.png) | ![Macintosh Classic palace](doc/images/gameplay-mac.png) |
| **DOS Classic** | ![DOS Classic dungeon](doc/images/dos-dungeon.png) | ![DOS Classic palace](doc/images/dos-palace.png) |
| **SNES Crimson** | ![SNES Crimson dungeon](doc/images/crimson-dungeon.png) | ![SNES Crimson palace](doc/images/crimson-palace.png) |
| **SNES Emerald** | ![SNES Emerald dungeon](doc/images/emerald-dungeon.png) | ![SNES Emerald palace](doc/images/emerald-palace.png) |
| **SNES Midnight** | ![SNES Midnight dungeon](doc/images/midnight-dungeon.png) | ![SNES Midnight palace](doc/images/midnight-palace.png) |
| **Sands Reimagined** | ![Sands Reimagined dungeon](doc/images/sands-dungeon.png) | ![Sands Reimagined palace](doc/images/sands-palace.png) |

</details>

<details>
<summary>Offline packs and launcher settings</summary>

Download a `.ppr` from the [graphics library](https://prince-remastered-packs.pages.dev/) and place it beside the launcher. On macOS, use `~/Library/Application Support/PrinceRemastered/` after first launch. Reopen **Graphics Packs** and choose **Install local file**.

**Macintosh Classic setup** can also import a compatible Macintosh colour game disk. Hold **Shift** at startup to reopen a skipped launcher.

</details>

<details>
<summary>Controls and platform notes</summary>

Use **arrows** to move, jump and crouch. Hold **Shift** to grab, step carefully or use the sword. **Esc** opens settings, **F6/F9** save and load, **F7** changes filters and **F8** cycles installed packs.

Linux needs SDL2, SDL2_image, OpenSSL and curl. On Debian or Ubuntu, install `libsdl2-2.0-0 libsdl2-image-2.0-0 libssl3 curl`. The macOS app is ad hoc signed and has not been notarized.

</details>

[Build from source](doc/BUILD.md) · [Report an issue](https://github.com/The-Alok/prince-of-persia-remastered/issues) · [Credits](CREDITS.md) · [GPL-3.0-or-later](COPYING)

Original game by Jordan Mechner. Based on Dávid Nagy’s SDLPoP. Original artwork and game data belong to their respective owners.
