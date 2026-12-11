# Wandering Fighter for New Nintendo 3DS

A native port of **Wandering Fighter**, the 2D action platformer by MIG.
Fight monsters, collect gold and equipment, and explore connected stages.

![Wandering Fighter](docs/assets/letters.png)

[Website and installation guide](https://faefolk333.github.io/Wandering-Fighter-3DS/) ·
[Download Windows converter](https://github.com/Faefolk333/Wandering-Fighter-3DS/releases/latest/download/WanderingFighterConverter-Windows.zip) ·
[Releases](https://github.com/Faefolk333/Wandering-Fighter-3DS/releases)

## Requirements

- A homebrew-enabled **New Nintendo 3DS**. Old Nintendo 3DS is not supported.
- A Windows 10/11 PC, 64-bit, to run the converter.
- Your own legally obtained, unmodified English PC game: `Wandering fighter.exe`.
- Internet access and several GB of free disk space for the first conversion.

The public download contains the port and converter, **not the original game**.
The converter reads your EXE locally without running or uploading it.
Your generated CIA and 3DSX contain game data; keep those personal files private.

## Install

1. Download and extract the [Windows converter ZIP](https://github.com/Faefolk333/Wandering-Fighter-3DS/releases/latest/download/WanderingFighterConverter-Windows.zip).
2. Open `WanderingFighterConverter.exe`, choose your game EXE, and click **Build for 3DS**.
3. Wait for **Finished**, then click **Open folder**. Results are saved in a new dated folder on your Desktop.
4. Copy the generated CIA to your SD card and install it with your homebrew installer. Alternatively, place the 3DSX in a Homebrew Launcher folder.

Required tools are downloaded and prepared automatically. You do not need to
install Python, .NET or a 3DS development environment manually. The first
conversion takes several minutes; later builds reuse local tools and verified
results. Progress, errors and completion stay inside the converter window.

Back up `SD:/3ds/wandering-fighter/` before replacing an older build. All builds
use this save folder, including those launched from different 3DSX directories.

## Controls

| Input | Action |
| --- | --- |
| Circle Pad / D-pad | Move |
| A | Jump |
| B | Attack |
| Y | Change weapon |
| X | Inventory |
| Touch lower screen | Open the pause menu |
| START | Save and exit when the active state can be saved |

The lower-screen menu includes Continue and New Game. The lower backlight
turns off during play and wakes when touched. Game output uses the 400 × 240
top screen. The HOME Menu uses a static image banner.

## Supported game and current version

The converter accepts only the original English release, Multimedia Fusion 2
build 257, **7,169,005 bytes**:

```text
SHA-256: 4fe48142515bde1e18eaceca71c15db0713a58656e72709306c5abfe72c000ed
```

Version **0.2.12** includes the HOME/sleep display-handoff fix. The project
owner has confirmed that the HOME/resume issue is resolved on their New 3DS.
Full campaign completion and every console configuration have not been verified.
Please include the console model, area and steps to reproduce when reporting a bug.

Music is synthesized from the original MIDI tracks to mono PCM8 at 8000 Hz.
It can sound different from the original PC playback. No stereoscopic 3D mode
is implemented. The homebrew title ID is `000400000f7a5100`.

## Source code

- `source/native/`: native C implementation and build files.
- `source/runtime/`: game-specific data conversion and supporting tools.
- `source/extractor/`: the extractor wrapper.
- `source/distribution/converter/`: Windows converter and dependency lock file.
- `docs/`: static GitHub Pages website.

Generated game tables, original game files, RomFS, personal CIA/3DSX files,
and third-party dependency trees are excluded from this repository.

To run from source with Python 3.12:

```powershell
py -3.12 -m pip install -r source/distribution/requirements.txt
py -3.12 source/distribution/converter/app.py
```

To rebuild the standalone Windows converter:

```powershell
py -3.12 -m pip install pyinstaller
py -3.12 source/distribution/build_converter.py --output releases/windows --cache work/pyinstaller --payload work/converter-payload
```

Use a new payload/output folder for each build. See [SETUP.txt](SETUP.txt) for
tool versions, cache locations and troubleshooting.

## Credits and licensing

Original Wandering Fighter by **MIG**. This is an unofficial fan port, not
affiliated with Nintendo or the original developer.

The project was developed with substantial AI assistance. The project owner
directed the work, provided hardware testing and bug reports, and iterated on
the controls, saves, sound, presentation and release workflow.

Our own implementation, converter and website code use the [MIT license](LICENSE).
The original game, converted game data, supplied artwork and external tools
have separate rights and terms. See [LICENSE-SCOPE.txt](LICENSE-SCOPE.txt) and
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt). NebulaFD source and DLLs are
obtained from upstream during local setup and are not bundled in our release.
