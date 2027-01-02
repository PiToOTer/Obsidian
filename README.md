![Obsidian](images/banner.png)

# Obsidian

A mod menu for **GTA VI story mode on PC**, running on [ViceHook](https://github.com/0x000NULL/vicehook). The menu is available in **13 languages**.

**Story mode only.** Obsidian is not made for online play. Requests for online features will be declined.

> [!IMPORTANT]
> **Download Obsidian only from [this GitHub page](https://github.com/PiToOTer/Obsidian/releases).** Some sites have republished the mod and credit me. The GitHub link is the only one I can guarantee is safe: I am not responsible for files downloaded anywhere else.
>
> **Télécharge Obsidian uniquement depuis [cette page GitHub](https://github.com/PiToOTer/Obsidian/releases).** Des sites ont republié le mod en me créditant. Seul le lien GitHub est garanti sûr : je ne suis pas responsable des fichiers téléchargés ailleurs.

> **Obsidian 1.3.0** adds gamepad support, a Sandbox tab, character stats and ten new languages. See the [changelog](CHANGELOG.md). More versions are on the way. If you find a bug or have an idea, open an [issue](https://github.com/PiToOTer/Obsidian/issues).

<p>
<img src="images/screenshot-vehicle.png" width="49%" alt="Vehicle options">
<img src="images/screenshot-world.png" width="49%" alt="World menu">
<img src="images/screenshot-game.png" width="49%" alt="Game menu">
<img src="images/screenshot-tools.png" width="49%" alt="Tools menu">
</p>

## Features

- **Vehicles**: spawn, repair and clean, save your cars, edit handling, and customise paint, liveries, bodywork, wheels, performance and interior
- **Weapons**: weapon picker, saved loadouts, ammo, recoil and spread settings, shooting options and "fun" guns
- **Player**: health, movement, flight, wanted level, animations and bodyguards
- **World**: time, weather, gravity, traffic, teleports, object and character spawning
- **Driving**: invincible car, boost, car jump, flying car, remote car, advanced driving, autopilot
- **Tools**: world editor, 3D beacons, advanced ESP, interaction with what you aim at
- **Commands**: press **F6** and type a command, a car, a weapon or a place; **F7** adds the line to favourites, **F8** gives it a hotkey
- **Extras**: on-screen information, radio, photos and Snake
- **Display**: free camera, image filters, speedometer, movable and resizable menu
- **Speedometer**: live digital dial that blends into the game; move it, resize it, change its opacity
- **Profiles**: save your options under a name, then load, update, rename or delete them
- **Language**: English, French, Russian, Spanish, German, Italian, Portuguese, Dutch, Polish, Turkish, Chinese, Japanese or Korean. It follows Windows the first time; change it in the last tab ("Language"). Names of cars, parts, places and animations stay as they are in the game.

## Install with the launcher (easiest)

![Obsidian Launcher](images/launcher.png)

![The launcher once the game has loaded ViceHook](images/launcher-ingame.png)

1. Close the game and back up your saves.
2. Download `Obsidian-Launcher.exe` from [Releases](https://github.com/PiToOTer/Obsidian/releases/latest) and open it.
3. Check that it found your port, or click **Choose** and pick the program you start the game with.
4. Click **Install and play**, then press **F3** in game.

It downloads the official ViceHook, checks the file, installs Obsidian and starts the game. Your saved cars and settings are not touched, and another mod's ViceHook is left as it is.

- **Windows warning**: the launcher isn't signed, so Windows may say "unknown publisher". Its source code is in [`launcher`](launcher).

If the launcher does not find your port by itself, click **Choose**.

You need your own copy of the game and a working port. **No game files are provided here, and no help is given to obtain them.**

## Ports

Obsidian runs on ViceHook, so it should work on the ports ViceHook supports:

- **Launcher or by hand**: VODKA, vodka-continued, vodka-biscuit, larp, larp-more-better, VIctory, Darner, Suspect, yotikz, vcrr, SHADDER, VIvidia, vilocity, JLVI, VDL-FSR, X2Win, delphinium, RadeonVI, nacho-rdna1
- **One setting to change**: Nerr needs "Load local DLL and ASI mods" turned on in its Mods page
- **By hand only**: Coroq and Kelvaroq, where you add ViceHook yourself on their Mods page
- **Not supported**: Vesper and Leonida

This list comes from what ViceHook supports. Obsidian itself has not been tested on each port yet. Tell us if it works on yours, or doesn't, in the [issues](https://github.com/PiToOTer/Obsidian/issues).

## Install by hand

1. Install [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) and close the game.
2. Download `Obsidian-1.3.0.zip` from [Releases](https://github.com/PiToOTer/Obsidian/releases/latest).
3. Copy its contents into the folder that contains `ViceHook.dll`.
4. Start story mode and press **F3**. Move with the arrow keys or the numpad, confirm with Enter, go back with Backspace.

To uninstall, delete `Obsidian.asi`, `Obsidian_compteur.png` and the files whose names start with `Obsidian.asi`.

## Updating from ViceGarage

Remove `ViceGarage.asi`, but leave its `ViceGarage.asi.garage.txt` files in place: Obsidian copies your cars, positions, weapons and settings from them the first time it starts.

## Build

On Linux or WSL with `g++-mingw-w64-x86-64` installed: `bash src/build.sh`. The result is `src/Obsidian.asi`.

Launcher: copy `src/Obsidian.asi` into `launcher/data`, then `bash launcher/build.sh` (needs Go as well).

## Problems

Open an [issue](https://github.com/PiToOTer/Obsidian/issues) with your ViceHook version, the launcher you use and your `ViceHook.log`.

## Credits

- [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich (0x000NULL), MIT licence: the files in `src/sdk`, `hash64.h`, `landmarks.h`, `nativepictures.h` and the `*list.h` files come from its SDK and example menu. See [LICENSE-ViceHook.txt](LICENSE-ViceHook.txt).
- `src/sdk/inc/natives.h` is adapted by ViceHook from the GTA VI NativeDB, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Details in [ViceHook's NOTICE](https://github.com/0x000NULL/vicehook/blob/main/NOTICE.md).

Unofficial fan project. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
