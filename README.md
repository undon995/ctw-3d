# CTW 3D: street view for GTA: Chinatown Wars (PSP)

Plays **your own copy** of GTA: Chinatown Wars from behind the player instead of from above, with 3D people made from the game's original pictures.

## Screenshots

<table>
  <tr>
    <td width="50%" align="center"><img src="images/original-view.jpg" alt="Original view"><br>Original view</td>
    <td width="50%" align="center"><img src="images/behind-view.jpg" alt="The same place with CTW 3D"><br>The same place with CTW 3D</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="images/first-person.jpg" alt="First person"><br>First person</td>
    <td width="50%" align="center"><img src="images/first-person-car.jpg" alt="First person in a car"><br>First person in a car</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="images/look-around.jpg" alt="Looking around with the D-pad"><br>Looking around with the D-pad</td>
    <td width="50%" align="center"><img src="images/night.jpg" alt="Night"><br>Night</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="images/driving.jpg" alt="Driving"><br>Driving</td>
    <td width="50%" align="center"><img src="images/chinatown-1.jpg" alt="Driving through Chinatown"><br>Driving through Chinatown</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="images/chinatown-2.jpg" alt="Driving through Chinatown"><br>Driving through Chinatown</td>
    <td width="50%" align="center"><img src="images/chinatown-3.jpg" alt="Driving through Chinatown"><br>Driving through Chinatown</td>
  </tr>
</table>

Taken in PPSSPP, at a higher resolution than a real PSP.

## What it does

- Third-person camera behind the player, on foot and in cars
- Look around with the D-pad
- First-person view, on foot and in vehicles, with slow, steady turning
- Riders sit on their motorcycles
- The dodge button is shown as a jump (it still works like the dodge)
- New fist fighting, jumping and getting-into-the-car animations
- At night the distance fog goes dark instead of glowing white
- 3D player and passers-by with the original clothes and animations
- 3D guns
- It is baked into the game's own program, so no plugin is needed

**No game files are included.** You need your own copy of the US version (**ULUS10490**) as an `.iso`. Other versions do not work.

## How to make it (Windows)

Nothing to install. You need about 1 GB of free space and [PPSSPP](https://www.ppsspp.org/) for one step.

1. Download this project (**Code > Download ZIP**), unpack it and start `CTW3D.exe`. Windows may warn about an unknown publisher, because the program is not signed. Its source is in `app/`, and `app/build.bat` makes it with the compiler that is already in Windows.
2. Choose your game's `.iso`, or drop it on the window.
3. The first time, it asks for the game's unlocked program. In PPSSPP's developer tools, turn on dumping of the decrypted EBOOT ("Dump files"), then start your original game once. PPSSPP saves `ULUS10490_EBOOT.BIN` in its `PSP/SYSTEM/DUMP` folder. Press the button again: the program looks in the usual places, and if it does not find the file you can choose it. A wrong file is refused.
4. You get `CTW 3D.iso` next to your original, which is never changed. Copy it to the `ISO` folder of a PSP with custom firmware, or open it in PPSSPP.

## Mac, Linux, or without the exe

You need [Python 3](https://www.python.org/downloads/). Put `ULUS10490_EBOOT.BIN` from step 3 in a folder named `work` inside this project, then run:

```
python build.py "path/to/your game.iso"
```

It makes exactly the same file as the Windows program. Instead of PPSSPP you can also use [pspdecrypt](https://github.com/John-K/pspdecrypt): `build.py` saves the encrypted program as `work/EBOOT.BIN`, and `pspdecrypt work/EBOOT.BIN -o work/game.elf` unlocks it.

## Controls

| Buttons | What it does |
| --- | --- |
| SELECT + Triangle | Next view: behind, first person, original |
| D-pad (hold) | Look around. On foot the view stays where you put it; in a vehicle it swings back when you let go |
| Analog stick (on foot) | Walk where you look; sideways also turns the view |
| SELECT + Up / Down | Camera higher / lower |
| SELECT + Left / Right | Camera further back / closer |

Everything else is the same as in the normal game. During mini-games and mission cameras these combinations are switched off.

## What has been tested

There may be bugs. Only a small part of the game has been played with this.

Checked in PPSSPP:

- Walking, running, jumping, fist fighting and shooting on foot
- Getting in and out of a car, and driving it, also in first person
- Looking around with the D-pad, entering cheat codes, the wanted stars
- Switching views again and again, on foot and while driving
- Going in and out of the safehouse
- Floating and swimming in the water
- The night fog fix, at a few places and times of day
- The mission "Under the Gun", from start to finish

On a real PSP-1000: walking, driving, guns, first person and the D-pad camera. (Older builds crashed there; that is fixed.)

The motorcycle riding pose is new and has only been looked at briefly. Not checked: all other missions, shops, boats and most of the city.

Known problems:

- The camera can go through walls, and then you see cut-off pieces of buildings.
- For a moment while you enter the safehouse, the player can be seen on top of the building.
- A few rare animations (some ways of falling or lying) have no 3D version and are not converted.

Keep a backup of your save before you start.

## How it works

- `app/` is the Windows program. It does the same as `build.py`.
- `build.py` reads the pictures and the animation table from your ISO, makes the skins and poses, adds the code to the game program and writes a new ISO.
- `tools/` holds the picture and pose code.
- `data/hook.bin` is the compiled code from `src/`, with empty places where the skins and poses go.
- `src/build.sh` recompiles it. You only need that, and [pspdev](https://pspdev.github.io), if you change the source.

This is a fan project. It is not made or approved by Rockstar Games or Take-Two Interactive. Please do not share ISOs, including the ones this tool makes.
