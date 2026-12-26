# Putting Plankton on the FM-1

**This build has not run on a real FM-1 yet.** It has run in an FM-1 emulator, where this website replaced M-VAVE's
V15 firmware with it.

## Before you start

- The FM-1 keeps its firmware in one place, with no spare copy. A write that is cut off can normally be finished by
  plugging in again and pressing Install, but keep the cable in until the page says Done.
- Save any patches you want to keep. This replaces the M-VAVE firmware and may overwrite what it saved.

## Install (Chrome or Edge)

1. Unzip, then double-click `Start Plankton.command`. If macOS won't open it, drag `website/index.html` onto Chrome instead:
   the installer works that way too (only the browser version of Plankton in `play/` needs the first way).
2. Connect the FM-1 by USB, straight into the Mac, and close other music apps.
3. Press **Check the FM-1**. It only asks for its name, and should answer `FM-1_015` or similar.
4. Press **Install**, and wait for **Done**.

## Hosting it on a server

`website/` is plain files with relative links: copy it to any static web host, at the top or in a subfolder.
**It must be opened over https://** (or on localhost), because browsers allow MIDI only there. The FM-1 is plugged into
the computer with the browser, not into the server.

## Going back, or if it won't start

- After two failed starts it goes into SAFE MODE, where USB still works, so you can install again.
- To go back, use **Back to the stock firmware** on the page, with M-VAVE's `FM-1.fwsc` from their site.
- If it doesn't start at all: https://github.com/hugelton/felucca-bsp/tree/main/tools (`fm1_rescue.sh`, for macOS).

## Controls

**ENV** goes to the next world: arrows, leaves, birds, ArpegiRacer.

| Control | Leaves | Arrows | Birds | ArpegiRacer |
| --- | --- | --- | --- | --- |
| Keys | White keys F G A B C D pick a leaf, bottom left to top right, and play it | The 25 keys from the left pick a cell, bottom left to top right, play it, and turn its arrow 45 degrees | White keys F G A B C D shoot birds 1 to 6; an octave higher they switch that bird's repeat | One key: the scale's chord on it. Several held together: just those notes. Either ends the tour |
| SELECT | Turns the leaf, 5 degrees a click | Turns the arrow, 45 degrees a click, both ways | The picked bird's angle, and its note: steeper is higher | Picks the racer: bird, runner, car, boat or mole |
| KNOB1 | The leaf's length, and its note: longer is lower | Speed of the whale | Its speed, and how intense its drone is | The picked racer's instrument, one of nine |
| KNOB2 | The launcher's angle | Speed of the jellyfish | Its drone: hum, reed, organ, glass, growl, choir | Its loudness; at zero it stands still |
| KNOB3 | The launcher's speed | Speed of the turtle | How long all flights take | Its pattern: up, down, up and down, skip, random |
| KNOB4 | How often it launches: off, 1 bar, 1/2, 1/4, 1/16 | Speed of the shrimp | How long drones ring on after landing | Its speed, off to 1/32. All start off |
| ALGORITHM | Key (with GLO held: tempo) | Tempo (with GLO held: key) | Key (with GLO held: tempo) | Tempo (with GLO held: key) |
| PRESETS | Scale | Scale | Scale | Scale |
| SEL | Sound: whale, jellyfish, turtle or shrimp |  | The picked bird's repeat | The next racer |
| ARP / SEQ | Shuffle the leaves / swap back | Shuffle the arrows / swap back | Shuffle angles and speeds / swap back | The picked racer's octaves, 1 to 3 / the tour of four chords on or off |
| PLAY / HOME | Start or stop / back to the start | the same | the same | the same |
| OCT- / OCT+ | Octave | the same | the same | the same |
| SAVE | Keeps all the worlds | the same | the same | the same |

Built on fm1-base and felucca-bsp (MPL-2.0); the installer is fm1-base's, with a connection check added.

The keys and knobs are ignored for about the first second after switching on.
