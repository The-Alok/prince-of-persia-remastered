# Credits

## Prince of Persia Remastered

Independent project maintained by [The-Alok](https://github.com/The-Alok).
This is a modified version of SDLPoP with a custom native Macintosh graphics
renderer, composition fixes, platform builds and reference audits. SDLPoP
remains the engine and gameplay foundation.

## SDLPoP engine

[Dávid Nagy (NagyD)](https://github.com/NagyD/SDLPoP) created SDLPoP. Thanks to
all SDLPoP contributors, including Falcury for SDL2, replays, quicksave, menus
and other features. The complete upstream documentation/contributor list is
preserved in [README.upstream.md](README.upstream.md). Original copyright and
license notices remain in the sources; see [COPYING](COPYING).

## PSP port and graphics-pack reference

[chanunnaki's SDLPoP-PSP](https://github.com/chanunnaki/SDLPoP-PSP) supplied the
PSP graphics-pack implementation/reference used during this project's earlier
work. Credit to chanunnaki for the enhanced PSP port and pack integration, and
to striga and sharkwouter for the earlier PSP scaffolding.

The pack integration is separate from authorship of the artwork. The PSP
project identifies these graphics sources:

- **SNES Crimson / SNES Emerald**: based on the former SNES Alt pack, sourced from Maurice
  Kaltofen (mk1995)'s SNES-PC-set. SNES Crimson additionally uses this project's Prince
  recolouring.
- **SNES Midnight**: former SNES pack, sourced from KJ's SNES Remnants. The referenced
  credits also acknowledge brain, PoP_MoreSNES, Total Pack 3.0, tV2 and programmer.
- **Macintosh Classic**: original Macintosh artwork and SHPD origins from the
  Macintosh game; original palette/drawing data was checked against the supplied
  source disk. The renderer work here does not claim authorship of that artwork.

See the [PSP project's graphics credits](https://github.com/chanunnaki/SDLPoP-PSP#graphics-packs--custom-level-authors)
for its full attribution and mod references.

## Original game and libraries

Prince of Persia was created by **Jordan Mechner**. Credit to the original
Prince of Persia teams, including the Macintosh artwork/port contributors.
This is an unofficial fan project.

SDLPoP source is GPL-3.0-or-later. Game artwork and other original game data
retain their original ownership; this project does not relicense them. SDL,
SDL_image, Nuked OPL3 and stb_vorbis retain their own notices and licenses.
Windows downloads include notices for their bundled runtime libraries.

## Project and library acknowledgements

This remaster was created with AI assistance from **ChatGPT and Codex**, including
help with coding, debugging, testing and documentation. **The-Alok** directed
development and playtested the game. Original game artwork and upstream code
remain credited to their respective creators below.

Earlier platform ports also credit **PSPDEV, samo79, BeWorld, Capehill and the
SDL2 AmigaOS4 contributors, salass00, kas1e, guillaume**, and **os4coding.net**.

The launcher uses Liberation Sans and Serif under the [SIL Open Font License](doc/images/launcher-type.LICENSE).

Smooth HQ implements the [Scale3x algorithm](https://www.scale2x.it/algorithm)
from the Scale2x project by Andrea Mazzoleni. The four picture-filter styles
were referenced against the user-supplied PoP2 Mac build; its code and game
assets are not bundled with this project.

The built-in StuffIt decoder adapts routines from **libxad** by Dirk Stöcker,
Dik T. Winter and Matthew T. Russotto, under LGPL-2.1-or-later. Its original
notices, corresponding source and local changes are in
[`src/third_party/libxad/`](src/third_party/libxad/); downloads include the license.

Source is **GPL-3.0-or-later**; see [COPYING](COPYING) and the original copyright
and license notices preserved in the source files. Original game artwork and
other game data retain their original ownership; this project does not
relicense them.

[SDL (Simple DirectMedia Layer)](https://www.libsdl.org/) is distributed under
the [zlib license](https://www.zlib.net/zlib_license.html). SDL_image, Nuked OPL3
and stb_vorbis retain their own notices and licenses. Windows downloads include
notices for their bundled runtime libraries.
