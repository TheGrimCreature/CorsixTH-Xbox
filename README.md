# CorsixTH-Xbox

An unofficial port of [CorsixTH](https://github.com/CorsixTH/CorsixTH) to the original Xbox, built with NXDK and SDL2. The project adapts the open-source reimplementation of Bullfrog's *Theme Hospital*.

**Build 14b passed testing on an original Xbox. This is a development preview.** A 20-patient queue and referrals to multiple GP offices passed original Xbox testing in Build 13. An original Xbox retest confirmed that the filing cabinet no longer clips through the wall in Build 13a.

## Required game files

You must supply your own *Theme Hospital* data. The original game files are excluded from this repository.

| Source | Build 14 status |
| --- | --- |
| Original retail PC CD | Tested with the supplied compressed CD edition |
| [Steam](https://store.steampowered.com/app/2229820/Theme_Hospital/) | Xbox compatibility unverified |
| [GOG](https://www.gog.com/game/theme_hospital) | Xbox compatibility unverified |
| [Downloadable demo](https://github.com/CorsixTH/CorsixTH/wiki/Getting-Started) | One level only. Build 14 requires all 12 levels, so the demo alone cannot build this version. |

The desktop CorsixTH project supports more data layouts than this preview. The current converter expects the retail CD's filenames, archive layout and animation tables.

## What you can try

- Browse all 12 retail maps with controller scrolling, animated characters and wall visibility controls.
- Press **X** on the title screen to enter Free Build on ToxiCity. Pan freely with the left stick or D-pad. Move the syringe with the right stick. **Black** opens the hospital menu. Use the D-pad or syringe to highlight a button, **A** to select and **B** to close. Choose **Doors and windows** over an idle room. **White** still removes rooms.
- Select a GP's Office and press **Y** to furnish it. Place a desk, filing cabinet, patient chair and one of two doctors. The doctor will walk between the cabinet and desk automatically.
- In an on-duty office, **X** selects a patient. Press **A** to admit them at the door or **Y** to place them in a nearby corridor.
- Click the left stick in the Free Build layout to open reception. Use **Y** to rotate a desk and **A** to place it. Press **A** again to assign a receptionist, then **X** to choose a patient and **A** to add them to the line. Reception sends patients to available GP offices automatically.

- Build a Pharmacy and an Inflator Room. Press **Y** over each new room to install its equipment and assign a nurse or doctor respectively.
- Choose **Benches** from the Black menu. Rotate with **Y**, place with **A** and remove unused benches with **White**. Patients waiting for treatment can sit while the GP sees someone else.
- Turn on **Auto arrivals** in the hospital menu. Each new patient gets a random condition and walks from an entrance to reception. After diagnosis, Uncommon Cold and Heaped Piles go to the Pharmacy. Male Bloaty Head patients go to the blue-tiled Inflator Room. Cured patients walk out of the hospital.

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
