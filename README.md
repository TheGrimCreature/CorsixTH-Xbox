# CorsixTH-Xbox

An unofficial port of [CorsixTH](https://github.com/CorsixTH/CorsixTH) to the original Xbox, built with NXDK and SDL2. The project adapts the open-source reimplementation of Bullfrog's *Theme Hospital*.

**Build 15d passed testing on an original Xbox.** Audio starts automatically. Patients can still clip through objects and walls, especially along the outside of rooms. Build 15c passed the original Xbox audio and exit tests with manual audio startup. Avoid builds 15 through 15b due to audio corruption and freezes. Build 14b passed testing on an original Xbox. A 20-patient queue and referrals to multiple GP offices passed original Xbox testing in Build 13. An original Xbox retest confirmed that the filing cabinet no longer clips through the wall in Build 13a.

## Required game files

You must supply your own *Theme Hospital* data. The original game files are excluded from this repository.

| Source | Build 15 status |
| --- | --- |
| Original retail PC CD | Tested with the supplied compressed CD edition |
| [Steam](https://store.steampowered.com/app/2229820/Theme_Hospital/) | Xbox compatibility unverified |
| [GOG](https://www.gog.com/game/theme_hospital) | Xbox compatibility unverified |
| [Downloadable demo](https://github.com/CorsixTH/CorsixTH/wiki/Getting-Started) | One level only. Build 15 requires all 12 levels, so the demo alone cannot build this version. |

The desktop CorsixTH project supports more data layouts than this preview. The current converter expects the retail CD's filenames, archive layout and animation tables.

## What you can try

- Browse all 12 retail maps with controller scrolling, animated characters and wall visibility controls.
- Enter ToxiCity Free Build with **X** at the title. Pan with the left stick or D-pad and point with the right stick. The bottom toolbar uses the retail panel graphics with Xbox-specific actions.
- Press **Black** for hospital management. Choose a room, change the admission setting, move doors or add windows. To remove an idle room, point inside it before opening this menu and choose **Remove room**.
- Press **X** to choose a room. Use D-pad left/right for width and up/down for height. Press **A** to position it, then **A** again to build. Press **X** to resize or **B** to cancel. Light blue tiles are clear and red tiles are blocked.
- Press **White** in the layout to pick objects for the room under the syringe or for the corridor. Use the D-pad or syringe to highlight a row and **A** to select. **Y** toggles transparency in layout and furniture placement. Walls start solid.
- Place a GP desk, filing cabinet, patient chair and one doctor. Choose treatment equipment in the Pharmacy and Inflator Room and place it with **A**. Pick and place a nurse in the Pharmacy and a doctor in the Inflator Room separately. Either staff or equipment can go first.
- Add reception, benches, drinks machines, plants and radiators. Staff reception by pressing **A** again over a placed desk. In the Black menu, open the hospital for random arrivals or close it to let existing patients finish.
- Uncommon Cold and Heaped Piles go to the Pharmacy. Male Bloaty Head patients go to the Inflator Room. The toolbar shows average happiness, thirst, warmth and toilet need. **Start** in layout pauses play and offers a faster needs clock for testing.

Layouts last until you exit the executable. This prototype assumes successful diagnosis and treatment. The Ward is a shell. Campaign progression, saving and custom map creation are still pending.

## Build and run

1. Prepare Windows with PowerShell, NXDK and its compiled SDL2 libraries, LLVM and MSYS2 UCRT64. See the [build guide](docs/BUILD.md) for paths and tools.
2. Put a folder named `game_files` **beside** the cloned repository. It should contain `DATA`, `LEVELS`, `QDATA` and `SOUND` directly.
3. In PowerShell from the repository root, run `.\build.ps1 -HostTest`. The required CorsixTH source subset and Lua 5.4.8 are included.
4. Copy the contents of `build/disc` to a dedicated game folder on a homebrew-capable original Xbox and launch `default.xbe`. For xemu, use `build/CorsixTH.iso`.

Keep generated packages local. They contain data from your copy of the game.

See the [controller guide and test history](docs/TESTING.md) for controls, hardware results and troubleshooting.

## Contributing

Report the build number, hardware or emulator, video mode, game edition and steps to reproduce the issue. Please keep game data, extracted assets, binaries and disc images out of issues and pull requests.

## Credits and licensing

The Xbox code uses the [MIT License](LICENSE). The project builds on work by the CorsixTH contributors, Simon Tatham, Lua.org, NXDK and SDL. See [third-party notices](NOTICE.md) for source locations and licenses. The code license does not cover *Theme Hospital* game data.
