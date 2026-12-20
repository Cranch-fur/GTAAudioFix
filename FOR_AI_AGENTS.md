# GTAAudioFix — Unified AI Agent Guide

## Full technical description of the script sound leak and its fix for GTA III: The Definitive Edition and GTA Vice City: The Definitive Edition

This document merges the original `GUIDE_FOR_AI.md` documents from `GTA3AudioFix_III_DE` and `VCAudioFix_VC_DE` into one English guide for the unified `GTAAudioFix` project. It is intended for developers and AI agents who need to understand, maintain, test, or port the fix.

---

## 1. Executive summary

**User-visible problem:** the longer you play, the more sounds disappear; the problem also gets baked into the save file, so loading a save or restarting the game does not bring the sounds back.

**Root cause (both games):** the Definitive Edition audio manager `cAudioManager` has a fixed 40-entry list of one-shot script sounds (`m_anScriptObjectEntityIndices[40]`). When more than 40 one-shot script sounds are created in one frame (bullet hits, glass breaking, shell casings, payphones, gates, script `ADD_ONE_OFF_SOUND`, etc.), the extra `cAudioScriptObject` objects and `AUDIOTYPE_SCRIPTOBJECT` audio entities are never released. They stay allocated forever and are saved into the `AUD` block of the save file by `SaveAllAudioScriptObjects`. Over time the audio entity pool fills up (200 entities in GTA III DE, 250 in Vice City DE), new sounds cannot get an entity, and the game becomes quieter until almost all sounds disappear.

**Fix:** the mod is a proxy DLL named `version.dll` placed next to the game executable in `Gameface\Binaries\Win64`:

1. Replaces `cAudioManager::CreateOneShotScriptObject` with a leak-free implementation. Overflow beyond the 40-entry game list goes into the mod's own list (the sound is not lost), and the entity and object are released on the following frame. If the entity pool is full, the script object from the script pool is still released.
2. On every entry to `cAudioManager::ServiceSoundEffects`, removes already leaked one-shot script entities, including those loaded from old corrupted saves. In GTA III DE it also removes leaked pool objects that have no entity (important because GTA III DE has a 256-slot script object pool but only 200 audio entities).
3. Re-creates audio entities for looping script sounds that could not get an entity when a heavily corrupted save was loaded.

**Tested on:**

- GTA III DE: `LibertyCity.exe` version `1.0.113.49697469` (2024-11-13), UE4 build, Steam appid `1546970`.
- GTA Vice City DE: `ViceCity.exe` version `1.0.113.49697469` (2024-11-13), UE4 build, Steam appid `1546990`.

The unified DLL detects which executable is running and selects the correct layout automatically. In any other process it acts only as a proxy for the system `version.dll`.

**Live test results:**

| Save / test | Before loading (in `AUD`) | After the mod's hook (log) | State after loading |
|---|---|---|---|
| `GTA3sf1.sav` | 230 objects: 215 one-shot + 15 looping | `cleaned 215 leaked one-shot script entities; now used=32 type5=15 scriptPool=15` | `type5=15`, `scriptPool=15` (all loops), no leaks; the script later adds 5 loops → `type5=20`, `scriptPool=20` |
| `GTA3sf9.sav` | 244 objects: 220 one-shot + 24 looping | `cleaned 220 leaked one-shot script entities; now used=33 type5=16 scriptPool=24` + `restored 8 looping script entities; used=41 type5=24` | `type5=24`, `scriptPool=24`, `badEnt=0`, `noEnt=0` — all 24 loops work, no leaks |
| VC DE burst: 60 one-shot sounds in one frame | `type4: 2 → 62 → 22` (20 leaked), `scriptPool=22` | `type4: 2 → 62 → 2` (no leak) | Pool stays clean |
| VC DE simulated save objects (AudioId 9, 35, 56 created via `CreateLoopingScriptObject`) | Would stay forever | `type4: 2 → 5 → 2` in <1 s; log `cleaned 3 leaked one-shot script entities; now used=59 type4=2 scriptPool=2` | Cleaned |

---

## 2. Problem statement and background

The original reports were:

- In GTA Vice City – The Definitive Edition: “the longer you play, the more sounds disappear; it also gets baked into the save.”
- In GTA III – The Definitive Edition: the same symptom. Both existing user saves were already heavily corrupted (`GTA3sf1.sav` had 215 leaked objects out of 230, `GTA3sf9.sav` had 220 out of 244), which allowed testing against real corrupted saves.

The phrase “gets baked into the save” was the key clue. In both games the only audio state saved in the save file is the script audio objects (`cAudioScriptObject`, block `AUD`). Therefore the leak had to involve those objects.

For Vice City, the original hypothesis that SilentPatch fixes this was checked and rejected: SilentPatch VC has only small audio fixes (sirens, drive-by, screwdriver sound, etc.) and no fix for the audio entity/channel leak or for sounds disappearing over time.

GTA III and Vice City DE share the same UE4 port codebase, so the audio manager functions are almost byte-for-byte similar. This allowed transferring function signatures from `ViceCity.exe` to `LibertyCity.exe` and then finding the remaining functions by cross-references.

---

## 3. Environment and tools

### Game environments

- GTA III DE: `E:\SteamLibrary\steamapps\common\GTA III - The Definitive Edition`
  - Executable: `Gameface\Binaries\Win64\LibertyCity.exe` (64-bit PE, ImageBase `0x140000000`, size 86,546,920 bytes, ASLR enabled; real base at runtime, e.g. `0x7FF7D6BF0000`).
  - Version: `1.0.113.49697469` (2024-11-13), UE4 build (`LibertyCity-Win64-Shipping`, UE4 wrapper around ported original GTA III code).
  - Saves: `C:\Users\<user>\Documents\Rockstar Games\GTA III Definitive Edition\Profiles\<id>\GTA3sf1.sav … GTA3sf9.sav` (user profile `CE939F75`; `GTA3sf9.sav` is the autosave).
  - Imports: `LibertyCity.exe` imports `VERSION.dll` (3 functions), so the proxy DLL works the same way as in VC DE.
  - Launch: `steam://rungameid/1546970`; direct launch of `LibertyCity.exe` does not work without Steam/PlayGTA3. After a forced termination Steam sometimes needs a second launch attempt.

- GTA Vice City DE: `E:\SteamLibrary\steamapps\common\GTA Vice City - The Definitive Edition`
  - Executable: `Gameface\Binaries\Win64\ViceCity.exe` (64-bit PE, ImageBase `0x140000000`, ASLR enabled; real base at runtime, e.g. `0x7FF7892B0000`).
  - Version: `1.0.113.49697469`, timestamp 2024-11-13. PDB name `ViceCity-Win64-Shipping.pdb` (PDB itself is absent), RTTI mostly stripped.
  - UE4 wrapper over ported original Vice City code: inside are functions/strings such as `ViceCity::CBoat::ManageSeaPlanePropeller`, `REMOVE_SOUND -(%s) Sound %d doesn't exist pool size %d`, `Warning! Unsupported loop count of %d`, `DATA\SFX.SDT`.
  - Saves: `GTAVCsf1.sav` … `GTAVCsf9.sav` in the VC DE profile folder.
  - Launch: `steam://rungameid/1546990`; direct launch of `ViceCity.exe` exits immediately.

### Tools used during the original investigations

All tools are in the original archives under `tools/` (they are not part of this unified source tree):

- Python 3.12 with `pefile` and `capstone` (analysis scripts).
- `g3refs.py` — PE loader for `LibertyCity.exe` (sections, RVA/offset reads, string and xref search).
- `g3dis.py` — disassembler grouped by `.pdata` (`func`, `range`, `around`, `funcs`), annotating RIP-relative targets and call/jmp.
- `sigscan.py` — transfers function signatures from `ViceCity.exe` to `LibertyCity.exe` (masking rel32/disp32).
- `g3find.py` — byte pattern search; `g3xref.py` — call/jmp xref search; `g3refs_to.py` — data reference search; `scan_type5.py` — searches accesses to entity fields; `parse_re3.py` — parses `soundlist.h`/`AudioLogic.cpp` from re3.
- `g3mon.cs` / `g3mon.exe` — memory monitor for `LibertyCity.exe` (reads `cAudioManager` and script pool via `ReadProcessMemory`).
- `g3postmsg.cs` / `g3postmsg.exe` — input through `PostMessage` (clicks/keys into the game window without stealing focus).
- `minidump.py`, `dumpstack.py`, `dumpam.py` — UE minidump analysis (needed to debug a crash caused by a wrong entity constant).
- `save_aud.py` — parses the `AUD` block in `GTA3sf*.sav` / `GTAVCsf*.sav` and counts looping/one-shot IDs.
- `vcmon.cs` — memory monitor for `ViceCity.exe` (`cAudioManager`, pools, active samples, channels).
- `inject.cs` / `inject.exe` — injects a test DLL through `CreateRemoteThread(LoadLibraryA)`.
- `vcprobe.c`, `vcprobe2.c`, `vcprobe6.c` — test DLLs: calling `CParticleObject::AddObject`; burst test calling `0x10068F0` 60 times; simulating loaded leaked objects (AudioId 9/35/56 via `0x1006810`).
- `sendkeys.cs` — `SendInput` emulation (for x64 the `INPUT` structure must be 40 bytes, otherwise `SendInput` fails silently).
- `postmsg.cs` — `PostMessage` input without focus.
- Reference sources: re3 (`Jai-JAP/re-GTA`, branch `re3`) — `src/audio/soundlist.h` (`eScriptSounds`), `src/audio/AudioLogic.cpp` (`ProcessLoopingScriptObject`, `ProcessOneShotScriptObject`); reVC (`Jai-JAP/re-GTA`, branch `reVC`); SilentPatch (`CookiePLMonster/SilentPatch`, branch `dev`) for checking the VC hypothesis.

### Original build environment

- Original packages were built with MinGW-w64 / w64devkit (GCC 16.2):
  ```
  gcc -shared -O2 -Wall -fno-stack-protector -o version.dll src\g3audiofix.c -luser32 -lkernel32
  gcc -shared -O2 -Wall -fno-stack-protector -o version.dll src\vcaudiofix.c -luser32 -lkernel32
  ```
- `-fno-stack-protector` removes dependency on `__security_cookie`/CRT initialization, which matters for an early proxy DLL.
- The unified project in this repository is instead a Visual Studio 2022 C++20 project (`GTAAudioFix.sln`), built with MSVC v143 and static CRT (`/MT`), producing the same `version.dll` behavior for both games.

---

## 4. Unified project architecture

### Source files

| File | Responsibility |
|---|---|
| `GTAAudioFix\GameLayout.h/.cpp` | Per-game constants and offsets, executable detection, looping-sound predicate. |
| `GTAAudioFix\AudioFix.h/.cpp` | Hooks, overflow lists, entity/pool cleanup, looping entity restoration, logging calls. |
| `GTAAudioFix\VersionProxy.h/.cpp` | Proxy for all 17 exports of system `version.dll`. |
| `GTAAudioFix\VersionProxy.def` | Export table mapping original `version.dll` names to `Proxy*` implementation functions. |
| `GTAAudioFix\Log.h/.cpp` | Log file creation and writing (`%TEMP%\GTAAudioFix.log`). |
| `GTAAudioFix\DllMain.h/.cpp` | DLL entry point: `DisableThreadLibraryCalls`, `AudioFix::Initialize()`. |
| `GTAAudioFix\GTAAudioFix.rc`, `resource.h` | Windows version resource: version `1.0.0.0`, product description and credits (`Cranch, Flet Shot`). |
| `GTAAudioFix\GTAAudioFix.manifest` | Application manifest: assembly identity version `1.0.0.0`, description with credits (`Cranch, Flet Shot`). |

### Version and credits

- Program version is `1.0.0.0`, stored in both `GTAAudioFix.manifest` (`assemblyIdentity`) and `GTAAudioFix.rc` (`FILEVERSION`/`PRODUCTVERSION` and string fields).
- Credits are `Cranch` and `Flet Shot`, stored in the manifest description, the `Comments`/`CompanyName`/`LegalCopyright` fields and a custom `Credits` string in the version resource.
- Both the manifest and the version resource are embedded into the built `version.dll`.

### Runtime flow

1. The game loads `version.dll` from its own folder (the proxy DLL).
2. `DllMain(DLL_PROCESS_ATTACH)` calls `DisableThreadLibraryCalls` and `AudioFix::Initialize()`.
3. `AudioFix::InstallHooks()`:
   - gets the main module base via `GetModuleHandleW(nullptr)`;
   - initializes the log file `%TEMP%\GTAAudioFix.log`;
   - calls `GameLayout::Detect()`, which reads `GetModuleFileNameW(nullptr, ...)`, extracts the file name, and compares it case-insensitively with `LibertyCity.exe` and `ViceCity.exe` using `CompareStringOrdinal`;
   - if neither matches, writes `GTAAudioFix: unsupported executable, proxy-only mode` and installs no hooks;
   - otherwise selects the game layout, sets `audioManager = gameBase + layout->audioManagerRva`, checks signatures, installs both hooks, and logs a line such as:
     ```
     GTAAudioFix loaded (GTA III - The Definitive Edition): base=... serviceHook=1 createHook=1 used=... type5=... scriptPool=...
     ```

### GameLayout fields

`GameLayout` contains everything that differs between the two games:

- `game` (`Gta3` / `ViceCity`);
- `executableName`, `displayName`, `logPrefix`;
- `audioManagerRva`, `createOneShotRva`, `serviceRva`, `serviceReturnRva`, `destroyEntityRva`, `deleteScriptRva`, `scriptPoolPointerRva`;
- `entityBaseOffset`, `entityStride`, `entityMax`, `entityOrderOffset`, `entityCountOffset`, `scriptIndexOffset`, `scriptTotalOffset`, `scriptMax`;
- `scriptType`, `noSound`, `serviceStackOffset`;
- `cleansScriptPoolObjects` (`true` for GTA III DE, `false` for Vice City DE to match the original VC fix; see section 10).

### Code conventions

The project follows the ELauncher coding style:

- Every function and static variable used in a `.cpp` file is declared in the corresponding `.h` file.
- `.cpp` files include only their own header; all other `#include` directives live in headers.
- Between the last include/pragma and the first code line there are exactly 6 blank lines.
- Tabs for indentation, Allman braces, explicit `== false` / `!= nullptr` comparisons.
- Comments are in English, mostly `/* ... */` above functions or trailing `//` comments.
- All code comments must be in English.

### version.dll proxy details

All 17 exports of the system `version.dll` must be forwarded, not just the functions imported by the game executable:

`GetFileVersionInfoA/W`, `GetFileVersionInfoExA/W`, `GetFileVersionInfoSizeA/W`, `GetFileVersionInfoSizeExA/W`, `GetFileVersionInfoByHandle`, `VerFindFileA/W`, `VerInstallFileA/W`, `VerLanguageNameA/W`, `VerQueryValueA/W`.

**Important lesson from the VC investigation:** the first proxy version exported only the 3 functions imported by `ViceCity.exe` (`GetFileVersionInfoSizeW`, `GetFileVersionInfoW`, `VerQueryValueA`). The game launched but then failed with a UE4 dialog: `A D3D11 compatible GPU (Feature Level 11.0, Shader Model 5.0) is required to run the engine.` After adding all 17 exports (and testing on a test exe), the game launched normally. A proxy DLL must export all exports of the DLL it replaces.

The real `C:\Windows\System32\version.dll` is loaded lazily on the first export call (`EnsureRealVersion`, using `GetSystemDirectoryW` + `LoadLibraryW` + `InterlockedCompareExchangePointer`), not in `DllMain`. Each export resolves its target via `GetProcAddress` and forwards the call, returning `0`/`FALSE` if the real function is unavailable.

**MSVC implementation note:** `winver.h` (included through `Windows.h`) already declares the real functions with `dllimport`, so the proxy implementations are named `ProxyGetFileVersionInfoSizeA`, `ProxyVerFindFileA`, etc. `VersionProxy.def` maps the original export names to these implementations:

```
EXPORTS
    GetFileVersionInfoSizeA = ProxyGetFileVersionInfoSizeA
    ...
```

The unified DLL depends only on `KERNEL32.dll` and `USER32.dll`.

---

## 5. Technical maps

All addresses below are **RVA** (offset from the module base). The real base at runtime is `GetModuleHandleW(nullptr)`.

### 5.1 `cAudioManager`

GTA III DE: RVA `0x514B350`. Vice City DE: RVA `0x521EE40`.

| Offset | Field | Notes |
|---|---|---|
| `+0x00` | `m_bIsInitialised` (uint8) | |
| `+0x02` | `m_bReduceReleasingPriority` (uint8) | VC: set in `ServiceSoundEffects` based on frame counter |
| `+0x03` | `m_nActiveSamples` (uint8) | = 31 (`0x1F`), number of active channels/samples |
| `+0x78` | `m_nActiveQueue` (int32) | 0/1 |
| `+0x7C` | `m_aRequestedQueue[2][31]` | `tSound` = 100 bytes, total `0x1838` bytes |
| `+0x18B4` | `m_aRequestedOrderList[2][31]` (uint8) | |
| `+0x18F2` | `m_nRequestedCount[2]` (uint8) | |
| `+0x18F4` | `m_asActiveSamples[31]` | `tSound` = 100 bytes |
| `+0x2510` | `m_asAudioEntities[N]` | stride `0x30` (48 bytes); GTA III: N=200 (`0x2580` bytes); VC: N=250 (`0x2EE0` bytes) |
| III `+0x4A90` / VC `+0x53F0` | `m_aAudioEntityOrderList[N]` (uint32) | |
| III `+0x4DB0` / VC `+0x57D8` | `m_nAudioEntitiesCount` (uint32) | 0..N |
| III `+0x4DB4` / VC `+0x585C` | `m_anScriptObjectEntityIndices[40]` (int32) | list of one-shot script entities to delete |
| III `+0x4E54` / VC `+0x58FC` | `m_nScriptObjectEntityTotal` (int32) | 0..40 |

Note: in reVC/original, `m_nActiveSamples` is at `+0x03`, not `+0x02`; `+0x02` is the `m_bReduceReleasingPriority` flag.

### 5.2 `tAudioEntity` (48 bytes, stride `0x30`)

| Offset | Field |
|---|---|
| `+0x00` | `int32 m_nType` |
| `+0x08` | `void* m_pEntity` (for script type: pointer to `cAudioScriptObject`) |
| `+0x10` | `uint8 m_bIsUsed` |
| `+0x11` | `uint8 m_bStatus` |
| `+0x12` | `int16 m_awAudioEvent[4]` (offsets `0x12`, `0x14`, `0x16`, `0x18`) |
| `+0x1C` | `float m_afVolume[4]` |
| `+0x2C` | `uint8 m_AudioEvents` |

Initialization of a new script entity (as in `CreateLoopingScriptObject` / `CreateOneShotScriptObject` / `CreateEntity`):

- GTA III DE (`SOUND_NO_SOUND = 0xA7`, script type `5`):
  - `*(uint32_t*)(e+0x10) = 0x00A70001` → `used=1, status=0, event0=0x00A7`;
  - `*(uint32_t*)(e+0x14) = 0x00A700A7` → `event1=0xA7, event2=0xA7`;
  - `*(uint16_t*)(e+0x18) = 0x00A7` → `event3=0xA7`;
  - `*(uint8_t*)(e+0x2C) = 0` (`AudioEvents=0`);
  - `*(int32_t*)(e+0x00) = 5`, `*(uint64_t*)(e+0x08) = obj`, volumes `+0x1C..0x28` = 0.
- Vice City DE (`SOUND_NO_SOUND = 0xCD`, script type `4`):
  - `*(uint32_t*)(e+0x10) = 0x00CD0001` (`used=1, status=0, event0=0xCD`);
  - `*(uint32_t*)(e+0x14) = 0x00CD00CD`;
  - `*(uint16_t*)(e+0x18) = 0x00CD`;
  - `*(uint8_t*)(e+0x2C) = 0`.

**Critical constant warning:** the low byte must be `1` (`used=1`). Writing `0x00010000u | (0xA7 << 16)` produces `0x00A70000` with `used=0`, corrupts the order list, and causes an `EXCEPTION_ACCESS_VIOLATION` (`Rip=0x8`) when loading `GTA3sf9.sav`. Correct value is `0x00000001u | (noSound << 16)` (III: `0x00A70001`, VC: `0x00CD0001`). In GTA III `PlayOneShot` also checks `sound < 0xA6`.

### 5.3 `cAudioScriptObject` (20 bytes) and `CPool<cAudioScriptObject>`

| Offset | Field |
|---|---|
| `+0x00` | `uint16_t AudioId` (ID from script sound enum) |
| `+0x02` | padding |
| `+0x04` | `CVector Posn` (3 floats) |
| `+0x10` | `int32 AudioEntity` (entity id; negative error code, `-3` = no free entity) |

Pool global pointer:

- GTA III DE: RVA `0x53D7478`, capacity **256** (`0x100`; see initialization at `0x109ADB0`, loop `cmp rbx, 0x100`).
- Vice City DE: RVA `0x545DE18`, capacity **192** (`0xC0`).

Pool layout (DE):

- `+0x00` — `m_pObjects` (base array, stride 20 bytes);
- `+0x08` — `m_byteMap` (slot is **occupied** if `(int8_t)map[i] >= 0`, **free** if `< 0`, i.e. top bit set);
- `+0x10` — pool size (256 in GTA III, 192 in VC);
- `+0x14` — index used to search for a free slot.

### 5.4 Save block `AUD`

Format in both games:

```
"AUD\0" (4 bytes)
uint32 size
uint32 count
count * [ int32 handle (4 bytes) + cAudioScriptObject (20 bytes) ]
```

GTA III DE examples:

- `GTA3sf1.sav`: offset `0x2B832`, size=5524, count=230. Records 0..14 are legitimate loops (AudioId 41, 42, 53×2, 44, 48, 57×2, 59, 7, 5, 60, 37, 51, 0); the remaining 215 are leaked one-shots with AudioId 92 (12), 93 (14), 106 (170), 107 (12), 112 (5), 116 (2). Many have `AudioEntity` up to 199 and unique handles.
- `GTA3sf9.sav`: offset `0x2B50A`, count=244: 24 loops (0, 5, 7, 30×2, 32, 37, 41, 42, 44, 48, 51, 53×2, 57×2, 59, 60, 62×2, 64×2, 66×2) and 220 one-shots (92×12, 93×14, 106×174, 107×13, 112×5, 116×2).

Vice City DE examples:

- `GTAVCsf1.sav` (block at offset 311352): count=2; record 1: handle `0x1602`, AudioId `0x33` (51, NEW_WATERFALL), position, AudioEntity 30; record 2: handle `0x1702`, AudioId `0x2B` (43, NEW_BUILDING_STRIP_1), position, AudioEntity 19.
- `GTAVCsf6.sav`: count=2; `GTAVCsf9.sav`: count=0.

On load, `LoadAllAudioScriptObjects` calls `CreateLoopingScriptObject` for every record, creating an entity for every object, including leaked one-shot objects. In GTA III, if there are more objects than free entities (244 objects vs 200 entities, some occupied by peds/vehicles), extra objects remain in the pool with `AudioEntity = -3`.

### 5.5 Audio entity types

GTA III DE (from `InterrogateAudioEntities` jump table at `0xFD3914`, 13 entries, and `DestroyAllGameCreatedEntities` at `0xFEF654`):

- `0` — `AUDIOTYPE_PHYSICAL` (peds/vehicles);
- `1` — `EXPLOSION`; `2` — `FIRE`; `3` — `WEATHER`;
- `4` — unused/service type (handled as deletable in `DestroyAllGameCreatedEntities`);
- **`5` — `AUDIOTYPE_SCRIPTOBJECT`** (key type for the bug; `InterrogateAudioEntities` branch `0xFD32C6`);
- `6`, `7` — bridge/collision/frontend etc.; `8..12` — others. The exact DE order differs from re3; only type 5 matters for the fix.

Vice City DE (confirmed by code):

- `0` = `AUDIOTYPE_PHYSICAL` (peds/vehicles, including replay restoration);
- `1` = `AUDIOTYPE_EXPLOSION`;
- `2` = `AUDIOTYPE_FIRE` (ptr = `&gFireManager`);
- `3` = `AUDIOTYPE_WEATHER`;
- **`4` = `AUDIOTYPE_SCRIPTOBJECT`** (key type for the bug);
- `5` = `AUDIOTYPE_BRIDGE`, `6` = `COLLISION`, `7` = `FRONTEND`;
- `9` = `AUDIOTYPE_FIREHYDRANT` (created in `CParticleObject::AddObject` for `POBJECT_FIRE_HYDRANT`, RVA `0x10EC830`);
- `8`, `10`, `11`, `12`, `13`, `14` — order differs from reVC (e.g. `0x102E18D` creates type 8, `PostInit` `0xFDAE70` creates types 2,5,6,7,10,13,11,12; `DestroyAllGameCreatedEntities` destroys 0,1,3,4,8,9). Only type 4 matters for the fix; do not assume the original enum for 8/9/10/14 without verification.

### 5.6 Script sound IDs

#### GTA III DE

Looping IDs handled by `ProcessLoopingScriptObject` (`0xFE5FA0`):

- `4..73` (PARTY_1..13_LOOP_S/L, STRIP_CLUB, WORK_SHOP, SAWMILL, DOG_FOOD_FACTORY, LAUNDERETTE, CHINATOWN_RESTAURANT, CIPRIANI_RESAURANT, 46_S/47_L, MARCO_BISTRO, AIRPORT, SHOP, CINEMA, DOCKS, HOME, FRANKIE_PIANO, PARTY_1_LOOP, PORN_CINEMA_1..3_S/L, BANK_ALARM, POLICE_BALL, RAVE_LOOP_INDUSTRIAL_S/L);
- `76..77` (POLICE_CELL_BEATING_LOOP_S/L);
- `84..91` (RAVE_1..3_LOOP_S/L, MISTY_SEX_S/L);
- `102` (PRETEND_FIRE_LOOP).

One-shot IDs handled by `ProcessOneShotScriptObject` (`0xFE5200`):

- `78..81` (INJURED_PED_MALE/FEMALE_OUCH_S/L);
- `92..93` (GATE_START/STOP_CLUNK);
- `106..108` (BULLET_HIT_GROUND_1..3);
- `110..111` (TRAIN_ANNOUNCEMENT_1..2);
- `112` (PAYPHONE_RINGING);
- `114..123` (GLASS_BREAK_L/S, GLASS_CRACK, GLASS_LIGHT_BREAK, BOX_DESTROYED_1/2, METAL_COLLISION, TIRE_COLLISION, GUNSHELL_DROP, GUNSHELL_DROP_SOFT).

IDs `0..3` and `74..75` are never one-shots either, so the mod protects them as well. The predicate is:

```c
static int is_looping_script_sound(uint16_t s)
{
    if (s <= 77) return 1;              /* 0..3 protected, 4..73 loops, 74/75 protected, 76/77 loops */
    if (s >= 84 && s <= 91) return 1;   /* RAVE_1..3_LOOP_S/L, MISTY_SEX_S/L */
    if (s == 102) return 1;             /* PRETEND_FIRE_LOOP */
    return 0;
}
```

Anything else on a script entity without pending-cleanup markers is treated as a leaked one-shot object. **Important:** one-shot IDs in GTA III start at 78, not 52 as in Vice City; a check like `AudioId >= 52` is wrong for GTA III.

#### GTA Vice City DE

Looping IDs handled by `ProcessLoopingScriptObject`:

- `0` BANK_ALARM_LOOP, `2` POLICE_CELL_DOOR_SLIDING_LOOP, `4` GARAGE_DOOR_SLIDING_LOOP, `6` SNORING_LOOP, `11` SHOOTING_RANGE_TARGET_MOVING_LOOP, `36..46` NEW_BUILDING_*, `51` NEW_WATERFALL.
- The mod additionally treats legacy `21..34` (BUILDING_*) as looping/protected in case they are used somewhere.

One-shot IDs handled by `ProcessOneShotScriptObject`:

- `3` POLICE_CELL_DOOR_CLUNK, `5` GARAGE_DOOR_CLUNK, `12` SHOOTING_RANGE_TARGET_HIT, `18` WILLIE_CARD_SWIPE, `19` MALE_AMBULANCE_OUCH, `20` FEMALE_AMBULANCE_OUCH, `35` SEAPLANE_LOW_FUEL, `52..54` BULLET_HIT_GROUND_1..3, `56` PAYPHONE_RINGING, `57..60` GLASS_*, `61..62` BOX_DESTROYED_1..2, `63` METAL_COLLISION, `64` TIRE_COLLISION, `65` HIT_BALL, `66` GUNSHELL_DROP, `67` GUNSHELL_DROP_SOFT.

IDs `1, 7..10, 13..17, 47..50` are also not looping (they can be one-shot/special in scripts); the mod treats any non-looping ID as a leaked one-shot. **Important:** VC also has one-shot IDs below 52 (e.g. `RACE_START_1 = 9`, `POLICE_CELL_DOOR_CLUNK = 3`, `SEAPLANE_LOW_FUEL = 35`), so membership in the looping set must be checked, not `AudioId >= 52`.

### 5.7 Key functions

#### GTA III DE (`LibertyCity.exe`)

| RVA | Function / purpose |
|---|---|
| `0xFEDD00` | `cAudioManager::ServiceSoundEffects` (first 5 bytes `48 89 5C 24 20` = `mov [rsp+0x20], rbx`; continuation `0xFEDD05`) |
| `0xFEDA70` | `PlayOneShot` (rcx = AM, edx = entityId, r8w = sound, xmm3 = volume); type 5 branch: `cmp [AM+0x4E54], 0x28; jge skip` |
| `0xFED9B0` | `DestroyEntity` (rcx = AM, edx = id) |
| `0xFEDCA0` | release `cAudioScriptObject` (rcx = obj): sets AudioId=0x7D, Posn=0, AudioEntity=-5, frees pool slot |
| `0xFEF0C0` | allocate `cAudioScriptObject` from pool (rcx unused; returns pointer in rax) |
| `0xFEF150` | `SaveAllAudioScriptObjects` (writes `AUD` block) |
| `0xFEF290` | `LoadAllAudioScriptObjects` (rcx = `AUD` buffer: count at `[rcx+8]`, records at `+0x0C`, stride `0x18`; calls `0xFEF690` for each) |
| `0xFEF390` | wrapper: allocate + fill + `jmp 0xFEF770` (used by some subsystems) |
| `0xFEF5C0` | `DestroyAllGameCreatedEntities` (type 5 → `0xFEDCA0` + `0xFED9B0`) |
| `0xFEF690` | `CreateLoopingScriptObject` (rdx = obj; returns entity id in eax or `-3`) |
| `0xFEF770` | `CreateOneShotScriptObject` (rcx = AM, rdx = obj; first 5 bytes `4C 8B CA 33 D2` = `mov r9, rdx; xor edx, edx`) |
| `0xFEF850` | `PlayOneShot` wrapper for “game” sounds (gets entity id from `[AM+0x54AC]`) |
| `0xFD31D0` | `InterrogateAudioEntities` (rcx = AM, edx = id; jump table over types 0..12; type 5 → `0xFD32C6`) |
| `0xFD32C6` | type 5 branch: if `m_AudioEvents == 1` → `0xFE5200` (one-shot), else `0xFE5FA0` (looping) with `obj->AudioId` |
| `0xFE5200` | `ProcessOneShotScriptObject` (switch over IDs 78..123) |
| `0xFE5FA0` | `ProcessLoopingScriptObject` (switch over IDs 4..102) |
| `0xFEE600` | `ProcessActiveQueues` (large function; contains string `Warning! Unsupported loop count of %d`) |
| `0xFEF400` | per-frame audio update: `rand()`×10, `0xFD3040`, call `ServiceSoundEffects` (`0xFEF487`), `0xFF0110` |
| `0x1035030` | script command handler (including sound commands) |
| `0x103743C` | call to `CreateOneShotScriptObject` (`ADD_ONE_OFF_SOUND`) |
| `0x10374BC` | call to `CreateLoopingScriptObject` (`ADD_CONTINUOUS_SOUND`), handle written to `0x4FCB4A0` |
| `0x1037553` / `0x103755B` | `REMOVE_SOUND`: `DestroyEntity` + object release (`0xFEDCA0`) |
| `0x109ADB0` | initialization of `cAudioScriptObject` pool (size 0x100, stores pointer at `0x53D7478`) |
| `0xFD3040` | helper function (radio/transport) called from `0xFEF400` |

`PlayOneShot` (`0xFEDA70`) check for type 5:

```
cmp dword ptr [rcx + r15*8 + 0x2510], 5   ; type 5
jne other
cmp dword ptr [rcx + 0x4e54], 0x28        ; m_nScriptObjectEntityTotal < 40 ?
jge skip                                  ; otherwise does NOTHING (leak!)
mov word ptr [rcx + r15*8 + 0x2522], r13w ; event[0] = sound
mov byte ptr [rcx + r15*8 + 0x253c], 1    ; m_AudioEvents = 1
movsxd rax, dword ptr [rcx + 0x4e54]
mov dword ptr [rcx + rax*4 + 0x4db4], edx ; indices[total] = id
inc dword ptr [rcx + 0x4e54]              ; total++
```

Cleanup loop at the end of `ServiceSoundEffects` (`0xFEDF43`–`0xFEE007`): iterates `indices[0..total-1]`, releases the object for each entity (inline copy of `0xFEDCA0`: `AudioId=0x7D`, `AudioEntity=-5`, `or byte [map+slot], 0x80`) and calls `DestroyEntity` (`0xFED9B0`), then sets `total = 0`.

#### GTA Vice City DE (`ViceCity.exe`)

| RVA | Function / purpose |
|---|---|
| `0x1004A90` | `cAudioManager::ServiceSoundEffects` (first 5 bytes `48 89 5C 24 18` = `mov [rsp+0x18], rbx`; next instruction `0x1004A95`) |
| `0x1004A95` | continuation of `ServiceSoundEffects` |
| `0x10055B0` | `ProcessActiveQueues` |
| `0x10052E0` | `AddReleasingSounds` |
| `0x1006090` | `ClearRequestedQueue` |
| `0x10060F0` | `ClearActiveSamples` |
| `0x1004740` | `DestroyEntity` (rcx = `cAudioManager*`, edx = id) |
| `0x1004800` | `PlayOneShot` (rcx = AM, edx = entityId, r8w = sound, xmm3 = volume) |
| `0x10068F0` | `CreateOneShotScriptObject` (rcx = AM, rdx = `cAudioScriptObject*`; first 5 bytes `4C 8B CA 33 D2` = `mov r9, rdx; xor edx, edx`) |
| `0x1006810` | `CreateLoopingScriptObject` (rcx unused/AM, rdx = `cAudioScriptObject*`; returns entity id in eax) |
| `0x1004A30` | `cAudioScriptObject::operator delete` / release pool slot (rcx = object) |
| `0x1006200` | allocate `cAudioScriptObject` from pool (returns pointer in rax; rcx unused) |
| `0x1006290` | `SaveAllAudioScriptObjects` |
| `0x10063D0` | `LoadAllAudioScriptObjects` (rcx = `AUD` buffer; count at `[rcx+8]`, records at `+0x0C`, stride `0x18`; calls `0x1006810` for each) |
| `0x1006750` | `DestroyAllGameCreatedEntities` (destroys types 0,1,3,4,8,9; for type 4 deletes object and calls `DestroyEntity`) |
| `0x1004E63`–`0x1004F16` | cleanup loop for one-shot script objects at the end of `ServiceSoundEffects` |
| `0x1050410`–`0x1052569` | script command handler |
| `0x10521E3`…`0x1052245` | `ADD_ONE_OFF_SOUND` branch (calls `0x1006200`, then `0x10068F0` at `0x1052245`) |
| `0x1052251`…`0x10522C8` | `ADD_CONTINUOUS_SOUND` branch (calls `0x1006200`, then `0x1006810` at `0x10522C8`, stores handle in a script variable) |
| `0x1052314`…`0x1052376` | `REMOVE_SOUND` branch (gets object from pool by handle, calls `DestroyEntity` at `0x105236E`, then `delete` at `0x1052376`) |

Note: early notes sometimes swapped `0x1006810`/`0x10068F0` for `ADD_ONE_OFF`/`ADD_CONTINUOUS`; the correct mapping is above (verified by disassembly: `0x10068F0` calls `PlayOneShot`, `0x1006810` does not).

### 5.8 Vice City DE audio backend (`cSampleManager`) — for completeness

- 33 channels: array of `UAudioComponent*` at RVA `0x545D910` (indices 0..32; `ProcessActiveQueues` actually uses 31 channels).
- 3 “special” permanent components at RVA `0x4F71BA8` (music/radio/special channels).
- `0x4F71EE0` — array of sample indices per channel.
- `0x100A9F0` `InitialiseChannel` — destroys the old `UAudioComponent` (vtable `+0x3B8`) and creates a new one (via `0x140ADFBD0`), `SetSound` — `0x142F40FA0`, `Play` — vtable `+0x548`, `Stop` — `+0x558`, `IsPlaying` — `+0x560`, `FadeOut` — `+0x540`.
- `0x100B5D0` `Terminate`, `0x100B770` `StopChannel`, `0x100B800` `StartChannel` (for special channels).
- In `ProcessActiveQueues`, looping sounds check `IsPlaying` via vtable `+0x560` on `0x545D910[channel]`; for new sounds `InitialiseChannel` is called.
- These details helped rule out channel leaks but are not directly involved in the leak.

---

## 6. Leak mechanism (detailed)

1. Game code (C++: `BulletInfo.cpp` — sniper hits; `Glass.cpp` — glass breaking; `Particle.cpp` — `PARTICLE_GUNSHELL_BUMP*`; `Phones.cpp` — payphone ringing; `Train.cpp` — announcements; script command `ADD_ONE_OFF_SOUND`) calls `PlayOneShotScriptObject` / `DMAudio.CreateOneShotScriptObject`.
2. `CreateOneShotScriptObject` (III `0xFEF770`, VC `0x10068F0`):
   - searches for a free slot in `m_asAudioEntities` (III 200, VC 250). In GTA III, if no free slot exists it returns and **does not release** the object (another pool leak);
   - fills the entity: script type (III 5, VC 4), `ptr=obj`, `used=1`, `status=0`, events `SOUND_NO_SOUND`, `AudioEvents=0`;
   - adds the id to `m_aAudioEntityOrderList`, increments `m_nAudioEntitiesCount`;
   - sets `status=1`;
   - calls `PlayOneShot(AM, id, obj->AudioId, 0.0f)`.
3. In `PlayOneShot` (III `0xFEDA70`, VC `0x1004800`), the script type branch:
   ```
   if (m_nScriptObjectEntityTotal < 40) {
       entity.m_awAudioEvent[0] = sound;
       entity.m_AudioEvents = 1;
       m_anScriptObjectEntityIndices[m_nScriptObjectEntityTotal++] = entityId;
   }
   ```
   If `total >= 40`, **nothing happens** — no event and no list entry.
4. At the end of `ServiceSoundEffects` (III `0xFEDF43`–`0xFEE007`, VC `0x1004E63`–`0x1004F16`) the game walks `m_anScriptObjectEntityIndices[0..total-1]`, releases the `cAudioScriptObject` from the pool, calls `DestroyEntity`, then sets `total = 0`.
5. Entities/objects that did not enter the 40-entry list are never deleted: the entity stays `used=1` with script type and `AudioEvents=0`, and the object stays occupied in the script pool (III 256 slots, VC 192 slots). In `ProcessScriptObject` such an entity calls `ProcessLoopingScriptObject(AudioId)`, which for a one-shot ID usually hits `default: return;` — so the sound does not play, but the slot is occupied.
6. `SaveAllAudioScriptObjects` saves **all occupied script pool slots** (including leaked ones) into the `AUD` block. On load they are restored, so the leak is “baked into the save”.
7. When the entity pool fills up (near 200 in III, 250 in VC), `CreateEntity` returns `-3` (`AEHANDLE_ERROR_NOFREESLOT`): new peds/vehicles/script sounds cannot get an entity, and sounds disappear. Permanent entities (frontend, radio, etc.) may keep working, so “almost everything” goes silent.
8. Additional GTA III effect: if a save has more objects than free entities, some **legitimate looping** sounds load without an entity (`AudioEntity=-3`) and stay silent until a slot frees up. The mod heals this by restoring entities.

**Reproduction test (VC DE):** 60 calls to `0x10068F0` in one frame from a separate thread through an injected DLL with objects `AudioId=66` (`GUNSHELL_DROP`):

- before: `entCount=64`, `type4=2`, `scriptPool=2`;
- immediately: `scriptTotal=40`, `type4=62`, `entCount=124`;
- after normal cleanup: `type4=22`, `scriptPool=22` — 20 leaked entities stay forever. Saving would write those 20 objects into `AUD`.

---

## 7. Fix implementation

### 7.1 Overall architecture

`version.dll` is a proxy loader. On `DllMain(DLL_PROCESS_ATTACH)` it disables thread library calls, detects the game executable, checks hook-site bytes (version mismatch protection), installs two hooks, and logs to `%TEMP%\GTAAudioFix.log`. If the executable is not recognized, it stays in proxy-only mode. If signatures do not match, it does not patch and the game runs without the mod.

All 17 system `version.dll` exports are forwarded lazily to `C:\Windows\System32\version.dll` (see section 4).

### 7.2 Hook 1: replace `CreateOneShotScriptObject`

Hook site: III `0xFEF770`, VC `0x10068F0`. First 5 bytes in both games: `4C 8B CA 33 D2` (`mov r9, rdx; xor edx, edx`).

Patching method:

- Allocate a “near” trampoline within ±2 GB of the target using `VirtualAlloc` (search step = allocation granularity, range `0x70000000`, both upward and downward from the target page base).
- Write `48 B8 <addr64> FF E0` (`mov rax, hook; jmp rax`) into the trampoline, flush instruction cache.
- Change target page protection to `PAGE_EXECUTE_READWRITE`, write `E9 rel32` to the trampoline, flush instruction cache, restore protection.
- At hook entry: rcx = `cAudioManager*`, rdx = `cAudioScriptObject*`.

The hook completely replaces the original function:

1. If `audioManager` is not set yet, store the passed `manager`.
2. Check `m_bIsInitialised` and `obj != nullptr`.
3. Search for a free slot in `m_asAudioEntities` (III 200, VC 250, stride 0x30).
4. If no slot — release the object through the delete function (III `0xFEDCA0`, VC `0x1004A30`; the original would leak it) and return.
5. Initialize the entity the same way as the original: script type (III 5, VC 4), `ptr=obj`, `used=1`, `status=0`, `event0..3 = SOUND_NO_SOUND`, volumes 0, `AudioEvents=0`; write id to `order[count]`, `count++`, `status=1`.
6. `sound = *(uint16_t*)obj`; write `event[0] = sound`, `AudioEvents = 1`.
7. If `m_nScriptObjectEntityTotal < 40` — add id to the game's list `indices[total++]`.
8. Otherwise — add id to the mod's own array `currentOverflowIds` (capacity 2048). If that array is also full — delete the object and entity (absolute last resort so nothing leaks).

**Overflow cleanup timing.** An overflow entity cannot be deleted immediately: it must pass through `InterrogateAudioEntities` once, where `ProcessScriptObject` sees `AudioEvents==1` and calls `ProcessOneShotScriptObject`, queuing the sound. Therefore two lists are used:

- on creation, the overflow entity goes into `currentOverflowIds` (`g_new_ids` in the original C code);
- on the next `ServiceSoundEffects` entry: old `previousOverflowIds` (`g_old_ids`) are cleaned, then `previousOverflowIds = currentOverflowIds`, `currentOverflowIds = 0`;
- on the following `ServiceSoundEffects` entry, entities from `previousOverflowIds` are removed: `delete_script_object(obj)` (III `0xFEDCA0`, VC `0x1004A30`), `entity.ptr=0`, `DestroyEntity(id)` (III `0xFED9B0`, VC `0x1004740`).

Result: the overflow sound gets processed and is not lost, while the entity lives one frame longer than a normal one.

### 7.3 Hook 2: `ServiceSoundEffects` entry

Hook site: III `0xFEDD00` (bytes `48 89 5C 24 20` = `mov [rsp+0x20], rbx`, resume `0xFEDD05`), VC `0x1004A90` (bytes `48 89 5C 24 18` = `mov [rsp+0x18], rbx`, resume `0x1004A95`).

The first 5 bytes are replaced with `E9 rel32` to a near trampoline containing:

```
sub rsp, 8                      ; 48 83 EC 08   (stack alignment: rsp%16==8 at entry)
mov rax, <OnServiceEntry>       ; 48 B8 <imm64>
call rax                        ; FF D0
add rsp, 8                      ; 48 83 C4 08
mov [rsp+offset], rbx           ; 48 89 5C 24 <offset>  (overwritten instruction; 0x20 in III, 0x18 in VC)
mov rax, <base+resumeRva>       ; 48 B8 <imm64>
jmp rax                         ; FF E0
```

In the unified project the stack displacement is taken from `GameLayout::serviceStackOffset` (III `0x20`, VC `0x18`), and the resume RVA from `serviceReturnRva`.

`OnServiceEntry` (a C/C++ function with no arguments using global `audioManager` and `gameBase`) runs every frame:

1. Cleans `previousOverflowIds` (see 7.2), moves `currentOverflowIds` → `previousOverflowIds`.
2. If the audio manager is initialized (`audioManager[0] != 0`), scans all entities (III 200, VC 250):
   - for each `used && type == scriptType`: if the id is in the game list `indices[0..total-1]`, or in `previousOverflowIds` / `currentOverflowIds` — skip (pending);
   - otherwise `obj = entity.ptr`; if `obj == nullptr` — clean the entity (`DestroyEntity`); if `AudioId` is not looping (`IsLoopingScriptSound`) — delete the object and `DestroyEntity`, `cleaned++`.
3. GTA III DE only (`cleansScriptPoolObjects = true`): scans the `cAudioScriptObject` pool (pointer at `base+0x53D7478`, size up to 4096 guard) and for each occupied slot with a **non-looping** `AudioId`:
   - if `obj->AudioEntity` points to a valid script-type entity whose `ptr == obj`:
     - if the entity is pending (in the game list / overflow lists) — skip;
     - otherwise `cleanup_entity(id)` (deletes object + entity), `cleaned++`;
   - otherwise (no valid entity — an orphan, typical for objects loaded from an overfilled save) — `delete_script_object(obj)`, `cleaned++`.
   This removes leaked objects invisible to the entity scan (e.g. 244 objects in a save but only 200 entities).
4. If anything was cleaned — log `cleaned N leaked one-shot script entities; now used=... type%d=... scriptPool=...`.
5. Scans the pool: for each occupied slot with a **looping** `AudioId` whose `obj->AudioEntity` does not point to a valid script-type entity with `ptr == obj`, creates a new entity (`create_script_entity`) and writes its id into `obj->AudioEntity` (`+0x10`). If anything was restored — log `restored N looping script entities; used=... type%d=...`.

The looping-ID criterion is critical and differs per game — see section 5.6. In the unified project it is implemented in `GameLayout::IsLoopingScriptSound`.

### 7.4 `create_script_entity`

Repeats inlined `CreateEntity` for the script type:

- searches for the first slot with `used==0` among all entities; if none, or `m_nAudioEntitiesCount >= entityMax`, returns `-3`;
- `type = scriptType` (III 5, VC 4), `ptr = obj`;
- III: `*(uint32_t*)(e+0x10) = 0x00A70001` (`used=1,status=0,event0=0xA7`), `*(uint32_t*)(e+0x14) = 0x00A700A7`, `*(uint16_t*)(e+0x18) = 0x00A7`;
- VC: `*(uint32_t*)(e+0x10) = 0x00CD0001`, `*(uint32_t*)(e+0x14) = 0x00CD00CD`, `*(uint16_t*)(e+0x18) = 0x00CD`;
- volumes `+0x1C..0x28` = 0, `AudioEvents = 0`;
- `order[count] = id`, `count++`, `status=1`;
- returns id.

**Important:** the low byte of the `+0x10` word must be `1` (`used=1`). The wrong constant `0x00010000 | (0xA7 << 16)` gives `0x00A70000` (`used=0`), corrupts the order list, and crashes the game during restoration.

`DestroyEntity` is called via III `0xFED9B0` / VC `0x1004740` (`rcx = AM`, `edx = id`); object release via III `0xFEDCA0` / VC `0x1004A30` (`rcx = obj`).

### 7.5 Signature checks and version mismatch

Before patching, the mod checks bytes:

- GTA III DE:
  - `0xFEDD00`: `48 89 5C 24 20`;
  - `0xFEF770`: `4C 8B CA 33 D2`.
- Vice City DE:
  - `0x1004A90`: `48 89 5C 24 18`;
  - `0x10068F0`: `4C 8B CA 33 D2`.

If bytes do not match, the hook is not installed and the log gets `... signature mismatch`; the game continues without the mod. This is mandatory for future game updates and for porting to other versions/games.

### 7.6 Logging

Unified log path: `%TEMP%\GTAAudioFix.log`. Each line is prefixed with local time `[HH:MM:SS]`.

Typical lines:

- `GTAAudioFix: unsupported executable, proxy-only mode`
- `GTAAudioFix loaded (GTA III - The Definitive Edition): base=... serviceHook=1 createHook=1 used=0 type5=0 scriptPool=-1`
- `GTAAudioFix loaded (GTA Vice City - The Definitive Edition): base=... serviceHook=1 createHook=1 used=... type4=... scriptPool=...`
- `cleaned N leaked one-shot script entities; now used=... type5=... scriptPool=...` (or `type4` in VC)
- `restored M looping script entities; used=... type5=...`
- `GTA3AudioFix ServiceSoundEffects signature mismatch: ...` / `VCAudioFix ...` (prefix from `GameLayout::logPrefix`)

Original separate packages used `%TEMP%\GTA3AudioFix.log` and `%TEMP%\VCAudioFix.log`; the unified project writes to `%TEMP%\GTAAudioFix.log`.

### 7.7 Build

Unified project:

- Open `GTAAudioFix.sln` in Visual Studio 2022, select `Release | x64`, build.
- Or build from a Developer Command Prompt with `msbuild GTAAudioFix.sln /p:Configuration=Release /p:Platform=x64`.
- Output: `x64\Release\version.dll`, also copied to `version.dll` in the project root.
- The project uses MSVC v143, C++20, static CRT (`MultiThreaded`), `VersionProxy.def`, and depends only on `KERNEL32.dll` and `USER32.dll`.

Original packages built with MinGW-w64 / w64devkit (GCC 16.2):

```
gcc -shared -O2 -Wall -fno-stack-protector -o version.dll src\g3audiofix.c -luser32 -lkernel32
gcc -shared -O2 -Wall -fno-stack-protector -o version.dll src\vcaudiofix.c -luser32 -lkernel32
```

Check exports (must be 17):

```
python -c "import pefile; pe=pefile.PE('version.dll'); print(len(pe.DIRECTORY_ENTRY_EXPORT.symbols))"
```

Original GTA III DLL: size 55,126 bytes, SHA-256 `DA889BA5BF428DA94CE65E62DCD7C20701F30930618FF5AD3C8DD0FD392A43D3` (matches the file installed in the game). Original VC DLL: size 54,617 bytes.

### 7.8 Differences between the unified project and the original packages

- One DLL and one solution instead of two separate C projects.
- Executable detection at runtime selects the GTA III or Vice City layout.
- One log file `%TEMP%\GTAAudioFix.log` instead of two separate log names.
- Code is split into classes (`GameLayout`, `AudioFix`, `Log`, `VersionProxy`) following ELauncher conventions: declarations in `.h`, includes only in `.h`, 6 blank lines between includes and code, tabs, English comments.
- MSVC build with `.def` export aliases; the proxy implementation functions are named `Proxy*` because `winver.h` already declares the original names with `dllimport`.
- GTA III orphan pool cleanup (`cleansScriptPoolObjects`) is enabled for GTA III and disabled for Vice City to match the original VC fix. The GTA III guide recommends considering enabling the same pool scan for VC in case a heavily corrupted VC save contains pool objects that never got an entity; this is a safe future enhancement if such a save is reported.

---

## 8. Verification and test results

### Memory monitors

- `g3mon.cs` reads `cAudioManager` via `ReadProcessMemory` (`base + 0x514B350`, 0x5000 bytes): `init` (`+0x00`), `entCount` (`+0x4DB0`), used count and type distribution (`+0x2510`, 200×0x30), `scriptTotal` (`+0x4E54`), `orderBad` (id >= 200 in order list); pool at `base+0x53D7478`: `size`, `used`, `loop`, `one`, `noEnt` (`AudioEntity < 0`), `badEnt` (`AudioEntity >= 0` but entity invalid), `freeIdx`, AudioId distribution.
- `vcmon.cs` reads `cAudioManager` at `base + 0x521EE40`: `entCount` (`+0x57D8`), used count and type distribution, `m_nActiveSamples` (`+0x03`), queues, `m_nRequestedCount`, active samples, components at `0x545D910` and `0x4F71BA8`, `scriptTotal` (`+0x58FC`), pool at `base+0x545DE18` (occupied slots = `(int8_t)map[i] >= 0`).

### Injection and test DLLs

- `inject.exe`: `OpenProcess` → `VirtualAllocEx` → `WriteProcessMemory` (DLL path) → `CreateRemoteThread(LoadLibraryA)`.
- `vcprobe2.c`: separate thread calls `0x1006200` (object allocation), sets `AudioId=66`, calls `0x10068F0` 60 times, logs `type4` before/after. Used to reproduce the leak and verify its elimination.
- `vcprobe6.c`: creates 3 objects with `AudioId = 9, 35, 56` and calls `0x1006810` (like `LoadAllAudioScriptObjects` on save load), simulating leaked save objects.
- `vcprobe.c`: tests fire hydrant particle creation via `CParticleObject::AddObject` (`0x10EC830`); not needed for the fix but useful as an example of calling game functions from a DLL.
- `g3postmsg.exe` (`PostMessage`): clicks/keys into the `LibertyCity` window. Main menu: “ПРОДОЛЖИТЬ” (click ~320,1010 at 2560×1440) loads the latest save. Pause key `1B`, navigation arrows (`26` up, `28` down), select `0D`.

### Test results

| Test | Result |
|---|---|
| Launch `LibertyCity.exe` with `version.dll` (17 exports) | Normal launch, log `GTAAudioFix loaded (GTA III - The Definitive Edition): ... serviceHook=1 createHook=1 ...` |
| Load `GTA3sf1.sav` (230 objects: 215 one-shot + 15 loops) | `cleaned 215 leaked one-shot script entities; now used=32 type5=15 scriptPool=15`; monitor: `type5=15, scriptPool=15, one=0, noEnt=0, badEnt=0`; script then added 5 loops → `type5=20, scriptPool=20`, game works |
| Load `GTA3sf9.sav` (244 objects: 220 one-shot + 24 loops) | `cleaned 220 leaked one-shot script entities; now used=33 type5=16 scriptPool=24` + `restored 8 looping script entities; used=41 type5=24`; monitor: `type5=24, scriptPool=24, one=0, noEnt=0, badEnt=0` |
| Game after loading (movement, world loading) | `entCount=used` (112/118 etc.), `type5=20(st=20)`, `orderBad=0`, pool stable |
| Live game | periodic `cleaned 1 leaked one-shot script entities; ... type5=21 scriptPool=20` — mod cleans one-shot entities created by the game bypassing the hook; no accumulation |
| Debugging wrong `used=0` constant | Crash on loading `GTA3sf9.sav` (`Rip=0x8`), minidump analysis with `minidump.py`/`dumpstack.py`; after fixing constant the crash disappeared |
| VC DE 60 one-shot sounds per frame | Without mod: `type4: 2 → 62 → 22` (20 leaked), `scriptPool=22`; with mod: `type4: 2 → 62 → 2` (no leak) |
| VC DE 3 “loaded from save” leaked objects (AudioId 9, 35, 56) | Without mod: stayed forever; with mod: `type4: 2 → 5 → 2` in <1 s; log `cleaned 3 leaked one-shot script entities; now used=59 type4=2 scriptPool=2` |
| VC DE game launch with `version.dll` next to exe | Normal launch, main menu, save loading, hooks active |
| Unified proxy test in a standalone test exe | `LoadLibraryW(L"version.dll")` + `GetProcAddress("GetFileVersionInfoSizeW")` forwarded to system `version.dll`, returned valid size; log got `GTAAudioFix: unsupported executable, proxy-only mode` |

---

## 9. Installation, removal, log

- Installation: copy `version.dll` into `Gameface\Binaries\Win64\` next to `LibertyCity.exe` (GTA III DE) or `ViceCity.exe` (VC DE).
- Removal: delete `version.dll` from that folder.
- Log: `%TEMP%\GTAAudioFix.log`.
- When loading an old corrupted save, the log shows `cleaned N leaked one-shot script entities; now used=... type5/type4=... scriptPool=...` and, if some loops did not get an entity, `restored M looping script entities; used=... type5/type4=...`.
- Saves are cleaned in memory on load; to persist the cleaned state in the save file, save again in game. Original user save backups were kept in `savebackup/` in the research workspace; the profile saves themselves were not modified.

---

## 10. Limitations and known boundaries

1. The fix addresses the reproduced mechanism — leaking one-shot script sounds due to overflow of the 40-entry list and orphan objects in the GTA III script pool. This explains both “the longer you play, the fewer sounds” and “gets baked into the save”; it was confirmed on real saves (215 and 220 leaked objects).
2. The mod **does not delete** legitimate looping script objects (looping AudioId) — they cannot be distinguished from intentional ambient loops. If a save contains duplicate loops or leaked loops (a script forgot `REMOVE_SOUND`), the mod keeps them; cleaning duplicate `(AudioId, position)` pairs is a separate task if ever needed.
3. One-shot entities created by the game/script bypassing the hooked `CreateOneShotScriptObject` (through `CreateLoopingScriptObject` with a one-shot ID) are not intercepted at creation; the mod cleans them on the next frame (log `cleaned 1 ...`). There is no accumulation, and the game does not play such sounds anyway (their IDs are not handled by `ProcessLoopingScriptObject`). If interception is needed, `CreateLoopingScriptObject` (III `0xFEF690`, VC `0x1006810`) could also be hooked and one-shot IDs routed through `HookCreateOneShotScriptObject`.
4. In Vice City DE the original fix does not scan the pool for orphan non-looping objects; the unified project preserves this (`cleansScriptPoolObjects = false`). In a heavily corrupted VC save, orphan pool objects without entities could remain; enabling the same pool pass as GTA III is recommended if such a save appears.
5. Addresses/RVAs are tied to version `1.0.113.49697469`. For another version, new RVAs must be found and signatures checked; the fix logic stays the same.
6. Unrelated game crashes (including the autosave load crash mentioned by the user during testing) are not caused by the sound leak and are not fixed by this mod.
7. In the VC profile at investigation time (`GTAVCsf1.sav`, `sf6`, `sf9`) there were only 2/2/0 legitimate script objects — no corrupted VC save was available. The save persistence mechanism was verified by code (`SaveAllAudioScriptObjects`/`LoadAllAudioScriptObjects`) and by simulating loaded leaked objects.

---

## 11. Porting to other games and versions

### GTA San Andreas – The Definitive Edition

SA has a **different** audio architecture: there is no `cAudioManager` with `m_asAudioEntities`/`cAudioScriptObject` in the same form; it uses `CAudioEngine`, `CAESoundManager`, `CAEPedSpeechAudioEntity`, etc. The same 40-slot script sound bug most likely **does not exist** in SA. However the symptom “the longer you play, the fewer sounds, and it persists in saves” may have a different cause:

1. Clarify with the user/reproduce: which sounds disappear (SFX, speech, radio, engines), how fast, whether it reproduces after loading a save and after restarting the game.
2. Check what SA saves store related to sound (original SA saves contain world/script state; the audio manager is usually reinitialized; if the symptom persists after restart, look for saved script variables/objects that recreate the leak).
3. Find the sound manager and its pools in `SanAndreas.exe`: `CAESoundManager` (sound/channel array), `CAudioEngine`; look for fixed arrays with bounds checks, active sound counters, releasing/queued sound lists; monitor them via `ReadProcessMemory` during long play.
4. Check for a similar list overflow (fixed array of N elements where an element is not freed on overflow). Look for `if (count < N) ... else` without cleanup, like in VC/III.
5. If a mechanism is found, make a separate mod with SA-specific RVAs/signatures; do not reuse III/VC hooks directly. Choose the proxy DLL based on `SanAndreas.exe` imports and export all exports of the replaced DLL (see the `version.dll` / D3D11 lesson).

### General methodology for other games/versions

1. **Find the sound manager**: error strings, RTTI (if present), xrefs to strings, entity/channel arrays.
2. **Recover structure layout** by disassembly (offsets, sizes, strides) and verify via live memory reads.
3. **Monitor counters in a live game**: total occupied entities/channels, distribution by type; look for growth that does not drop after actions.
4. **Check saves**: find audio-state save block(s); if the leak gets into them, that is the key to the cause.
5. **Look for fixed limits and overflows**: `cmp count, N`, arrays of N, cleanup loops that only visit registered elements; check what happens to elements beyond the limit.
6. **Reproduce**: call the problematic path N+1 times per frame through an injected DLL (or via game script) and confirm the counter does not return to its original value.
7. **Implement the fix**: either bypass/raise the limit (keeping overflow sounds in your own list) or release extras; always clean already leaked entities and orphan pool objects on save load/runtime; restore objects that lost their entity.
8. **Verify**: leak-free burst test, simulated loaded leaked state, launch with proxy DLL, load saves; on real corrupted saves compare cleaned counts with `save_aud.py`.
9. **Protection**: check signatures before patching, write a log, no-op on version mismatch.
10. **Be careful with constants**: verify field bytes (especially `used=1`) in the disassembly/memory; a one-bit error corrupts lists and crashes the game.

### About future-proofing with signature scanning

For game updates where RVAs move, the long-term approach is pattern/signature scanning of executable memory instead of fixed RVAs: search for masked byte patterns of functions, resolve RIP-relative references to globals (`cAudioManager`, script pool pointer), validate multiple candidates, and fall back to proxy-only mode with a log message if anything is not found. This is an improvement over hardcoded RVAs, but it is not a 100% guarantee: updates can change code generation, register allocation, structure layouts, and constants as well. The current unified project still uses the tested fixed RVAs with strict signature checks.

---

## 12. Tools inventory (merged from both original archives)

```
GTA3AudioFix_III_DE/tools/
├── README_TOOLS.txt
├── g3mon.cs / g3mon.exe          — cAudioManager/pool monitor (ReadProcessMemory)
├── g3postmsg.cs / g3postmsg.exe  — PostMessage input for LibertyCity
├── save_aud.py                   — AUD block parser for GTA3sf*.sav
├── g3refs.py, g3dis.py, g3find.py, g3xref.py, g3refs_to.py, g3peinfo.py — PE/disassembler tools
├── sigscan.py                    — VC → III function signature transfer
├── scan_type5.py, parse_re3.py   — helper scanners
├── minidump.py, dumpstack.py, dumpam.py — UE minidump analysis
├── reference_soundlist.h         — eScriptSounds enum (GTA III, from re3)
└── analysis/                     — Python utilities from VC stage:
                                    refs.py, vcdis.py, funcgroups.py, fullscan.py,
                                    xref2.py, datarefs.py, rtti.py, globalscan.py,
                                    xrefs.py, peinfo.py

VCAudioFix_VC_DE/tools/
├── README_TOOLS.txt
├── vcmon.cs                      — cAudioManager/pool monitor via ReadProcessMemory
├── inject.cs                     — DLL injection via CreateRemoteThread(LoadLibraryA)
├── sendkeys.cs                   — SendInput (keyboard/mouse; correct x64 INPUT struct)
├── postmsg.cs                    — PostMessage input (works without focus)
├── vcprobe.c                     — example of calling CParticleObject::AddObject
├── vcprobe2.c                    — burst test: 60 calls to CreateOneShotScriptObject
├── vcprobe6.c                    — simulate leaked save objects (AudioId 9/35/56)
└── analysis/                     — PE/capstone utilities:
                                    refs.py, vcdis.py, funcgroups.py, fullscan.py,
                                    xref2.py, datarefs.py, rtti.py, globalscan.py,
                                    xrefs.py, peinfo.py
```

---

## 13. Checklist for AI agents

- [ ] Read sections 1, 2, 4, and 6; clarify with the user whether the problem still exists and on which game version.
- [ ] Verify that `LibertyCity.exe` / `ViceCity.exe` is version `1.0.113.49697469` (or find new RVAs via signatures/strings/xrefs).
- [ ] Verify that `version.dll` in `Gameface\Binaries\Win64` is GTAAudioFix (log should contain `GTAAudioFix loaded (GTA III ...)` or `(GTA Vice City ...)`, both hooks `=1`).
- [ ] Check `%TEMP%\GTAAudioFix.log` after loading a save: look for `cleaned N leaked one-shot script entities` (and `restored M looping script entities` if needed).
- [ ] If the problem remains: parse the save's `AUD` block with `save_aud.py` (count loops/one-shots, list AudioIds), check for leaked looping objects/duplicates, and extend the fix if necessary.
- [ ] For a heavily corrupted VC save: consider enabling `cleansScriptPoolObjects` for Vice City as well (GTA III-style orphan pool cleanup).
- [ ] For SA DE: do not reuse III/VC hooks; investigate `CAESoundManager`/`CAudioEngine`, saves, and reproduce the symptom.
- [ ] When building a proxy DLL: export ALL exports of the replaced system DLL and verify the game launches (D3D11/UE4 is sensitive to incomplete proxies).
- [ ] When editing source: keep all comments in English, declare all functions/variables in headers, keep includes only in headers, and keep exactly 6 blank lines between includes and code.
