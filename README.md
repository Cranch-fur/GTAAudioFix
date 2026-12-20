**English** | [Русский](README_RU.md)

# GTAAudioFix

![GTAAudioFix banner](banner.png)

## What is GTAAudioFix?

GTAAudioFix is a small fix for **GTA III – The Definitive Edition** and **GTA Vice City – The Definitive Edition** that stops game sounds from slowly disappearing during long play sessions. It also repairs old save files that are already affected by the problem.

One single `version.dll` works for both games. When the game starts, the DLL recognizes which game is running and applies the correct settings automatically.

## The problem

Both games keep a short list of temporary script sounds, such as breaking glass, bullets hitting walls, shell casings, payphones and mission sound effects. The list has only 40 slots.

When more than 40 of these sounds happen at the same time, the extra sounds are never removed. They stay in memory forever and are written into the save file. Over time the free sound slots run out, so fewer and fewer sounds can play. Loading an old save does not help, because the leaked sounds are loaded back from the save.

This bug is relatively rare: it only triggers when more than 40 one-shot script sounds are created in a single frame, so not every player encounters it.

In GTA III, heavily affected saves can also leave some looping ambient sounds (for example, waterfalls) without a sound slot, so they stay silent.

## What the fix does

- **Prevents new leaks.** Extra sounds are kept in the mod's own list and freed on the next frame, so the sound still plays and nothing leaks.
- **Cleans existing leaks.** Every time the game processes audio, the mod removes already leaked one-shot sounds, including those loaded from old affected saves. In GTA III it also removes leaked sound objects that were left in the script sound pool without an active entity.
- **Restores looping sounds.** If a loaded save has more sound objects than free slots, the mod gives missing audio entities back to looping script sounds.
- **Works for both games.** The same `version.dll` supports GTA III DE and Vice City DE.

## Installation

1. Close the game.
2. Copy `version.dll` into the game's `Gameface\Binaries\Win64\` folder, next to `LibertyCity.exe` (GTA III) or `ViceCity.exe` (Vice City).
3. Start the game and load your save.

No other files or settings are needed. Existing saves can be used as they are. The mod cleans leaks in memory when a save is loaded; to save the cleaned state into the save file, simply save the game again after loading.

## How to check that it works

The mod writes a log file to:

```
%TEMP%\GTAAudioFix.log
```

You can paste `%TEMP%` into the address bar of File Explorer to open the folder.

After the game starts, the log should contain a line like:

```
GTAAudioFix loaded (GTA III - The Definitive Edition): base=... serviceHook=1 createHook=1 ...
```

or the same line for `GTA Vice City - The Definitive Edition`.

When an old affected save is loaded, you may also see lines like:

```
cleaned N leaked one-shot script entities; now used=... type5=... scriptPool=...
restored M looping script entities; used=... type5=...
```

For Vice City the entity type in the log is `type4`.

If the executable is not one of the supported games, the log will say `unsupported executable, proxy-only mode`. If the game version does not match, the log will say `signature mismatch`. In both cases the game still starts normally, just without the fix.

## Uninstallation

Delete `version.dll` from the game's `Gameface\Binaries\Win64\` folder.

## Supported versions

The fix was tested on game version **1.0.113.49697469 (2024-11-13)** for both `LibertyCity.exe` and `ViceCity.exe`.

The fix relies on exact memory addresses of this game version. If the game is updated and the addresses change, the mod will detect the mismatch, skip hooking and let the game run normally without the fix. Check the log to see whether the hooks were installed.

## Building from source

The project is a Visual Studio 2022 solution (`GTAAudioFix.sln`, C++20, x64, MSVC v143):

1. Open `GTAAudioFix.sln` in Visual Studio 2022 with the "Desktop development with C++" workload.
2. Select `Release | x64` and build the solution.
3. The compiled DLL will be at `x64\Release\version.dll`; the ready-to-use `version.dll` is also in the project root.

You can also build from a Developer Command Prompt with MSBuild:

```
msbuild GTAAudioFix.sln /p:Configuration=Release /p:Platform=x64
```

The DLL has no external runtime dependencies beyond Windows system libraries (`KERNEL32.dll` and `USER32.dll`).

## Project files

- `GTAAudioFix\GameLayout.h/.cpp` — game-specific memory layout and executable detection.
- `GTAAudioFix\AudioFix.h/.cpp` — hooks, leak cleanup and looping sound restoration.
- `GTAAudioFix\VersionProxy.h/.cpp` and `VersionProxy.def` — proxy for all 17 exports of the system `version.dll`.
- `GTAAudioFix\Log.h/.cpp` — logging to `%TEMP%\GTAAudioFix.log`.
- `GTAAudioFix\DllMain.h/.cpp` — DLL entry point.
- `GTAAudioFix\GTAAudioFix.rc`, `resource.h` — version resource (version 1.0.0.0).
- `GTAAudioFix\GTAAudioFix.manifest` — application manifest (version 1.0.0.0).
- `FOR_AI_AGENTS.md` — detailed technical guide for developers and AI agents.

## Version and credits

- **Version:** 1.0.0.0 (stored in both the Windows manifest and the DLL version resource).
- **Credits:** Cranch, Flet Shot.

## Limitations

- The mod does not remove looping script sounds that a mission script forgot to stop, because they cannot be reliably distinguished from intentional ambient loops.
- The mod fixes the described sound leak only. It does not fix unrelated game bugs or crashes.
- The fix is tied to the tested game version. After a game update, new addresses and signatures may be required.
