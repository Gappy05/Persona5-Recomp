<h1 align="center">Persona 5 Recomp</h1>

<p align="center">
  <img src="https://upload.wikimedia.org/wikipedia/en/b/b0/Persona_5_cover_art.jpg" alt="Persona 5 cover art" width="230" />
</p>

<p align="center"><b>Persona 5 (PS3) as a native Windows game, no emulator.</b></p>

<p align="center"><a href="README.md">Français</a> · <b>English</b></p>

<p align="center">
  <a href="#install">Install</a> ·
  <a href="#where-the-game-stands">Status</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#settings">Settings</a> ·
  <a href="#saves">Saves</a> ·
  <a href="#linux-and-steam-deck">Linux and Steam Deck</a> ·
  <a href="#something-is-wrong">Something is wrong</a>
</p>

The game's PS3 code is converted to C++, then compiled for Windows. Graphics go through Direct3D 12.

The game is not included: you need your own European disc (`BLES02247`). Other versions are not supported.

## Install

You need:

- Windows 10 or 11, 64-bit, with an AVX2 processor and a Direct3D 12 graphics card
- 40 GB of free space, on top of the ISO
- a **decrypted** ISO of your disc

1. Download `Persona5Recomp-...-Windows-x64.zip` from the [releases](https://github.com/Recomp-Persona-5/Persona5-Recomp/releases).
2. Unzip it into a folder with a short path, such as `D:\P5`.
3. Open `Persona5Recomp-Launcher.exe`, click **Install** and choose your ISO.
4. When it is done, click **Play**.

The program is not signed, so Windows may ask you to confirm: "More info", then "Run anyway".

The game is compiled on your PC from your own disc: allow 15 minutes to over an hour. The tools (about 1 GB) are downloaded for you. Nothing is installed into Windows, everything stays in the `travail` folder. If it gets interrupted, do step 3 again: it resumes.

On first launch the game installs its data (4.7 GB): the screen can stay black for a few minutes.

<details>
<summary>Without the launcher, from the repository</summary>

You also need [Git](https://git-scm.com/download/win).

```powershell
git clone https://github.com/Recomp-Persona-5/Persona5-Recomp
cd Persona5-Recomp
powershell -ExecutionPolicy Bypass -File installer.ps1 -Iso "D:\Persona 5.iso"
```

To play, open `travail\jeu\LANCER.bat`.

</details>

## Where the game stands

The intro, the menus and the beginning of the game work. Nobody has finished it yet: expect bugs, and keep several saves.

The game runs at 60 FPS, at the PS3's speed. If your PC cannot hold 60 FPS the game slows down: set `P5_FPS=30` in `REGLAGES.txt`. The table shows the frame rate without a limit.

| Scene | Ryzen 5 5500, RX 7600 | Ryzen 7 9700X, RTX 5060 Ti |
|---|---|---|
| Main menu | 85 to 92 FPS | 94 to 110 FPS |
| First palace | 90 FPS | not tested |
| Tokyo (Yongen-Jaya) | 54 to 89 FPS | 84 to 107 FPS |

## Controls

| PS3 pad | Keyboard |
|---|---|
| Cross, circle, square, triangle | Z, X, A, S |
| D-pad and left stick | arrow keys |
| Right stick (camera) | I, J, K, L |
| L1, R1 | Q, W |
| L2, R2 | 1, 2 |
| Start, Select | Enter, Tab |

**F3** shows or hides the FPS counter. **Escape** twice in a row closes the game, without saving.

The keyboard still works with a pad plugged in. Xbox pads are recognised. With the version built by `installer.ps1`, a PS4 or PS5 pad needs a tool such as DS4Windows.

## Settings

The launcher covers the main ones. They are all in `travail\jeu\REGLAGES.txt`, one option per line:

| Line | Effect |
|---|---|
| `RSX_DISPLAY=windowed` | `windowed`, or `borderless` for full screen |
| `RSX_SCALE=1` | resolution: `1` is 720p, `1.5` is 1080p, `2` is 1440p, `3` is 4K |
| `P5_FPS=60` | `60`, or `30` as on PS3; the game speed is the same |
| `P5_OVERLAY=1` | FPS counter at start: `1` or `0` |
| `P5_AUTOBOOT=1` | `1` goes straight to the menu, `0` shows the logos and the intro |

Running the installer again keeps your settings.

## Saves

They are in `travail\jeu\hdd0\home\00000001\savedata`. Copy that folder before changing version.

## Linux and Steam Deck

Not supported yet, and not tested. The build is a Windows program: running it through Proton may work, but nobody has tried it.

## Something is wrong

- **The ISO is refused:** it is probably still encrypted. It has to be decrypted with your disc's key.
- **The installer stops:** run it again, it resumes.
- **The game crashes:** open an [issue](https://github.com/Recomp-Persona-5/Persona5-Recomp/issues) with your graphics card, where it crashed and the files from `travail\jeu\logs`. English is fine. Do not send any game file.

## Credits and licence

- [Gappy05](https://github.com/Gappy05): project lead
- [chenetulipe](https://github.com/chenetulipe): Windows build and installer
- [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce): recompilation toolkit, MIT licence, Copyright (c) 2026 Ned Heller / sp00nznet and the ps3recomp-ce Contributors

Full credits are in the [French README](README.md#crédits-et-licence), which is the reference. The code in this repository is under the [MIT licence](LICENSE). Persona 5 and its cover art belong to ATLUS and SEGA. This project is not affiliated with either.
