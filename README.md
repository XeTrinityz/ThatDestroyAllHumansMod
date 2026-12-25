# That Destroy All Humans! Mod

An in-game mod menu for Destroy All Humans! on PC, the 2020 remake. It works with keyboard and mouse or a controller, and nothing changes in the game until you turn a row on.

The menu runs on [xtkit](https://github.com/XeTrinityz/xtkit), the kit my mods share.

## What it does

The menu has a page for each part of the game.

- Player: invincibility, the shield, jetpack, move speed, jump, gravity, size and noclip. Mind powers and the Holobob. Every outfit, to wear or unlock.
- Weapons: ammo, one-hit kills, fire rate and range.
- Saucer: get in or out anywhere, repairs, speed, how high and low it goes, and its weapons.
- Progress: every upgrade in Pox's lab and every mission, from anywhere. DNA, and shortcuts for the mission you're on.
- World: the alert level, reinforcements, game speed, and a list of people, animals, vehicles and pickups to spawn.
- Markers: Furon Probes, challenges, landing sites, pickups, enemies, civilians, animals and vehicles.
- Travel: teleport to anything the markers can find or to a spot you marked, or go to any area you've opened and the mothership.
- Tools: backups of your saves, field of view, frame limit and hiding the HUD.
- Settings: layout, menu size and side, opacity, the open key and the controller options.

Most rows are switches and sliders, and putting one back puts the game back. Rows that are on stay on through loads and game restarts. Others are one-off actions. DNA, upgrades, outfits and finished missions stay in your save, so make a backup in Tools first.

Rows that can't work right now, like most rows in the main menu, show a lock and the reason.

## Requirements

- Destroy All Humans! (2020) on Steam, build 6184983. Other stores haven't been tested. It isn't for the 2005 game or for Destroy All Humans! 2.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) x64. It comes in the zip as `winmm.dll`.

## Install

1. Open the game folder. In Steam, right-click Destroy All Humans!, then Manage, then Browse local files.
2. Copy the `DH` folder from the zip into it and let it merge. You end up with `winmm.dll` next to `DH-Win64-Shipping.exe` in `DH\Binaries\Win64`, and `plugins\ThatDestroyAllHumansMod.asi` beside it.
3. Start the game.

If another mod already gave you an ASI loader as `winmm.dll`, `version.dll` or `dinput8.dll`, keep yours and copy only the `plugins` folder.

When you update, copy the new files over the old ones. Your settings and backups stay.

## Controls

The menu has two layouts. Keyboard and mouse gets a window you click around in. A controller gets a sheet at the side of the screen. It follows whatever you used last, and Settings can pin one.

| Action | Keyboard | Controller |
|---|---|---|
| Open or close | F1 | Both sticks pressed in |
| Look around, or go back to the menu | Middle mouse | |
| Move | Arrow keys | D-pad |
| Change a value | Left, Right | D-pad left, right |
| Select or toggle | Enter | A |
| Back | Backspace | B |
| Previous or next tab | Page Up, Page Down | LB, RB |
| Reset a row | Delete | Y |
| A row's options | Space | X |

The game keeps running while the menu is open. You can change the open key in Settings, and turn off opening with the sticks there too.

### Hotkeys

With keyboard and mouse, point at a switch, slider, choice or button, press B and then the key you want, like F2 or Shift + F2. You can also click the small keycap after its name. Backspace takes it off again. The key works with the menu open or closed, and a message says what it did. On a slider it goes between the normal value and yours.

## Settings, backups and logs

Everything lives in `Win64\plugins\ThatDestroyAllHumansMod`.

- `settings.toml` holds your settings and hotkeys. Delete it to go back to defaults.
- `saves` holds the backups you make in Tools. Restoring one puts every save slot back when you next start the game, and what you have then is backed up first.
- `logs\ThatDestroyAllHumansMod.log` is this run. `logs\ThatDestroyAllHumansMod.prev.log` is the run before.

When the game starts, the mod asks GitHub if there's a newer version and tells you if there is. It never downloads anything. Turn it off with Check for Updates in Settings, on the About tab.

## Other mods

The mod changes no game files. A pak mod that changes the same value as a row can clash with it, so leave that row alone or take the other mod out.

If a game update breaks something, the rows that need it stop working and the rest of the menu keeps going.

## Reporting a problem

Send `ThatDestroyAllHumansMod.log` from the run where it went wrong. If the game crashed or you restarted it, send `ThatDestroyAllHumansMod.prev.log` too.

## Known limits

- The game saves when you switch areas or go back to the main menu. If you close the window before that, you lose what you bought or unlocked since.
- Outfits are shared by all your save slots. Unlocking one unlocks it everywhere.
- Finish the Mission waits until you've played for a few seconds. The game crashed once when a mission ended right as it began.
- One-Hit Kills leaves bosses alone unless you turn on Bosses Too, which can skip parts of the fight.
- Challenges outside Turnipseed Farm stay closed until you've played the farm's one of the same kind. The game does that on its own.
- I tried Finish the Mission in the first 20 missions, not in the last three.

## Uninstall

Delete `winmm.dll`, `plugins\ThatDestroyAllHumansMod.asi` and the `plugins\ThatDestroyAllHumansMod` folder from `DH\Binaries\Win64`. Copy your backups out of the `saves` folder first if you want to keep them. Keep `winmm.dll` if another mod uses it.

## Building

You need Visual Studio 2022 or newer with the C++ desktop workload and its CMake tools. vcpkg comes with Visual Studio.

The mod builds on xtkit. Clone it into `external\xtkit`, or set `XTKIT_DIR` to a checkout you already have.

```
git clone https://github.com/XeTrinityz/xtkit.git external/xtkit
powershell -NoProfile -ExecutionPolicy Bypass -File dev/build.ps1 -Preset release
python external/xtkit/dev/pack.py
```

The zip is written to `dist`. `pack.py` needs `pefile` (`pip install pefile`).

## Credits

- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG, MIT
- [Dear ImGui](https://github.com/ocornut/imgui), MIT
- [MinHook](https://github.com/TsudaKageyu/minhook), BSD 2-Clause
- [toml++](https://github.com/marzer/tomlplusplus), MIT
- [JSON for Modern C++](https://github.com/nlohmann/json), MIT
- [FreeType](https://freetype.org), FreeType License
- [zlib](https://zlib.net), zlib License
- [Manrope](https://github.com/sharanda/manrope) and [Space Grotesk](https://github.com/floriankarsten/space-grotesk), SIL Open Font License

Their licence texts ship in `plugins\ThatDestroyAllHumansMod\licenses`.

## License

All rights reserved. Free to download and use for yourself. Re-uploading, selling, modifying or reusing any of it needs
my permission. See `LICENSE`.
