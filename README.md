# Prince of Persia Remastered

Play Jordan Mechner’s original adventure with six graphics styles, modern saves and optional assists. This unofficial fan project builds on [SDLPoP](https://github.com/NagyD/SDLPoP).

**[Download v1.2.0](#downloads)** · [Choose a graphics pack](#graphics-packs) · [Controls and settings](#player-guide) · [Report a bug](https://github.com/The-Alok/prince-of-persia-remastered/issues)

![Dungeon and palace scenes cycling through Sands Reimagined, DOS Classic, Macintosh Classic, SNES Crimson, SNES Emerald and SNES Midnight](doc/images/packs.gif)

**Press F8 to switch looks during play.** DOS Classic works offline. Install any of the five optional styles from **Graphics Packs** in the launcher.

## Features

- **Six graphics packs** including a native 640×400 Macintosh renderer and Sands Reimagined. Press **F7** to change filters.
- **Five ways to play** from the original one-hour Classic run to untimed Adventure, 45-minute Hardcore, Remastered and Custom.
- **Save and resume** with six thumbnail slots, a rolling level autosave, quicksave and Continue in supported modes.
- **Practice difficult jumps** with optional rewind and instant retry in Remastered and Adventure.
- **Find your way** with an explored-room map (**M**) and a guide that adapts to your current move (**F1**).
- **Play from the couch** with controller navigation in the launcher, main menu and pause menu, remappable buttons and automatic pause on disconnect.
- **Set the atmosphere** with torchlight, shifting shadows, dust, embers, water drops, sunbeams and directional environmental audio.
- **Race all 14 levels** in time trials, earn medals, track personal bests and unlock 12 achievements.

## Downloads

| Platform | Download | Start |
| --- | --- | --- |
| Windows x64 | [v1.2.0 ZIP](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.2.0/prince-of-persia-remastered-v1.2.0-windows-x86_64.zip) | Extract and open `prince.exe` |
| Linux x64 | [v1.2.0 tar.gz](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.2.0/prince-of-persia-remastered-v1.2.0-linux-x86_64.tar.gz) | Extract and run `./prince` |
| macOS Apple Silicon | [v1.2.0 DMG](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.2.0/prince-of-persia-remastered-v1.2.0-macos-arm64.dmg) | Drag the app to Applications |

[v1.2.0 release notes](https://github.com/The-Alok/prince-of-persia-remastered/releases/tag/v1.2.0) · [v1.2.0 SHA-256 checksums](https://github.com/The-Alok/prince-of-persia-remastered/releases/download/v1.2.0/SHA256SUMS-v1.2.0.txt)

## Launcher updates and Steam Deck

**Starting with v1.2.0** the launcher checks for a newer stable game release and updated artwork when it opens. If you use v1.1.7 or earlier, install v1.2.0 once to get the updater. Back up your existing folder before upgrading.

- Select **Updates** or press **U** to see downloads and sizes. Select a row, choose **Update game** or **Update pack**, then confirm. A game update restarts the launcher. A pack update keeps the current selection.
- On a controller, use the shoulders to change tabs, Up and Down to choose, and Select to confirm. Hold the left shoulder or Shift during startup if you normally skip the launcher.
- You can play while offline. **Check again** retries when you reconnect. Updates keep saves, settings, mods, replays and optional packs. Only recognized older artwork is eligible for replacement. DOS Classic comes with game updates.
- **Steam Deck** — In Desktop Mode, extract the entire v1.2.0 Linux archive into a writable folder under Home. Add the extracted `prince` executable as a non-Steam game. Leave forced Proton compatibility off. Keep the `runtime` folder beside `prince`. SDL2, SDL2_image, libpng, zlib, OpenSSL's crypto library and the download client are included. No package manager or system changes are needed.

## Graphics packs

**New in v1.2.0** — Sands Reimagined gives the Shadow a charcoal and gold appearance, keeps reflections inside the mirror, and improves climbing, footing and sword placement. Dynamic Character Shadows are enabled by default on fresh installations.

**Sands Reimagined** — Parries light both fighters, sword blades reflect light, and hits produce a short burst of blood. Look for lit storage cells, casks and pottery in the dungeons, a gold-framed mirror in Level 4 and corrected flames in the Princess’s room. These effects apply automatically. The existing flashing preference still controls flash intensity.

**[Download Sands Reimagined](https://prince-remastered-packs.pages.dev/fac0108b4a7f/sands-time.ppr)** or install it through **Graphics Packs**. If you installed the artwork from v1.1.5 through v1.1.7, keep it. The new visuals come with the game.

**Updating Sands Reimagined** — In v1.2.0, go to **Updates → Sands Reimagined → Update pack**. The launcher recognizes the original v1.1.1 through v1.1.4 artwork even if an older offline add-on is still present.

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

Use **arrows** to move, jump and crouch. Hold **Shift** to grab, step carefully or use the sword. **Esc** opens the pause menu, **F6** quicksaves, holding **F9** quickloads, **F7** changes filters and **F8** cycles installed packs.

The older v1.1.7 Linux archive relies on system libraries. The portable v1.2.0 build includes its own libraries. The macOS app is ad hoc signed and has not been notarized.

</details>

## Player guide

The defaults below apply to a fresh installation of v1.2.0. Existing settings may carry over when you upgrade.

<details>
<summary>Menus, maps, time trials, achievements and controls</summary>

### Menus

Choose **Play game** in the launcher to open the main menu. **New game** opens the gameplay preset picker. **Extras → Original intro** plays the classic title sequence. To start with the intro every time, turn off **Settings → General → Show main menu on launch**. The former info screen preference carries over.

Navigate with arrows and Enter, a mouse, or a gamepad. Use Esc to go back. **Esc** during play shows the level, time and health. The pause menu asks before restarting the level or returning to the main menu. The original keyboard shortcuts still work directly. **Save & load** groups manual and quick saves. Choose **Main menu** on pause to return to the title screen. **Quit game** is available there.

While paused, open **Settings → Visuals** to see changes in the room on the right. Effects animate without advancing the player, enemies or timer. The main menu shows help instead because no room is loaded. Hardware acceleration takes effect after a restart. Fades appear at transitions.

### How to play

Choose **Extras → How to play** from the main or pause menu. During play, **F1** pauses and opens the guide. It starts on **Ledges** when falling or hanging and **Sword fighting** with a drawn sword. Otherwise it opens **Movement**. Use Left and Right, the D-pad or the clickable tabs. **Esc** or the controller Back action returns to the menu.

The guide shows your current controls. When several gamepad buttons perform the same action, it shows one binding. Arrow keys and Shift remain available alongside custom keyboard controls. If you assign F1 to a gameplay action, use the pause menu to open the guide.

### Exploration map

Press **M** while playing or choose **Exploration map** from the pause menu. The map pauses play. Press **M** again to resume or **Esc** to go back. When the route extends beyond the neighboring rooms, press **Enter** or the controller Select button to switch between **Nearby** and **Overview**.

The gold diamond marks your approximate position. Teal lines connect rooms you have traveled between. They show your route, even if a gate has since closed. The map shows only rooms you have entered on this level and omits guards, items and trap markers.

Discoveries survive level retries and rewind. Starting a new level clears the map. Manual slots, quicksaves and level autosaves restore the discoveries from the moment of the save. Older saves start with only your current room marked. The map is unavailable during replay playback and recording.

### Time trials

Choose **Time trials** from the main menu to race any of the 14 original levels. Use the arrow keys, D-pad or mouse to choose a level. The selector shows your best time and the gold, silver and bronze targets. Meet or beat a target to earn its medal. The targets are provisional pending playtesting.

Each attempt starts with three health points and the usual equipment for the level. Trials use the Adventure movement rules. The stopwatch counts simulation time, including the slower combat frames. Loading, pauses, cutscenes and waiting after death do not add time. **F4** restarts from the level entrance at any time. On a controller, use **Pause → Retry trial** or the assigned Retry button.

After finishing, compare your time with your previous best and choose **Retry** or **Choose level**. You can also switch levels from pause. Trial times are saved separately in `PPR-TRIALS.DAT`. Trials leave campaign slots, statistics and achievements untouched. Saves, rewind, checkpoints and level skips are disabled during attempts.

### Statistics

Open **Extras → Statistics** from the main or pause menu. Use Left and Right, the D-pad or the tabs to switch pages.

- **Lifetime totals** shows active play time, unique rooms explored, level clears, enemies defeated, potions collected and deaths. Revisiting the same room in a level counts once. Repeating other actions after a retry, load or rewind adds to the totals.
- **Level records** shows the number of rooms visited and your fastest full clear for each of the 14 levels. A dash means no eligible time yet. Start at the beginning of the level and finish without loading, rewinding or using a checkpoint start. Skipping a level does not count as a clear.

Time follows the game's simulation speed, including slower combat ticks. Pausing, cutscenes and waiting after death add no time. Demos, cheats, replay playback and recording are excluded.

Tracking starts with this build. The game saves `PPR-STATS.DAT` alongside your saves, separately from individual slots. All presets share records for the same levelset. Custom levelsets have separate records. If a file is damaged or incompatible, the game leaves it untouched and displays a warning.

### Achievements

Choose **Extras → Statistics → Achievements** from the main or pause menu. Press **Enter** twice from Lifetime totals to reach the gallery. Browse the 12 badges with the arrow keys, D-pad or mouse. Three secret badges reveal their names and requirements once earned.

Progress comes from your existing statistics for this levelset. Earned badges appear in colour. New unlocks briefly appear opposite the player during gameplay. Turn off **Settings → General → Achievement alerts** to keep earning badges silently.

### Keyboard and gamepad

Open **Settings → Controls**. Press **Tab**, use either controller shoulder button or click the tabs to switch devices. On Keyboard, press Enter to rebind a control on the left. The right column lists shortcuts. On Gamepad, use Up or Down to choose a button and Left or Right to change its action. The last row restores the button bindings. The D-pad, Start and menu controls stay fixed.

| Action | Keyboard | Xbox / generic | PlayStation | Switch |
| --- | --- | --- | --- | --- |
| Move | Arrows or WASD | D-pad / stick | D-pad / stick | D-pad / stick |
| Jump / select in menus | Up or W / Enter | A | Cross | B |
| Crouch / back in menus | Down or S / Esc | B | Circle | A |
| Grab, careful step, sword | Shift | X or RT | Square or R2 | Y or ZR |
| Retry after death or restart a trial | F4 | Y | Triangle | X |
| Rewind | F5 | LT | L2 | ZL |
| Quicksave | F6 | RB | R1 | R |
| Quickload (hold 0.75 s) | F9 | LB | L1 | L |
| Next filter | F7 | L3 | L3 | L3 |
| Next graphics pack | F8 | R3 | R3 | R3 |
| Pause | Esc or Backspace | Start | Options | + |

**Q / E** jump left and right. L3 and R3 mean clicking the corresponding stick. In the launcher, the west face button continues, the north button toggles Skip launcher and the shoulders switch tabs.

Hold the left shoulder button at startup to reopen a skipped launcher. Use the D-pad or left stick to navigate. In Graphics Packs, up and down choose a pack and left and right change the preview. The Windows file picker for optional Macintosh imports may need a mouse or keyboard.

During play, press Start to pause. Disconnecting the active gamepad opens the pause menu. Reconnect and press a direction or use the keyboard to resume. SDL identifies the controller family for on-screen labels. Unrecognized layouts use Xbox labels.

### Gameplay presets

| Preset | Clock | Rules |
| --- | --- | --- |
| Classic | 60 minutes | Original behavior. Ctrl+G saves progress on eligible levels. Ctrl+L from the main menu restores it. |
| Remastered | 60 minutes | Recommended. Selected fixes, original movement, manual saves, quicksaves and level autosaves. Uses your quickload penalty preference. |
| Adventure | No deadline | Counts elapsed time. Remastered saves and fixes, with no quickload penalty. |
| Hardcore | 45 minutes | Remastered fixes. No saves, loads or level skips. Level retries are allowed. |
| Custom | Your choice | Uses your existing Gameplay and Mods settings. |

To change the rules, start a new game. The four named presets leave your Custom settings intact. Graphics packs are independent. Modded levelsets start with their own rules and skip the picker.

Remastered and Adventure share **one rolling autosave**. Starting another run in either mode replaces it. Save to a manual slot first to keep an older run. Loading a save or retrying a level leaves the autosave alone.

### Rewind and instant retry

Rewind and instant retry are on by default in **Remastered** and **Adventure**. Toggle them in **Settings → General**, or set `enable_time_assists` in the INI file.

- Press **F5** or choose **Rewind** from the pause menu to go back up to five seconds of game time. Press again to go further back, up to about 15 seconds in total. The clock, health and room state go back together.
- After death, press **F4** to skip the wait and restart at the usual level start or checkpoint. F4 has no effect while alive. You can also rewind during the death countdown.
- Change either binding in **Settings → Controls → Gamepad**.

Rewind keeps recent play in memory. Resuming from an earlier moment discards the later history. Loading a save, retrying, changing levels or turning the option off clears it. Rewind never overwrites your saves. Assists are unavailable in Classic, Hardcore, Custom, replay playback and recording.

</details>

<details>
<summary>Save slots, sound and lighting</summary>

### Manual saves

Press **Esc → Save & load → Save game** and choose one of six slots. Each preview shows the room, level, health and game clock. Select an occupied slot twice to replace it. **Esc** cancels confirmation.

Use **Esc → Save & load → Load game** to restore a slot, including its clock. **Load game** appears in both menus once a readable manual save or level autosave exists. On the launcher's **Play** tab, **Continue** (C) resumes the newest readable manual save or level autosave from the original campaign. Hold **Shift** during startup if you normally skip the launcher.

Manual slots and the level autosave show the local save date and time. **Played** shows hours, minutes and seconds of active play on that run, including retries and time spent before rewinding. Pauses and cutscenes do not count. Loading resumes the playtime stored in that save. Older saves show unavailable values and start tracking from the next load.

Press **F6** for a separate quicksave. To quickload, hold **F9** or your assigned gamepad button (**LB**, **L1** or **L** by default) for **0.75 seconds**. In **Save & load**, highlight **Quickload** and hold Select, or hold the left mouse button on the row. Release before the gold bar fills to cancel. Switching away from the game also cancels the hold.

In Custom, manual slots share the **Enable quicksave** setting. Older untagged saves use Custom rules. Manual slots are unavailable while recording or playing a replay. Custom levelsets have their own in-game slots.

### Environmental audio

In **Settings → General**, turn on **Enable sound** and set **Environmental audio** to **Low**, **Medium** or **High**. It defaults to **Medium**. Music has its own switch. The INI setting is `ambience_volume` in the same section as `enable_music`.

Try Medium with headphones in the first room. The torches crackle on the left and a drop lands on the right. With **Drips and sunbeams** enabled, you can see the splash. The dungeon air gives way to a softer breeze in the palace. Pausing or muting the game silences the ambience.

### Room lighting and particles

Open **Settings → Visuals** to adjust the effects independently. Warm torchlight, dust and embers, drips and sunbeams, fading, flashing and Dynamic Character Shadows default to on. Ambient lighting defaults to off.

- **Ambient lighting** adds cool dungeon shadows under platforms and along walls, with warmer daylight in palace rooms. Shadows update when loose floors fall.
- **Dynamic Character Shadows** adds soft shadows under the Prince and guards. Up to two nearby torches on the same floor cast faint shadows that change direction as characters pass. The Prince and guards briefly darken as they pass in front of a flame. Shadows fade during jumps and stop at ledges. This option works independently of Warm torchlight.
- **Warm torchlight** adds a soft amber glow around visible torches. Combine it with Ambient lighting to soften nearby shadows.
- **Dust and embers** adds drifting dust in open spaces and small sparks rising from lit torches. The pause preview animates particles on its own clock. Try the two torches in the first room of Level 1.
- **Drips and sunbeams** adds occasional drops below dungeon ceilings and soft shafts of sunlight through palace windows. Watch the lower right of the first room in Level 1 for a splash, or the two windows in Level 4 for sunlight.

For a steady glow, turn **Flashing enabled** off. The original flame animation continues.

</details>

[Build from source](doc/BUILD.md) · [Report an issue](https://github.com/The-Alok/prince-of-persia-remastered/issues) · [Credits](CREDITS.md) · [GPL-3.0-or-later](COPYING)

Original game by Jordan Mechner. Based on Dávid Nagy’s SDLPoP. Original artwork and game data belong to their respective owners.
