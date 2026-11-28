# AmiWargus for the Amiga with a Warp card

**Warcraft II: Tides of Darkness** on the Amiga: the [Stratagus](https://github.com/Wargus/stratagus)
engine with the [Wargus](https://github.com/Wargus/wargus) game scripts, ported to AmigaOS 3.

**This is a special port for the Amiga 500 / 1200 / 3000 / 4000 with a Warp accelerator card:
Warp 560, Warp 1240, Warp 1260, Warp 1260 Extreme or Warp 7060.** It was ported and tested on an
A1200 with a Warp 1260 Extreme (68060 at 100 MHz) and an A4000 with a Warp 7060, and it is tuned for
them: the frame is put together in 8 bits with the palette of the original game, only the parts that
changed travel to the card, and the map scrolls inside the card's graphics memory. That fast graphics
card is what makes the large screens and the smooth scrolling possible. Other 68040/68060 Amigas with
a Picasso96 card run it as well, slower.

- campaigns and skirmishes against the computer, menus in English or Polish
- 640x480, 800x600 or 960x540 screen (Video menu), 8-bit picture with the palette of the original;
  the map scrolls inside the graphics card memory, only the changed parts of a frame are drawn and sent
- sound through Paula; music from pieces prepared on a PC (the Amiga does not play the MIDI files)
- game speed from 15 to 75 (default 25)
- bug reports from the game: the Help key sends the picture of the game and your words to the game server
- not ported: the network game, the films

Measured on the Warp 7060 (8-bit picture), mission 1 of the human campaign: 30 frames a second at the
default speed, drawing and sending a frame takes 10 ms at 640x480 and 13-15 ms at 800x600 / 960x540,
about half of the frame time is free. Details: [`docs/PORTING.md`](docs/PORTING.md).

## Play it

The ready-to-unpack release is in [`releases/amiga`](releases/amiga):
`AmiWargus-<version>.zip` (also unpacked next to it; on the Amiga: `UnZip AmiWargus-<version>.zip -d Work:Games`).
Read [`AmiWargus_en.txt`](releases/amiga/AmiWargus/doc/AmiWargus_en.txt) (Polish:
[`AmiWargus.txt`](releases/amiga/AmiWargus/doc/AmiWargus.txt)) and the release history
[`AmiWargus_release_en.txt`](releases/amiga/AmiWargus/doc/AmiWargus_release_en.txt).

**Requirements:** an Amiga with a Warp card (68040 or 68060; other 68040/68060 cards work, slower),
64 MB Fast RAM, AmigaOS 3.1+ (tested 3.2), a Picasso96 card with an 8-bit mode of 640x480
(800x600, 960x540 if the card has them), Paula sound.

**Settings:** language (Options -> Language), screen size (Options -> Video) and game speed
(Options -> Speeds) are chosen in the game and kept in `AmiWargus/user`.

### The game data is not included

The graphics, sounds, maps and campaigns are files of the original **Warcraft II for DOS**,
copyrighted by Blizzard Entertainment. They are not in this repository: extract them on a PC from
**your own original CD** with `wartool` of [Wargus](https://github.com/Wargus/wargus) 3.3.2 or newer
and copy `graphics`, `sounds`, `campaigns` and `maps` into `AmiWargus/data` (keep the `scripts` of the
package) - see [`data/ReadMe.txt`](releases/amiga/AmiWargus/data/ReadMe.txt). Warcraft II is a trademark
of Blizzard Entertainment; this port is not affiliated with Blizzard.

## Build

The engine is not kept here: `upstream/stratagus` and `upstream/wargus` are clean clones of the
Wargus repositories (commits in [`docs/PORTING.md`](docs/PORTING.md)); every change is a patch in
[`patches/`](patches) applied at build time, the Amiga code is in [`port/amiga`](port/amiga).

- compiler: gcc 10 for m68k-amigaos in Docker (`amigadev/crosstools:m68k-amigaos-gcc10`), C++17
- `sh tools/build_pc_ref.sh` (PC reference build, also gives the generated sources), then
  `sh tools/build_amiga.sh` -> `build/amiga/stratagus`
- `python tools/make_scripts_amiga.py`: the Wargus scripts changed for the Amiga (Polish texts, menus)
- `sh tools/make_release.sh`: the release in `releases/amiga` (number in `port/amiga/VERSION`)

## Licence

Stratagus and Wargus are under the GNU GPL 2 ([`COPYING`](releases/amiga/AmiWargus/doc/COPYING));
the patches and the Amiga code of this port are under the same licence.
