#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The playable test page, in one folder that can be served from anywhere: fm1-base's browser emulator page
(tools/build.py APP_DIR --web, in build/emu) with the plankton's screen large above the panel, and what each control does.
    python3 web/make_page.py            # build/emu -> build/page"""
import shutil
from pathlib import Path

APP = Path(__file__).resolve().parent.parent
EMU, OUT = APP / "build" / "emu", APP / "build" / "page"

STYLE = """
<style>
:root, :root[data-theme="light"], :root[data-theme="dark"] { --ground: #06186e; --ink: #f2f9ff; --muted: #b4d3fb; --rule: #2b52c4;
  --accent: #ffe246; --teal: #96ff5a; --card: #0d2a94; --bad: #ffb0a0; --focus: #ffe246; color-scheme: dark; }
html { background: #0c3aa6; }
body { background: linear-gradient(#06186e, #0f4fc0); }
body > header { margin-bottom: 1.2rem; }
.play { display: grid; grid-template-columns: minmax(0, 480px) minmax(0, 1fr); gap: 28px; align-items: center; margin-bottom: 24px; }
.sea { position: relative; }
.sea canvas { display: block; width: 100%; aspect-ratio: 1; border-radius: 18px; background: #0a2fae; cursor: pointer; touch-action: manipulation; image-rendering: pixelated; }
.sea button { position: absolute; inset: 0; margin: auto; width: 9.5em; height: 3.2em; font: 700 1.25rem "Barlow Semi Condensed", sans-serif;
  border: 0; border-radius: 999px; background: #ffe246; color: #06186e; cursor: pointer; }
.sea button[hidden] { display: none; }
.turns { display: flex; flex-wrap: wrap; gap: 10px; margin: 14px 0; }
.turns button { font: 600 1rem "Barlow", sans-serif; min-height: 44px; padding: 0 1.1em; border-radius: 10px; border: 0; background: #f2f9ff; color: #06186e; cursor: pointer; }
.how h2 { font: 700 1.3rem/1.2 "Barlow Semi Condensed", sans-serif; margin: 0 0 6px; }
.how p { margin: 0 0 12px; max-width: 60ch; }
.who { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 6px 18px; margin: 0 0 14px; padding: 0; list-style: none; }
.who b { color: var(--c); }
.does { width: 100%; border-collapse: collapse; }
.does th, .does td { text-align: left; vertical-align: top; padding: 7px 12px 7px 0; border-top: 1px solid var(--rule); }
.does th { white-space: nowrap; font-weight: 600; }
.speak { margin-top: 20px; }
@media (max-width: 760px) { .play { grid-template-columns: minmax(0, 1fr); } }
</style>
"""

TOP = """<section class="play">
  <div class="sea"><canvas id="sea" width="480" height="480" aria-label="The FM-1's screen, large. Click a cell, a leaf, a bird or a flower to pick it."></canvas>
    <button type="button" id="dive">Start the sound</button></div>
  <div class="how">
    <h2>Six worlds to play</h2>
    <div class="turns"><button type="button" id="env">Switch world (ENV)</button></div>
    <p><b>Frogbeat:</b> a drum machine. A frog crosses the road once a bar, a lane a beat, and with no cars about you hear a metronome. Every drum you play becomes a car that comes by again at that place in each round, and the frog finds its way between them. Each lane has its own drums: kicks and snares at the bottom, then hats and cymbals, then toms, congas and claps, and the other percussion at the top. Each kind of drum has its own vehicle: a kick is a truck, a hat a motorbike. All 27 keys on the panel below are drums, the black ones more kicks, snares, hats and the like. Or click the road for the drums of the white keys: the lower half plays the first eight, from the kick on the left, and the upper half the other eight. PRESETS changes the kit, one of nine. SELECT picks a drum, and REC takes its cars away; or hold REC and press a drum's key. Hold REC for three seconds to clear everything. KNOB4 makes the loop 1, 2 or 4 bars. To place cars exactly, SEL puts the picked drum in the white frame in the loop at the foot, and SELECT with GLO held moves the frame. Shuffle makes up a beat.</p>
    <p><b>FlowerGrow:</b> every key plays a soft tone that flies off as a bee, and the four water lilies it lands on answer with tones of their own. Click the water to let bees out, further right for a higher tone, and click a flower to pick it. SEL opens and closes the picked flower; on the panel below, KNOB1 to KNOB4 change its size and note, how far it opens, its petals and its kind. REC sends the last bee away again; hold it for three seconds and they all go.</p>
    <p><b>Birds:</b> shoot birds at a castle. Each one drones while it flies: a steeper angle is a higher note, more speed a more intense drone. Click one of the six birds at the bottom to shoot it once. On the panel below, SELECT picks a bird, and KNOB1 to KNOB4 change its angle, its volume, its speed and whether it keeps firing. Switch several on to layer them.</p>
    <p><b>Leaves:</b> a launcher shoots fish at a tree, and every bounce off a leaf plays its note and turns it a bit redder, until it slowly goes green again. Click a leaf, then turn it. On the panel below, KNOB1 changes its length and KNOB2 to KNOB4 the launcher.</p>
    <p><b>ArpegiRacer:</b> a bird, a runner, a car, a boat and a mole play the same chord as five arpeggios, each at its own speed. Every star, step, post, wave crest and gem is a note. They all start standing still: turn KNOB4 to set the mole off, then SELECT to pick another racer. KNOB1 to KNOB3 change its instrument, loudness and pattern. Click further right for a higher chord, or hold several keys on the panel for a chord of your own.</p>
    <p><b>Arrows:</b> four plankton follow the arrows. Every cell has its own note, low at the bottom and high at the top. Click a cell to turn its arrow 45 degrees.</p>
    <div class="turns"><button type="button" id="left">Turn left</button><button type="button" id="right">Turn right</button><button type="button" id="mix">Shuffle</button></div>
    <ul class="who">
      <li><b style="--c:#ff9a78">Whale</b>, 1 bar: warm swell</li>
      <li><b style="--c:#ffe246">Jellyfish</b>, 1/2 bar: electric piano</li>
      <li><b style="--c:#96ff5a">Turtle</b>, 1/4 bar: marimba</li>
      <li><b style="--c:#c8ffff">Shrimp</b>, 1/16: glass pluck</li>
    </ul>
  </div>
</section>
"""

BOTTOM = """<section class="how" style="margin-top:24px">
  <h2>On the FM-1</h2>
  <div style="overflow-x:auto"><table class="does">
    <tr><th></th><th>Leaves</th><th>Arrows</th><th>Birds</th><th>ArpegiRacer</th><th>FlowerGrow</th><th>Frogbeat</th></tr>
    <tr><th>ENV</th><td>To the birds</td><td>To the leaves</td><td>To ArpegiRacer</td><td>To FlowerGrow</td><td>To Frogbeat</td><td>To the arrows</td></tr>
    <tr><th>Keys</th><td>The white keys F G A B C D pick a leaf, bottom left to top right, and play it</td><td>The 25 keys from the left pick a cell, bottom left to top right, play it, and turn its arrow 45 degrees</td><td>The white keys F G A B C D shoot birds 1 to 6. The same keys an octave higher switch that bird on or off: a bird that is on fires again and again</td><td>One key: the scale's chord on it. Several held together: just those notes. Either ends the tour</td><td>Each plays a soft tone that turns into a bee, eight at most</td><td>Each key plays a drum and puts a car where you play it. White: kick, snare, clap, hat, open hat, tom, bell, shaker, rim, clave, conga, floor tom, tambourine, ride, crash, zap. Black: kick 2, snare 2, snap, hat 2, tom 2, shaker 2, block, conga 2, kick 3, hat 3, snare 3</td></tr>
    <tr><th>SELECT</th><td>Turns the leaf, 5 degrees a click</td><td>Turns the arrow, 45 degrees a click, both ways</td><td>Picks one of the six birds</td><td>Picks the racer: bird, runner, car, boat or mole</td><td>Picks one of the four water lilies</td><td>Picks the drum. With GLO held: moves the white frame through the loop</td></tr>
    <tr><th>KNOB1</th><td>The leaf's length, and its note: longer is lower</td><td rowspan="4">Speed of the whale, jellyfish, turtle and shrimp: off, 1 bar, 1/2, 1/4, 1/16</td><td>The picked bird's angle, and its note: steeper is higher</td><td>The picked racer's instrument, one of nine</td><td>The picked flower's size, and its note: bigger is lower</td><td>The picked drum's pitch</td></tr>
    <tr><th>KNOB2</th><td>The launcher's angle</td><td>Its volume</td><td>Its loudness; at zero it stands still</td><td>How far it is open. Closed, bees only knock on it, and one inside sleeps</td><td>Its loudness</td></tr>
    <tr><th>KNOB3</th><td>The launcher's speed</td><td>Its speed, and how intense its drone is. With GLO held: how long all flights take</td><td>Its pattern: up, down, up and down, skip, random</td><td>Its petals, 3 to 8: the tones a bee gets out of it</td><td>The metronome: when the road is empty, on, off</td></tr>
    <tr><th>KNOB4</th><td>How often it launches: off, 1 bar, 1/2, 1/4, 1/16</td><td>On or off: whether it fires by itself. With GLO held: how long all drones ring on after landing</td><td>Its speed, off to 1/32. All start off</td><td>Its kind, and its sound: red, white, blue, gold, pink, violet</td><td>The loop: 1, 2 or 4 bars. A longer one starts as a copy</td></tr>
    <tr><th>ALGORITHM</th><td>Key. With GLO held: tempo</td><td>Tempo. With GLO held: key</td><td>Key. With GLO held: tempo</td><td>Tempo. With GLO held: key</td><td>Key. With GLO held: tempo</td><td>Tempo. With GLO held: swing</td></tr>
    <tr><th>PRESETS</th><td colspan="5">Scale</td><td>Drum kit: studio, electro, jungle, boom, lo-fi, chiptune, latin, kitchen, pond</td></tr>
    <tr><th>SEL</th><td>Sound: whale, jellyfish, turtle or shrimp</td><td></td><td>The picked bird's drone: hum, reed, organ, glass, growl or choir</td><td>The next racer</td><td>Opens or closes the picked flower</td><td>Puts the picked drum in the white frame, or takes it out</td></tr>
    <tr><th>ARP, SEQ</th><td>Shuffle the leaves, and swap back</td><td>Shuffle the arrows, and swap back</td><td>Shuffle the angles and speeds, and swap back</td><td>The picked racer's octaves, 1 to 3, and the tour of four chords on or off</td><td>Shuffle the flowers, and swap back</td><td>Makes up a beat, and brings back what was there, or what was taken away. ARP with GLO held clears the road</td></tr>
    <tr><th>PLAY, HOME</th><td colspan="6">Start or stop, and back to the start</td></tr>
    <tr><th>OCT- and OCT+</th><td colspan="5">Octave down or up</td><td>A shorter or longer loop</td></tr>
    <tr><th>REC</th><td colspan="4"></td><td>Sends the last bee out away again. Held with a key: that key's bees. Held for three seconds: all of them, after a countdown; let go sooner to keep them</td><td>Takes the picked drum's cars away. Held with a drum's key: that drum's. Held for three seconds: everything, after a countdown; let go sooner to keep it all</td></tr>
    <tr><th>SAVE</th><td colspan="6">Keeps all the worlds for the next power-on (here, in this browser)</td></tr>
  </table></div>
</section>
"""

SCRIPT = """
// the large screen, and its cells as the FM-1's keys
{
  const sea = $("sea"), g = sea.getContext("2d");
  const paint = () => { g.imageSmoothingEnabled = false; g.drawImage(lcd, 0, 0, 480, 480); };
  const small = drawScreen;
  drawScreen = (fb) => { small(fb); paint(); };
  const start = async () => { $("dive").disabled = true; await switchOn(); $("dive").disabled = false; $("dive").hidden = !!node; };
  $("dive").addEventListener("click", start);
  $("go").addEventListener("click", () => { $("dive").hidden = true; });
  sea.addEventListener("click", (e) => {
    if (!node) return;
    const r = sea.getBoundingClientRect(), x = Math.min(4, Math.floor((e.clientX - r.left) / r.width * 5)), y = Math.min(4, Math.floor((e.clientY - r.top) / r.height * 5));
    const [red, green, blue] = g.getImageData(476, 2, 1, 1).data;       // the leaves' sky is green, the arrows' water blue
    const px = (e.clientX - r.left) / r.width * 240, py = (e.clientY - r.top) / r.height * 240;
    const leaf = (py < 102 ? 4 : py < 154 ? 2 : 0) + (px > 154 ? 1 : 0);
    const [r0, g0, b0] = g.getImageData(476, 1, 1, 1).data;
    if (r0 > 220 && g0 > 190 && b0 < 110) {                               // the road has a yellow line at the very top: a drum
      holdDown("sea", "key", [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26][Math.max(0, Math.min(7, Math.floor(px / 30))) + (py < 102 ? 8 : 0)]);
      letGo("sea");
      return;
    }
    const purple = red > green, race = red > 66, white = [0, 2, 4, 6, 7, 9];     // the birds' sky is a deep purple, the race's a lighter one
    const bird = Math.max(0, Math.min(5, Math.floor(px / 40)));
    if (red < 80 && blue > 70 && green > 60 && Math.abs(green - blue) < 45) {      // the pond: a tone, or a flower to pick
      const mid = (f) => [f & 1 ? 178 : 62, f & 2 ? 178 : 62], all = [0, 1, 2, 3];
      const want = all.findIndex((f) => Math.hypot(px - mid(f)[0], py - mid(f)[1]) < 42);
      if (want >= 0) {                                                    // the picked one has a white ring
        const white = (f) => [[-55, 0], [55, 0], [0, 55]].filter(([dx, dy]) => {
          const c = g.getImageData((mid(f)[0] + dx) * 2, (mid(f)[1] + dy) * 2, 1, 1).data; return Math.min(c[0], c[1], c[2]) > 235; }).length;
        const at = all.reduce((a, f) => white(f) > white(a) ? f : a, 0);
        if (want !== at) turn(knobs.SELECT, want - at);
        return;
      }
      holdDown("sea", "key", Math.max(0, Math.min(26, Math.round((px - 10) / 8.46))));
      letGo("sea");
      return;
    }
    holdDown("sea", "key", green > blue ? white[leaf] : !purple ? (4 - y) * 5 + x
      : race ? [0, 2, 4, 6, 7, 9, 11, 12, 14, 16][Math.max(0, Math.min(9, Math.floor(px / 24)))] : white[bird]);
    letGo("sea");
  });
  $("left").addEventListener("click", () => turn(knobs.SELECT, -1));
  $("right").addEventListener("click", () => turn(knobs.SELECT, 1));
  $("env").addEventListener("click", () => { holdDown("env", "btn", BTN.ENV); letGo("env"); });
  $("mix").addEventListener("click", () => { holdDown("mix", "btn", BTN.ARP); letGo("mix"); });
}
"""


def once(s, a, b):
    if s.count(a) != 1:
        raise SystemExit(f"make_page: {a!r} is {s.count(a)} times in the emulator's page (fm1-base changed?)")
    return s.replace(a, b)


shutil.rmtree(OUT, ignore_errors=True)
OUT.mkdir(parents=True)
s = (EMU / "index.html").read_text()
s = once(s, "<title>PLANKTON in the browser</title>", """<title>Plankton for the FM-1</title>
<meta name="claude:search" content="A playable test of Plankton, a firmware for the M-VAVE FM-1 synth, inspired by Luminaria in Electroplankton. Six worlds: glowing plankton swim over a 5 by 5 grid of arrows and play a note in each cell, and fish launched at a tree bounce off its leaves, each bounce a tone; birds shot at a castle drone as they fly; in ArpegiRacer a bird, a runner, a car, a boat and a mole play arpeggios at five speeds; in FlowerGrow, soft tones become bees that play four water lilies; in Frogbeat, a drum machine, the drums you play come by as cars and a frog crosses between them once a bar. Turn arrows and leaves, change key, scale and tempo. A music toy, sequencer and synth emulator.">""")
s = once(s, "../fonts/", "fonts/")
s = once(s, "</head>", STYLE + "</head>")
s = once(s, "<h1>PLANKTON</h1>", "<h1>Plankton for the FM-1</h1>")
s = once(s, '<h2 class="sr">The FM-1</h2>', TOP + '<h2 class="sr">The FM-1</h2>')
s = once(s, '<details class="speak"', BOTTOM + '<details class="speak"')
s = once(s, "</script>\n</body>", SCRIPT + "</script>\n</body>")
(OUT / "index.html").write_text(s)
for f in ("app.wasm", "app.js", "worklet.js", "app_worklet.js"):
    shutil.copy(EMU / f, OUT / f)
shutil.copytree(EMU / "parts", OUT / "parts")
shutil.copytree(APP / "build" / "fonts", OUT / "fonts")
print(OUT)
