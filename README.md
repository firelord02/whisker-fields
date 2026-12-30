# Whisker Fields

A cat logic puzzle for the Nintendo 3DS. Every color, row and column gets exactly one cat, and no two cats may touch, not even at a corner. There are 300 levels in five difficulty groups, from 5x5 to 10x10. Endless mode makes a new 10x10 puzzle each time and keeps your five best times. Each hint or wrong cat adds 30 seconds. Every puzzle has a single solution that you can reach by logic, without guessing.

## Controls

| Action | Touch | Buttons |
|---|---|---|
| Mark an X | Tap an empty cell, or swipe over several | D-pad, then A |
| Place a cat | Double-tap | A twice, quickly |
| Clear an X or a cat | Tap it | A |
| Undo / Hint / Levels | Buttons on screen | B / X / START |
| Jukebox | Jukebox button | SELECT |

A wrong cat costs one of three hearts. X marks are your own notes, so a wrong one costs nothing. Options turn hearts and sound on or off, cross out blocked cells for you (off by default), or let a slow second tap place the cat too.

## Jukebox

The jukebox plays six lofi songs by Purrple Cat and HoliznaCC0. Tap a song to play it, or use Prev, Pause and Next. You can play them in order, shuffled, or repeat one song, at three volumes. The game clock stops while the jukebox is open.

| Prev / Next | Play or pause | Order | Volume | Back |
|---|---|---|---|---|
| L / R | START | X | Y | B |

## Install

### With a QR code (no SD card reader needed)

Open FBI on the 3DS, choose **Remote Install**, then **Scan QR Code**, and scan this:

<img src="docs/qr-fbi.png" width="280" alt="QR code for installing with FBI">

### With Universal-Updater

Open Settings, choose **Select UniStore**, tap **+** and scan this. Then switch to the Whisker Fields store and install from there. Updates show up in the same place.

<img src="docs/qr-universal-updater.png" width="280" alt="QR code for adding the store to Universal-Updater">

### By hand

- `dist/whisker-fields.cia`: install with FBI. It appears on the HOME Menu.
- `dist/whisker-fields.3dsx`: copy to `/3ds/` and open it from the Homebrew Launcher.

- `dist/whisker-fields.html`: laptop version. Open it in a browser. It runs the same game code, with stand-ins for the 3DS libraries in `web/`.

On the 3DS, progress is saved in `/3ds/whisker-fields/` on the SD card. Sound needs the usual DSP firmware dump (Rosalina menu, Miscellaneous options, Dump DSP firmware).

## Build

Needs devkitARM with libctru, citro2d, opusfile (3ds-opusfile) and tex3ds, plus makerom and bannertool for the CIA.

    make cia      # 3dsx and cia
    python3 web/build.py   # laptop version, needs emcc
    make test     # checks every level and the rules on a PC
    make levels   # makes a new set of levels 
    make art      # redraws the sprites

## Credits

Music: "Field Of Fireflies", "Wishing Well" and "Gentle Breeze" by [Purrple Cat](https://purrplecat.com) (CC BY-SA 3.0), and "Morning Coffee", "Glad To Be Stuck Inside" and "Vintage" by [HoliznaCC0](https://freemusicarchive.org/music/holiznacc0) (CC0). Full credits, licenses and changes are in [MUSIC-CREDITS.md](MUSIC-CREDITS.md).

Made for Aidan with Claude: code, levels and art are AI-generated. The font is Fredoka (SIL Open Font License, see `gfx/Fredoka-LICENSE.txt`).
