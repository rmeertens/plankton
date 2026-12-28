#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The playable test page, in one folder that can be served from anywhere: fm1-base's browser emulator page
(tools/build.py APP_DIR --web, in build/emu) with the plankton's screen large above the panel, a picker
for the worlds, and what to do in each of them (web/worlds.py).
    python3 web/make_page.py            # build/emu -> build/page"""
import html
import json
import shutil
from pathlib import Path

from worlds import COMMON, WORLDS

APP = Path(__file__).resolve().parent.parent
EMU, OUT = APP / "build" / "emu", APP / "build" / "page"

STYLE = """
<style>
:root, :root[data-theme="light"], :root[data-theme="dark"] { --ground: #06186e; --ink: #f2f9ff; --muted: #b4d3fb; --rule: #2b52c4;
  --accent: #ffe246; --teal: #96ff5a; --card: #0d2a94; --bad: #ffb0a0; --focus: #ffe246; color-scheme: dark; }
html { background: #0c3aa6; }
body { background: linear-gradient(#06186e, #0f4fc0); padding-top: 16px; }
h2 { font: 700 1.5rem/1.2 "Barlow Semi Condensed", sans-serif; margin: 0 0 8px; }
h3 { font: 600 1.1rem/1.3 "Barlow Semi Condensed", sans-serif; margin: 0 0 6px; }
body > header { align-items: center; margin-bottom: 20px; }
header h1 { font-size: 1.7rem; }
header p { flex: 1 1 20rem; }
header nav { align-items: center; gap: 6px 20px; flex-wrap: wrap; }
.main { display: inline-block; font: 700 1.05rem/1.2 "Barlow Semi Condensed", sans-serif; padding: .7em 1.3em; border-radius: 999px;
  border: 0; background: #ffe246; color: #06186e; text-decoration: none; cursor: pointer; }
.main:focus-visible { outline-color: #f2f9ff; }
.worlds { display: grid; grid-template-columns: repeat(5, minmax(0, 1fr)); gap: 12px; margin: 0 0 20px; }
.worlds a { display: block; padding: 0 0 9px; overflow: hidden; text-align: left; text-decoration: none; color: var(--ink); background: var(--card);
  border: 2px solid var(--rule); border-radius: 12px; cursor: pointer; font: 400 .85rem/1.25 "Barlow", sans-serif; }
.worlds a > * { display: block; margin: 0 10px; }
.worlds b { font: 700 1.1rem/1.2 "Barlow Semi Condensed", sans-serif; }
.worlds small { font-size: inherit; color: var(--muted); }
.worlds a[aria-current] { border-color: var(--accent); background: #17399f; }
.pic { background-image: url(worlds.png); background-size: 513.333% auto; image-rendering: pixelated; }
.worlds .pic { margin: -25% 0 calc(8px - 25%); aspect-ratio: 1; clip-path: inset(25% 0); }      /* its middle half */
.play { display: grid; grid-template-columns: minmax(0, 440px) minmax(0, 1fr); gap: 32px; align-items: start; margin-bottom: 40px; }
.sea { position: relative; border-radius: 18px; overflow: hidden; }
.sea canvas { display: block; width: 100%; aspect-ratio: 1; cursor: pointer; touch-action: manipulation; image-rendering: pixelated; }
.sea button { position: absolute; inset: 0; margin: auto; width: max-content; height: max-content; font-size: 1.35rem;
  box-shadow: 0 0 0 6px rgba(6, 24, 110, .45); }
.sea button[hidden] { display: none; }
.how p { margin: 0 0 16px; max-width: 60ch; font-size: 1.08rem; }
.how ol { margin: 0 0 18px; padding-left: 1.3em; max-width: 58ch; }
.how li { margin: 0 0 6px; padding-left: 4px; }
.turns { display: flex; flex-wrap: wrap; gap: 10px; }
.turns button { font: 600 1rem "Barlow", sans-serif; min-height: 44px; padding: 0 1.1em; border-radius: 10px; border: 0; background: #f2f9ff; color: #06186e; cursor: pointer; }
.turns button:disabled { opacity: .45; cursor: default; }
.how .off { color: var(--muted); font-size: .92rem; margin: 10px 0 0; }
.lead { color: var(--muted); margin: 0 0 14px; max-width: 75ch; }
.does { width: 100%; border-collapse: collapse; margin: 0 0 40px; }
.does th, .does td { text-align: left; vertical-align: top; padding: 8px 16px 8px 0; border-top: 1px solid var(--rule); }
.does th { width: 9.5em; font-weight: 600; }
#controls-h { margin-top: 40px; }
.get { display: grid; grid-template-columns: minmax(0, 1fr) auto; gap: 16px 32px; align-items: center; padding: 24px 28px; margin: 0 0 24px;
  background: var(--card); border: 1px solid var(--rule); border-radius: 18px; }
.get p { margin: 0; max-width: 65ch; }
.get p + p { margin-top: 8px; color: var(--muted); }
.speak { margin: 0; }
@media (max-width: 860px) {
  .worlds { grid-template-columns: repeat(3, minmax(0, 1fr)); }
  .play { grid-template-columns: minmax(0, 1fr); gap: 20px; }
}
@media (max-width: 520px) {
  header nav { margin-left: 0; }
  .worlds { gap: 8px; }
  .worlds small { display: none; }
  .worlds a { padding-bottom: 7px; }
  .worlds a > * { margin-inline: 8px; }
  .worlds b { font-size: 1rem; }
  .does th { width: 6.6em; padding-right: 10px; }
  .get { grid-template-columns: minmax(0, 1fr); padding: 20px; }
  .get .main { justify-self: start; }
}
</style>
"""

HEADER = """<h1>Plankton</h1>
  <p>Five little musical worlds for the M-VAVE FM-1 synth. Play them here, or put them on your own.</p>
  <nav aria-label="Site"><a href="#controls-h">Controls</a><a class="main" href="../install/">Install on your FM-1</a></nav>"""


def picture(i):
    """world i in docs/worlds.png: a row of squares of 480, 16 apart"""
    return f"background-position: {i * 100 / (len(WORLDS) - 1):g}% 0"


def top():
    tiles = "".join(f"""
  <a href="../{w["id"]}/" data-world="{i}"><span class="pic" style="{picture(i)}"></span>"""
                    f"""<b>{html.escape(w["name"])}</b><small>{html.escape(w["kind"])}</small></a>""" for i, w in enumerate(WORLDS))
    return f"""<div class="worlds" id="worlds" role="group" aria-label="Pick a world">{tiles}
</div>
<section class="play">
  <div class="sea pic" id="poster"><canvas id="sea" width="480" height="480" aria-label="The FM-1's screen, large. Click a cell, a bird or a flower to pick it."></canvas>
    <button type="button" class="main" id="dive">Start playing</button></div>
  <div class="how">
    <h2 id="w-name"></h2>
    <p id="w-what"></p>
    <h3>Try this</h3>
    <ol id="w-steps"></ol>
    <div class="turns" id="w-quick"></div>
    <p class="off" id="w-off">These buttons work once you press Start playing.</p>
  </div>
</section>
<h2>The whole FM-1</h2>
<p class="lead">Everything works as it does on the synth. Drag a knob up or down to turn it, and hold a key to play it. After a click
  on the panel, your keyboard plays too: Q to I and A to K are the white keys, and the numbers are the black ones.</p>
"""


BOTTOM = """<section>
  <h2 id="controls-h">What every control does in <span id="c-name"></span></h2>
  <p class="lead">Pick another world at the top of the page to see its controls.</p>
  <table class="does"><tbody id="c-rows"></tbody></table>
</section>
<section class="get">
  <div>
    <h2>Put it on your FM-1</h2>
    <p>You need the FM-1, a USB cable that carries data, and a computer with Chrome or Edge. The install page takes you through it.</p>
    <p>It replaces M-VAVE's firmware, which you can put back later.</p>
  </div>
  <a class="main" href="../install/">Install on your FM-1</a>
</section>
"""

SCRIPT = """
// the picker, the large screen, and its cells as the FM-1's keys
{
  const WORLDS = /*WORLDS*/, COMMON = /*COMMON*/;
  const sea = $("sea"), g = sea.getContext("2d");
  const wait = (ms) => new Promise((r) => setTimeout(r, ms));
  let shown = -1, going = false, starting = false, wanted = -1;
  const press = (c, n) => { if (!node) return; if (n == null) { holdDown("quick", "btn", BTN[c]); letGo("quick"); } else turn(knobs[c], n); };
  // which world the screen shows, by its top right corner; -1 when there is no telling
  function worldNow() {
    const at = (y) => g.getImageData(476, y, 1, 1).data, [r, gr, b, a] = at(2), [r0, g0, b0] = at(1);
    if (!a || r + gr + b < 30) return -1;
    if (r0 > 220 && g0 > 190 && b0 < 110) return 4;                       // Frogbeat's road has a yellow line at the very top
    if (r < 80 && b > 70 && gr > 60 && Math.abs(gr - b) < 45) return 3;   // FlowerGrow's pond
    if (r <= gr) return 0;                                                // SeaLive's water is blue
    return r > 66 ? 2 : 1;                                                // the birds' sky is a deep purple, the race's a lighter one
  }
  function row(name, does) {
    const tr = document.createElement("tr"), th = document.createElement("th"), td = document.createElement("td");
    th.scope = "row"; th.textContent = name; td.textContent = does;
    tr.append(th, td);
    return tr;
  }
  // each world has an address of its own, /frogbeat/ say, which follows the one that is shown (not in make_page.py's page by itself)
  function address(w) {
    if (!document.querySelector("base")) return;
    history.replaceState(null, "", new URL(`../${w.id}/`, document.baseURI));
    document.title = `${w.name} · Plankton for the FM-1`;
  }
  function show(i) {
    if (i === shown) return;
    const w = WORLDS[i];
    if (shown >= 0) address(w);
    shown = i;
    for (const b of $("worlds").children) if (+b.dataset.world === i) b.setAttribute("aria-current", "page"); else b.removeAttribute("aria-current");
    $("poster").style.backgroundPosition = `${i * 100 / (WORLDS.length - 1)}% 0`;
    $("w-name").textContent = $("c-name").textContent = w.name;
    $("w-what").textContent = w.what;
    $("w-steps").replaceChildren(...w.steps.map((s) => { const li = document.createElement("li"); li.textContent = s; return li; }));
    $("w-quick").replaceChildren(...w.quick.map(([label, c, n]) => {
      const b = document.createElement("button");
      b.type = "button"; b.textContent = label; b.disabled = !node || going || starting;
      b.addEventListener("click", () => press(c, n));
      return b;
    }));
    $("c-rows").replaceChildren(...[...w.controls, ...COMMON].map(([c, does]) => row(c, does)));
  }
  // the quick buttons, off while the page is on its way to a world: they would change one it passes through
  const ready = (on) => { for (const b of $("w-quick").children) b.disabled = !on; };
  // to a world: ENV until the screen shows it (the firmware ignores its buttons for the first second)
  async function goTo(i) {
    wanted = i;
    show(i);
    if (!node || going || starting) return;
    going = true;
    ready(false);
    for (let n = 0; n < 24 && worldNow() !== wanted; n++) {
      const was = worldNow();
      if (was >= 0) press("ENV");
      for (let k = 0; k < 40 && worldNow() === was; k++) await wait(25);
      await wait(100);                                                    // (ENV is up again: a press lasts 50 ms)
    }
    going = false;
    if (worldNow() >= 0) show(worldNow());
    ready(true);
  }
  const first = document.body.dataset.world;                              // (a world's own page: that one)
  if (first !== undefined) wanted = +first;
  show(Math.max(0, wanted));
  const paint = () => { g.imageSmoothingEnabled = false; g.drawImage(lcd, 0, 0, 480, 480); if (!going && !starting && worldNow() >= 0) show(worldNow()); };
  const small = drawScreen;
  drawScreen = (fb) => { small(fb); paint(); };
  for (const b of $("worlds").children) b.addEventListener("click", (e) => {
    if (e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;         // (a link: into another tab)
    e.preventDefault();
    goTo(+b.dataset.world);
  });
  // started from either button: the panel's, or the large one, which keeps the page where it is
  function started() {
    if (!node) return;
    $("dive").hidden = $("w-off").hidden = true;
    if (wanted >= 0) goTo(wanted); else ready(true);
  }
  new MutationObserver(started).observe($("start"), { attributes: true, attributeFilter: ["hidden"] });
  $("dive").addEventListener("click", async () => {
    const x = scrollX, y = scrollY;
    $("dive").disabled = true;
    starting = wanted >= 0;                                               // (no flash of the saved world's text before the picked one)
    await switchOn();
    starting = false;
    if (wanted >= 0) goTo(wanted);
    $("dive").disabled = false;
    scrollTo(x, y);
  });
  // links within the page, by hand: the front page has a <base>, which would lead them elsewhere
  document.querySelectorAll('a[href^="#"]').forEach((a) => a.addEventListener("click", (e) => {
    e.preventDefault();
    document.querySelector(a.getAttribute("href")).scrollIntoView();
  }));
  sea.addEventListener("click", (e) => {
    if (!node) return;
    const r = sea.getBoundingClientRect(), x = Math.min(4, Math.floor((e.clientX - r.left) / r.width * 5)), y = Math.min(4, Math.floor((e.clientY - r.top) / r.height * 5));
    const [red, green, blue] = g.getImageData(476, 2, 1, 1).data;
    const px = (e.clientX - r.left) / r.width * 240, py = (e.clientY - r.top) / r.height * 240;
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
    holdDown("sea", "key", !purple ? (4 - y) * 5 + x
      : race ? [0, 2, 4, 6, 7, 9, 11, 12, 14, 16][Math.max(0, Math.min(9, Math.floor(px / 24)))] : white[bird]);
    letGo("sea");
  });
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
<meta name="claude:search" content="A playable test of Plankton, a firmware for the M-VAVE FM-1 synth, inspired by Luminaria in Electroplankton. Five worlds: glowing plankton swim over a 5 by 5 grid of arrows and play a note in each cell; birds shot at a castle drone as they fly; in ArpegiRacer a bird, a runner, a car, a boat and a mole play arpeggios at five speeds; in FlowerGrow, soft tones become bees that play four water lilies; in Frogbeat, a drum machine, the drums you play come by as cars and a frog crosses between them once a bar. Turn arrows, change key, scale and tempo. A music toy, sequencer and synth emulator.">""")
s = once(s, "../fonts/", "fonts/")
s = once(s, "</head>", STYLE + "</head>")
s = once(s, "<h1>PLANKTON</h1>", HEADER)
s = once(s, '<h2 class="sr">The FM-1</h2>', top())
s = once(s, '<details class="speak"', BOTTOM + '<details class="speak"')
# an iPhone in silent mode mutes Web Audio, unless the page says that it plays music (Safari from iOS 17; others lack audioSession)
s = once(s, "    const ac = new AudioContext(", """    if (navigator.audioSession) navigator.audioSession.type = "playback";     // heard in an iPhone's silent mode too
    const ac = new AudioContext(""")
SCRIPT = SCRIPT.replace("/*WORLDS*/", json.dumps(WORLDS)).replace("/*COMMON*/", json.dumps(COMMON))
s = once(s, "</script>\n</body>", SCRIPT + "</script>\n</body>")
(OUT / "index.html").write_text(s)
for f in ("app.wasm", "app.js", "worklet.js", "app_worklet.js"):
    shutil.copy(EMU / f, OUT / f)
shutil.copy(APP / "docs" / "worlds.png", OUT / "worlds.png")
shutil.copytree(EMU / "parts", OUT / "parts")
shutil.copytree(APP / "build" / "fonts", OUT / "fonts")
print(OUT)
