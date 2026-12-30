![Obsidian](images/banner.png)

# Obsidian

A mod menu for **GTA VI story mode on PC**, running on [ViceHook](https://github.com/0x000NULL/vicehook). The menu is available in **English, French and Russian**.

**Story mode only.** Obsidian is not made for online play. Requests for online features will be declined.

> **This is the first version of Obsidian (1.0.0).** More versions are on the way. If you find a bug or have an idea, open an [issue](https://github.com/PiToOTer/Obsidian/issues).

![The Obsidian menu in game](images/screenshot-1.png)

## Features

- **Vehicles**: spawn, repair and clean, save your cars, edit handling, and customise paint, liveries, bodywork, wheels, performance and interior
- **Weapons**: weapon picker, saved loadouts, ammo, recoil and spread settings, shooting options and "fun" guns
- **Player**: health, movement, flight, wanted level, animations and bodyguards
- **World**: time, weather, gravity, traffic, teleports, object and character spawning
- **Display**: free camera, image filters, speedometer, movable and resizable menu
- **Language**: English, French or Russian. It follows Windows the first time; change it in the last tab ("Language"). Names of cars, parts, places and animations stay as they are in the game.

## Requirements

- Your own copy of the game. **No game files are provided here, and no help is given to obtain them.**
- [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest), installed and working

## Install

1. Close the game.
2. Download the latest zip from [Releases](https://github.com/PiToOTer/Obsidian/releases/latest).
3. Copy its contents into the folder that contains `ViceHook.dll`.
4. Start story mode and press **F3**. Move with the arrow keys or the numpad, confirm with Enter, go back with Backspace.

Back up your saves first. To uninstall, delete `Obsidian.asi` and the files whose names start with `Obsidian.asi`.

## Updating from ViceGarage

Remove `ViceGarage.asi`, but leave its `ViceGarage.asi.garage.txt` files in place: Obsidian copies your cars, positions, weapons and settings from them the first time it starts.

## Build

On Linux or WSL with `g++-mingw-w64-x86-64` installed: `bash src/build.sh`. The result is `src/Obsidian.asi`.

## Problems

Open an [issue](https://github.com/PiToOTer/Obsidian/issues) with your ViceHook version, the launcher you use and your `ViceHook.log`.

## Credits

- [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich (0x000NULL), MIT licence: the files in `src/sdk`, `hash64.h`, `landmarks.h` and the `*list.h` files come from its SDK. See [LICENSE-ViceHook.txt](LICENSE-ViceHook.txt).
- `src/sdk/inc/natives.h` is adapted by ViceHook from the GTA VI NativeDB, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Details in [ViceHook's NOTICE](https://github.com/0x000NULL/vicehook/blob/main/NOTICE.md).

Unofficial fan project. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
