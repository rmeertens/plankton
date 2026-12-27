# Plankton for the FM-1

A firmware for the M-VAVE FM-1 synth, inspired by Electroplankton. The **ENV** button steps through six worlds:

- **Arrows:** four plankton follow a 5 by 5 grid of arrows. Every cell is a note, and every plankton has its own
  instrument and speed.
- **Leaves:** a launcher shoots fish at a tree. Every bounce off a leaf plays its note and turns the leaf redder.
- **Birds:** birds shot at a castle drone for as long as they fly.
- **ArpegiRacer:** a bird, a runner, a car, a boat and a mole play one chord as five arpeggios.
- **FlowerGrow:** every key plays a soft tone that flies off as a bee. It lands on four water lilies, seen from
  above, which answer with tones of their own.
- **Frogbeat:** a drum machine. A frog crosses the road once a bar, a lane a beat, to a metronome while the road is empty. Every
  drum you play becomes a car that comes by again at that place in the loop, and the frog finds its way between them.
  Each lane has its own drums, from the bottom up kicks and snares, hats and cymbals, toms and claps, and other percussion, and
  each kind of drum its own vehicle.

![The six worlds: arrows, leaves, birds, ArpegiRacer, FlowerGrow and Frogbeat](docs/worlds.png)

> **Not tried on a real FM-1 yet.** It has run in an [FM-1 emulator](https://github.com/joakimeriksson/fm1-emu),
> where the installer also replaced M-VAVE's V15 firmware with it. The FM-1 keeps its firmware in one place, with no
> spare copy, so read [Putting Plankton on the FM-1](web/FLASHING.md) first.

## Play it, or install it

**Play it now: <https://plankton.meertens.dev/>**

`website/` holds the installer, the firmware (`plankton.fwsc`) and a version that plays in the browser. On a Mac,
double-click `Start Plankton.command`, or run this anywhere:

```sh
python3 -m http.server 8300 --bind 127.0.0.1 --directory website
```

Then open <http://localhost:8300/play/> to play it, or <http://localhost:8300/> in Chrome or Edge to install it.

## Controls

**ENV** goes to the next world: arrows, leaves, birds, ArpegiRacer, FlowerGrow, Frogbeat.

| Control | Leaves | Arrows | Birds | ArpegiRacer | FlowerGrow | Frogbeat |
| --- | --- | --- | --- | --- | --- | --- |
| Keys | White keys F G A B C D pick a leaf, bottom left to top right, and play it | The 25 keys from the left pick a cell, bottom left to top right, play it, and turn its arrow 45 degrees | White keys F G A B C D shoot birds 1 to 6; an octave higher they switch that bird on or off | One key: the scale's chord on it. Several held together: just those notes. Either ends the tour | Each plays a soft tone that turns into a bee, eight at most. Every key is put in the scale | Each key plays a drum and puts a car where you play it. White: kick, snare, clap, hat, open hat, tom, bell, shaker, rim, clave, conga, floor tom, tambourine, ride, crash, zap. Black: kick 2, snare 2, snap, hat 2, tom 2, shaker 2, block, conga 2, kick 3, hat 3, snare 3 |
| SELECT | Turns the leaf, 5 degrees a click | Turns the arrow, 45 degrees a click, both ways | Picks one of the six birds | Picks the racer: bird, runner, car, boat or mole | Picks one of the four water lilies | Picks the drum (with GLO held: moves the white frame through the loop) |
| KNOB1 | The leaf's length, and its note: longer is lower | Speed of the whale | The picked bird's angle, and its note: steeper is higher | The picked racer's instrument, one of nine | The picked flower's size, and its note: bigger is lower | The picked drum's pitch |
| KNOB2 | The launcher's angle | Speed of the jellyfish | Its volume | Its loudness; at zero it stands still | How far it is open: further is louder, and draws more bees. Closed, bees only knock on it, and one inside sleeps | Its loudness |
| KNOB3 | The launcher's speed | Speed of the turtle | Its speed, and how intense its drone is (with GLO held: how long all flights take) | Its pattern: up, down, up and down, skip, random | Its petals, 3 to 8: the tones a bee gets out of it | The metronome: when the road is empty, on, off |
| KNOB4 | How often it launches: off, 1 bar, 1/2, 1/4, 1/16 | Speed of the shrimp | On or off: whether it fires by itself (with GLO held: how long all drones ring on after landing) | Its speed, off to 1/32. All start off | Its kind, and its sound: red, white, blue, gold, pink, violet | The loop: 1, 2 or 4 bars. A longer one starts as a copy of the shorter |
| ALGORITHM | Key (with GLO held: tempo) | Tempo (with GLO held: key) | Key (with GLO held: tempo) | Tempo (with GLO held: key) | Key (with GLO held: tempo) | Tempo (with GLO held: swing) |
| PRESETS | Scale | Scale | Scale | Scale | Scale | Drum kit: studio, electro, jungle, boom, lo-fi, chiptune, latin, kitchen, pond |
| SEL | Sound: whale, jellyfish, turtle or shrimp |  | The picked bird's drone: hum, reed, organ, glass, growl or choir | The next racer | Opens or closes the picked flower | Puts the picked drum in the white frame, or takes it out |
| ARP / SEQ | Shuffle the leaves / swap back | Shuffle the arrows / swap back | Shuffle angles and speeds / swap back | The picked racer's octaves, 1 to 3 / the tour of four chords on or off | Shuffle the flowers / swap back | Make up a beat / bring back what was there, or what was taken away (ARP with GLO held clears the road) |
| PLAY / HOME | Start or stop / back to the start | the same | the same | the same | the same; HOME also clears the bees | the same |
| OCT- / OCT+ | Octave | the same | the same | the same | the same | A shorter or longer loop |
| REC |  |  |  |  | Sends the last bee out away again. Held with a key: that key's bees. Held for three seconds: all of them, after a countdown; let go sooner to keep them | Takes the picked drum's cars away. Held with a drum's key: that drum's. Held for three seconds: everything, after a countdown; let go sooner to keep it all |
| SAVE | Keeps all the worlds | the same | the same | the same | the same | the same |

The keys and knobs are ignored for about the first second after switching on.

## Build it

Plankton is an app for [fm1-base](https://github.com/charlesvestal/fm1-base), at commit `d79031f9`. With this
repository in `plankton/`:

```sh
git clone --recurse-submodules https://github.com/charlesvestal/fm1-base
cd fm1-base && git checkout d79031f9 && git submodule update --init --recursive

python3 tools/build.py ../plankton --host     # the simulator, for the tests
python3 tools/build.py ../plankton --web      # the browser version (needs Zig: set ZIG to its path)
tools/setup_toolchain.sh --only jieli,ac79-sdk
python3 tools/build.py ../plankton            # the firmware: build/plankton.fwsc
```

Then, in `plankton/`:

```sh
for t in tests/*.txt; do build/host/plankton_host $t build/host || break; done
python3 web/make_page.py                      # build/page, from the browser version
python3 web/make_site.py ../fm1-base          # build/site: copy its website/ over this one,
                                              # and build/index.html (the front page) to the top
```

| File | What is in it |
| --- | --- |
| `app.c` | Controls, saving, and the arrows' screen |
| `leaf_view.h`, `birds_view.h`, `racer_view.h`, `garden_view.h`, `road_view.h` | The other worlds' screens |
| `dsp/engine.c`, `dsp/birds.c`, `dsp/garden.c`, `dsp/frog.c` | Timing, physics and sound |
| `tests/` | Scripts for the simulator |
| `web/worlds.py` | What the website says about each world and its controls: change it with the firmware |
| `web/make_page.py`, `web/make_site.py` | The browser version (the front page) and the installer page |

## Licence

MPL-2.0. See [NOTICE](NOTICE) for the parts that come from elsewhere.
