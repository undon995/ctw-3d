# CTW 3D, release 1.1 beta: street view for GTA: Chinatown Wars (PSP)

Play **your own copy** of GTA: Chinatown Wars from behind Huang Lee instead of from above. No plugin: the mod goes into the game itself.

**No game files are in this download.** You need your own copies, made from your own discs:

- **GTA: Chinatown Wars for PSP**, US version (ULUS10490), as `.iso`
- **GTA III for PS2**, US version, as `.iso`. Its animations and the player's body go into Chinatown Wars.

## How to download it

1. On this page, press the green **Code** button, then **Download ZIP**, and unpack it.
2. Open `CTW3D.exe` on a Windows PC and pick your PSP.
3. Choose your Chinatown Wars `.iso` and your GTA III `.iso`. A picture of Huang Lee's face is optional.
4. Press **Make ctw-3d1.1.iso** and copy the new file to the `ISO` folder on your PSP. It needs custom firmware.

The details are further down. You can also [make it on the PSP itself](#install-it-on-the-psp).

## New in 1.1

- Huang Lee on a GTA III body, with GTA III's animations for walking, running, fighting, shooting and getting into cars
- Swimming
- New 3D people, police, cars' wheels and guns
- You see further down the street
- Fixed: black ground near the docks, and running that was sometimes too fast
- A version for the **PSP-1000** (30 fps) and one for the **PSP-2000 / 3000** (60 fps, sharper city)
- An installer that runs on the PSP itself
- Add your own picture of Huang Lee, on the PC or on the PSP, and his face goes into your game

## Which PSP?

| | PSP-1000 | PSP-2000 / 3000 |
| --- | --- | --- |
| Speed | 30 fps | 60 fps |
| City textures | the game's own | sharper |
| Size of the new game | 0.9 GB | 1.2 GB |
| Time to make it on a PC | about a minute | about 5 minutes |
| Tested on a real PSP | yes, a nearly identical test build | **not yet**, only in PPSSPP |

**PSP-1000**

- Good: a nearly identical test build runs on a real PSP-1000, it is quick to make, and the file is smaller
- Bad: 30 fps, and the city keeps its original textures

**PSP-2000 / 3000**

- Good: up to 60 fps, and a sharper city
- Bad: a bigger file, it takes longer to make, and nobody has tried it on a real PSP-2000 or 3000 yet. If you do, please tell me how it runs.

60 fps is the target. Busy streets can be slower.

## Make it on a Windows PC

1. Download this project (**Code > Download ZIP**), unpack it and start `CTW3D.exe`. Windows may warn that the program is unknown, because it is not signed. The source is in `app/`, and `app/build.bat` builds it with the compiler that is already in Windows.
2. Pick your PSP and drop your two `.iso` files on the window.
3. Only the first time, it asks for your game's unlocked program. In [PPSSPP](https://www.ppsspp.org/), turn on Settings > Tools > Developer tools > Dump files > decrypted EBOOT, start your original Chinatown Wars once, close it, and press the button again.
4. Press **Make ctw-3d1.1.iso**. Copy the new file to the `ISO` folder of a PSP with custom firmware. Your own games are never changed.

**Huang Lee's face (optional):** choose a picture under **Huang Lee face** and that face goes into your game. It takes two pictures: the sheet with his finished head and the cut-out pieces of it, or a picture with his head from the front and from the side on a gray background. The pictures belong to Rockstar, so they are not in this download. Without one, he has a face painted for this mod.

## Install it on the PSP

1. Do steps 1 to 3 above, then press **Make the files for the PSP installer**. You get `gta3-small.iso` and `ctw3d-files.bin`.
2. Unpack `ctw-3d-psp-installer.zip` into `PSP/GAME/` on the memory stick. You get the folder `PSP/GAME/CTW3D`. Put those two files and your Chinatown Wars `.iso` into that folder.
3. Optional: put your picture of Huang Lee in that folder too, as a `.png`. The same pictures work as on the PC.
4. Start **CTW 3D installer** on the PSP, pick your model and press X. It checks the new game and then removes itself. Your `.iso` files and your picture stay.

You need about 4 GB free on the memory stick (PSP-2000 / 3000: 4.5 GB).

## Controls

| Buttons | What it does |
| --- | --- |
| SELECT + Triangle | Next view: behind, first person, original |
| D-pad (hold) | Look around |
| Analog stick (on foot) | Walk where you look |
| SELECT + Up / Down | Camera higher / lower |
| SELECT + Left / Right | Camera further back / closer |

Everything else works as in the normal game.

## Known problems

- This is a beta. Most missions have not been played with it.
- Policemen sometimes stand inside each other, and one can be dragged along by a car door.
- The camera can go through walls.
- Parts of the city appear while you drive.

Keep a backup of your save before you start.

## Source

- `app/`: the PC extracter. It reads everything from your own discs; `app/parts/` holds only the mod's own code, models and lists.
- `psp/`: the PSP installer.
- `src/`: the code that runs inside the game. `src/build.sh` compiles it with [pspdev](https://pspdev.github.io).

This is a fan project. It is not made or approved by Rockstar Games or Take-Two Interactive. Please do not share ISOs, including the ones this tool makes.
