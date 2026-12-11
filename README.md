# Illuminated Core Framework - SKSE plugin

Copyright (C) 2026 izzydoingit. GPL-3.0-or-later, see `LICENSE`.

One plugin for every Illuminated mod. Each mod's own download carries its data, its MMSF manifest and a small module file; the
part of this plugin a module file names runs only while that mod is installed.

## Where it stands
The kernel only. It loads, reads the manifests and its own settings file, finds the lighting the game draws with once at data
load (Community Shaders, ENB or Vanilla), shows its menu section and answers DevBench. It carries the hook table every part will
share (no hook is written while no part asks for one), the dimmer's keys, the light composer and the object-light library's
data reader (all tested off the game), and its testing build a test part that tries the engine's own light dimmer on the game's
casting light and on one light of its own, with a slider, through DevBench. It also carries the interface for other mods
(Papyrus and SKSE plugins, below). No mod's
part is built in yet: Illuminated - Spell Lighting NG, RELight - Spell Lighting NG, Illuminated - Creature Lighting NG,
Illuminated - Soul Gem Hub and Dynamic Wards each still ship a plugin of its own, and each moves in here in turn. Nothing here is
released.

## What it does
- When the game starts (SKSE's post-load message, before any hook of a part is written) it reads the module files
  `SKSE\Plugins\IlluminatedCore\Modules\<part>.json` (at most 64 files, at most 64 KB each): the part each wakes and the MMSF
  manifest of the mod. It then opens the files MMSF reads as manifests (`SKSE\Plugins\*settings.json`, the `.json` in lower
  case, as MMSF itself picks them - the format of Mini's Micro-Systems Framework): the mod's version and the range of this core
  it runs with. It opens at most 512 of them, other mods' settings files of that name counted too; the rest stay unread (the
  Problems found page and the log say how many, the message box too unless earlier lines fill it), and a mod whose manifest
  was among them is shown as having none, unless a reason earlier in the order below names it first. A file MMSF passes
  over (no `"MMSFManifest": true`, no `id` or `version`) is passed over here too, and no other mod's file is named as a fault.
- A part stays off when its module file is broken, when one mod is installed twice, when two mods that light the same
  spells are both installed, or when an old version of the mod still runs, each said in a line of its own; and otherwise for the first of these that holds, checked in this
  order: this core does not have the part; the mod's MMSF manifest is missing, installed twice or one the core cannot use
  (such as a version of four numbers, or a field holding a value MMSF cannot read, so MMSF reads none of it); the mod is
  older than this core runs; it needs a core outside this one; it needs something this core does not have. A mod is named
  with that first reason only: one whose part this core does not have is not also named for a missing MMSF manifest. Every
  line is on the menu's Problems found page and in `IlluminatedCore.log`; the ONE message box at the main menu holds the
  ones MMSF's own box does not already say (a range of the core not met and an id held twice are MMSF's) - and those too
  whenever MMSF may not have read the same files: MMSF not loaded, the core's own MMSF manifest missing, doubled or from
  another version, or a mod's MMSF manifest starting with a byte order mark. The box shows the first five of those lines at
  most, fewer when they pass 600 characters, and counts the rest. A requirement itself is never in the box: MMSF not
  loaded, or the core's own MMSF manifest missing or not matching this core, is named on the Problems found page and in
  `IlluminatedCore.log`; SKSE Menu Framework not loaded is named in `IlluminatedCore.log` only, since without it there is no
  menu and no Problems found page. MMSF and SKSE Menu Framework are checked for being loaded, not for their versions.
- A switch per part, and one per mod using the interface, on the menu's Installed page, kept in
  `SKSE\Plugins\IlluminatedCore\Settings.ini`; a change takes hold from the next game start.
- With no mod installed it runs nothing: no hook, no event sink, no task.

## A mod's two files
The module file, `SKSE\Plugins\IlluminatedCore\Modules\illuminated.json`:
```json
{
  "format": 2,
  "module": "illuminated",
  "title": "Illuminated - Spell Lighting NG",
  "mmsf": "IlluminatedSpellLightingNG",
  "needs": ["record-slots"]
}
```
`title` and `needs` are optional. `mmsf` is the `id` of the mod's MMSF manifest, which holds the versions:
`SKSE\Plugins\IlluminatedSpellLightingNGsettings.json`:
```json
{
  "MMSFManifest": true,
  "id": "IlluminatedSpellLightingNG",
  "version": "4.0.0",
  "compatibility": [
    { "id": "IlluminatedCoreFramework", "minimumVersion": "1.0.0", "maximumVersion": "1.99.99", "Required": true,
      "notification": "Illuminated - Spell Lighting NG 4.0 needs Illuminated Core Framework 1.0.0 or newer." }
  ]
}
```
Nothing of the core is written inside the MMSF manifest: MMSF saves that file back from its own fields when one of its
settings is changed. The core reads three version parts at most (`1`, `1.2`, `1.2.3`); `maximumVersion` and
`notification` are optional, the notification plain text on one line, at most 200 characters. The core ships its own MMSF
manifest, `IlluminatedCoreFrameworksettings.json`, so MMSF checks every mod's range itself.

## Requires
SKSE, Address Library for SKSE Plugins, SKSE Menu Framework, Mini's Micro-Systems Framework (MMSF) and Luma Utility - all
required; without SKSE Menu Framework there is no menu, and `IlluminatedCore.log` says so (no box). Skyrim VR: SKSE VR and the VR
version of Address Library, 0.295.0 or newer (the lights' pulse and fade need it; with an older one they stay steady), with the
VR build (a build on the wrong game stays off and says so in a box); SKSE Menu Framework has no VR version, so on
VR there is no menu and the switches are set in `Settings.ini` by hand: make `Data\SKSE\Plugins\IlluminatedCore\Settings.ini`
(plain text, UTF-8) with a `[Modules]` section of `<part> = on` / `off` lines and a `[Mods]` section of
`<the mod's name as it names itself> = on` / `off` lines - for example `[Mods]` and below it `Example Glow = off` (the example script's name) -
and start the game again; a change takes hold from the next start. The VR build is compiled, never played by the author.

## Settings
SKSE Menu Framework > Illuminated Core Framework, saved to `Data\SKSE\Plugins\IlluminatedCore\Settings.ini`.

## For other mods
Three ways in, each kept working across versions (the wiki has every format and call):
- Data files: a module file and an MMSF manifest of the mod's own (above), plus the data format of the part it uses.
- Papyrus: `papyrus/IlluminatedCore.psc` (compiled `papyrus/Scripts/IlluminatedCore.pex`) - the core's version, the lighting
  found, whether a part is awake, shares, and the core's moments as the mod event `IlluminatedCore_Moment`.
  `papyrus/IlluminatedCoreExample.psc` is a small working example.
- SKSE plugins: copy `src/IlluminatedCoreAPI.h` (MIT, the only file of this repository under that licence) and ask for the
  interface through the export `IlluminatedCore_RequestPluginAPI` at SKSE's post-load message; the header checks the version and
  size it gets back. The rules every call is held to are in `src/ApiRules.h`, tested in `tests/testcore.cpp`.
The light calls are part of the interface already and answer "not yet" until the object-light library is built in.
Every mod that names itself to the interface is listed by name and author on the menu's Installed page under "Mods using the
framework", with its own switch (`[Mods]` in `Settings.ini`), and in DevBench's `inspect kind=illuminatedcore` as `users`.

## Building
`build.bat` (git, xmake 3 and the Visual Studio C++ tools): CommonLib at the pinned commit, the DLL, then the off-game tests
(`tests/testcore.cpp`: the game-free readers in `src/*Text.h` and the check sets the shared headers carry). For Skyrim VR:
run `build.bat` once first (it fetches CommonLib into `lib\commonlibsse-ng` at the pinned commit), then
`git -C lib\commonlibsse-ng submodule update --init extern/openvr`, then `build.bat` with `GLOW_VR=1` set (a VR-only build).

## Credits
The versions and their checks are Mini's Micro-Systems Framework's by minizbot2012 (GPL-3.0): each mod declares them in an
MMSF manifest, which MMSF reads and warns about, and the core reads the same files to decide which part runs. None of MMSF's
code is used.

## Third-party files
`src/SKSEMenuFramework.h` is SKSE Menu Framework's own header by Thiago Kaique, copied unchanged from
[SKSE-Menu-Framework-3-Example](https://github.com/QTR-Modding/SKSE-Menu-Framework-3-Example), MIT licensed
(see `src/SKSEMenuFramework.LICENSE.txt`).

`src/DevBenchAPI.h` and `src/DevBenchAPI.cpp` are devbench's own interface files, MIT licensed by
devbench's author (see `src/DevBenchAPI.LICENSE.txt`) and copied unchanged. devbench is not required.
