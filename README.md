# Croc PC Fix

A Windows compatibility patch for **Croc: Legend of the Gobbos**, original PC release 1.0. Run the 1997 software renderer in a resizable window, switch to borderless fullscreen with **F11**, and play with an Xbox controller or the keyboard.

**[Download the Windows patch](https://github.com/PhilosopherChild/croc-pc-fix/releases/latest/download/Croc-PC-Fix-Windows.zip)** · [Release notes and checksums](https://github.com/PhilosopherChild/croc-pc-fix/releases/latest) · [Report a problem](https://github.com/PhilosopherChild/croc-pc-fix/issues)

This is an unofficial community project. The patch contains no game executable, game assets, music, or disc image. You need your own matching copy of the original PC game.

## Install

1. Prepare a local folder containing the original **croc.exe**, **gdata**, and the accompanying files from the game. If the 1997 installer fails, the tested setup used the **Game_files** folder extracted from the disc's **data1.cab** with Unshield 1.7.0.
2. Download the Windows patch above and extract the entire ZIP to a separate folder. Keep **ApplyCrocFix.exe** and **CrocFix.dll** together.
3. Run **ApplyCrocFix.exe**. Select the original **croc.exe**, then choose a writable parent folder outside the original installation. The patcher creates a new **Croc** folder there. Pick a different parent if a folder with that name already exists.
4. Keep the game disc inserted or mounted and launch **Croc\CrocPlay.exe** normally. The patcher does not require administrator rights, compatibility mode, Python, or an internet connection.

At the title screen, press **A** or **Space**. Select **Start Game** in the main menu and again on the map to enter the first level.

## Which version works?

The patcher checks the exact SHA-256 of the original 32-bit **croc.exe** before writing a copy. The supported file is 1,663,488 bytes.

~~~text
0FE8A8CAA00D151B5C57979091B7EA20029DD160EEDFB92796B04735E45D4F08
~~~

CrocP6.exe, hardware-specific updates, the Definitive Edition and the remaster are unsupported. The matching game folder must also contain **Glide2x.dll**, **MSI95.DLL**, **Game.sav**, **Joy.txt**, **key.txt**, **default.txt** and the complete **gdata** directory.

## Controls

| Action | Xbox / XInput | Keyboard |
| --- | --- | --- |
| Move, turn or navigate menus | Left stick or D-pad | Arrow keys |
| Jump or select | A | Space |
| Tail swipe | X | Left Ctrl |
| Turn around | Y | Left Shift |
| Pause, resume or go back | Menu or B | Esc |
| Sidestep | LB / RB or LT / RT | Z / X |
| Tilt the camera | Right stick up / down | Q / A |
| Camera control | Press the right stick | W |
| Confirm | View | Enter |
| Toggle borderless fullscreen | | F11 |

The first connected XInput controller supplies digital directions with a dead zone. You can connect it during play. Keep the default keyboard bindings for this layout. The game displays its original prompts. Legacy joystick polling is disabled to avoid duplicate input.

## Troubleshooting

- **The game is quiet.** Move the menu selection or collect a crystal to check effects. DirectSound handles effects. Use Windows' per-app volume control for CrocPlay. The old hardware mixer sliders are inactive. A data-only ISO has no CD music tracks, and this patch supplies no replacement soundtrack.
- **The picture has black bars.** The patch preserves the 4:3 picture. F11 switches back to windowed mode. Close the game and rename **CrocPlay.ini** to reset the graphics settings to 640 × 480.
- **The patcher reports an unsupported file.** Check the file size and SHA-256 above. Renaming a different executable will not work.
- **You want to move or remove the patch.** Keep the new folder together. Back up **Game.sav** and **key.txt** first. The original installation remains untouched. There is no system-wide installation to undo.

## How it works

The patcher builds **CrocPlay.exe** locally. It adds a read-only import section to a copy and verifies the finished file against a second known hash. The original game code and disc lookup remain intact.

**CrocFix.dll** provides local preferences in place of the missing installer settings. It implements the indexed DirectDraw calls used by the software renderer and presents frames through Windows GDI. It also isolates the legacy audio mixer and maps XInput into the game's own keyboard state. It does not install a driver or change the desktop display mode.

## Test coverage

Tested on one Windows 11 system with the matching PC release. Checks included the startup logos, menu navigation, level 1-1, collecting crystals, jumping, turning, pausing, resuming, sound effects, F11 and normal exit. An Xbox controller was detected, and scripted XInput states were tested in a separate build. Later levels, save/load, CD audio playback and other systems remain unverified.

When [reporting a problem](https://github.com/PhilosopherChild/croc-pc-fix/issues), include the Windows version, patch version, original executable hash, and the last step that worked. Please keep copyrighted game files and personal paths out of reports.

## Build from source

Use an **x86 Native Tools Command Prompt for Visual Studio 2022** with the C++ desktop tools, Windows SDK and .NET Framework 4.x compiler installed. Run **build.cmd** from the repository. It puts the patcher and library in **dist**. The release uses unsigned local builds. You can also run **build.cmd patcher** to rebuild only the file picker and patch writer.

For a noninteractive copy, specify an existing game folder and a new destination. The destination's parent must already exist.

~~~bat
dist\ApplyCrocFix.exe --copy "D:\Games\Game_files" "D:\Games\Croc"
~~~

The patcher returns 0 on success, 1 if the file picker is cancelled and 2 on error. Run **tests\smoke.ps1** with a matching local game folder to check the build. The test does not launch the game.
