#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The website: the game, an address for each of its worlds, and fm1-base's web installer with this package inside.
    python3 web/make_site.py FM1_BASE_DIR       # build/plankton.fwsc, build/page -> build/site
build/site/website is plain files with relative links, for any static host at any path:
    index.html              the game                sealive/, birds/, ...  the game, in that world (web/worlds.py)
    install/                the installer. It holds the package itself, so it also works opened as a file
    play/                   what the game loads
The top of this repository holds the same files: that is what https://plankton.meertens.dev/ serves.
"Start Plankton.command" beside website/ serves it to this computer only."""
import base64
import hashlib
import html as text
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

APP = Path(__file__).resolve().parent.parent
BASE = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(BASE / "tools"))
sys.path.insert(1, str(APP / "web"))
from worlds import WORLDS  # noqa: E402
from make_site import product_of, strip_module  # noqa: E402

TOP = APP / "build" / "site"
OUT = TOP / "website"
PKG = APP / "build" / "plankton.fwsc"
ANALYTICS_ID = "G-XXWYNZC7YH"            # Google Analytics' measurement ID, meertens.dev's; empty: no analytics (web/analytics.js)
HOST = (APP / "CNAME").read_text().strip()


def swap(html, old, new):
    """fm1-base's page changed since this was written: stop, rather than leave a part out"""
    if html.count(old) != 1:
        raise SystemExit(f"web/installer.html: {html.count(old)} times, not once: {old[:70]!r}")
    return html.replace(old, new)


STYLE = """
  /* the game page's colours and type */
  :root, :root[data-theme="light"], :root[data-theme="dark"], :root:not([data-theme="light"]) { --bg: #06186e; --fg: #f2f9ff; --dim: #b4d3fb;
    --accent: #ffe246; --on-accent: #06186e; --bad: #ffb0a0; --focus: #96ff5a; --card: #0d2a94; --rule: #2b52c4; color-scheme: dark; }
  html { background: #0c3aa6; }
  body { background: linear-gradient(#06186e, #0f4fc0); font: 400 16px/1.55 "Barlow", "Helvetica Neue", Arial, sans-serif; }
  .top, main, footer { max-width: 760px; margin: 0 auto; padding-inline: 16px; }
  .top { display: flex; flex-wrap: wrap; align-items: baseline; justify-content: space-between; gap: 4px 20px; padding-block: 20px 0; }
  .top b { font: 700 1.4rem/1.2 "Barlow Semi Condensed", sans-serif; }
  main { padding-top: 28px; }
  footer { padding-block: 16px 48px; }
  h1, h2 { font-family: "Barlow Semi Condensed", "Barlow", sans-serif; font-weight: 700; line-height: 1.2; }
  h1 { font-size: 2.2rem; margin: 0 0 8px; }
  h2 { font-size: 1.35rem; margin: 0 0 8px; }
  button { font-weight: 600; min-height: 44px; }
  a { color: var(--accent); }
  .intro { font-size: 1.1rem; }
  .note { background: #3a2f00; border: 1px solid var(--accent); border-radius: 12px; padding: 14px 18px; margin: 0 0 24px; }
  .note p { margin: 0; }
  .note p + p { margin-top: 8px; }
  .steps { list-style: none; counter-reset: step; margin: 0 0 32px; padding: 0; }
  .steps > li { counter-increment: step; position: relative; background: var(--card); border: 1px solid var(--rule); border-radius: 16px;
    padding: 20px 24px 20px 72px; margin: 0 0 12px; }
  .steps > li::before { content: counter(step); position: absolute; left: 20px; top: 17px; width: 34px; height: 34px; border-radius: 50%;
    display: grid; place-items: center; background: var(--fg); color: var(--bg); font: 700 1.15rem/1 "Barlow Semi Condensed", sans-serif; }
  .steps > li.done::before { content: "\\2713"; background: #96ff5a; }
  .steps > li > :last-child, #work > p:last-of-type, .steps p:has(+ p:empty) { margin-bottom: 0; }
  .steps ul { margin: 0; padding-left: 1.2em; }
  .steps li li { margin: 0 0 4px; }
  #checkstatus:empty, #status:empty { display: none; }
  #checkstatus, #status { font-weight: 600; min-height: 0; }
  progress { height: 12px; }
  progress[value="0"] { display: none; }                     /* no empty bar before there is something to show */
  .more h2 { border-bottom: 1px solid var(--rule); padding-bottom: 12px; margin: 0; }
  .more details { border-bottom: 1px solid var(--rule); }
  .more summary { cursor: pointer; padding: 14px 0; font: 600 1.1rem/1.3 "Barlow Semi Condensed", sans-serif; }
  .more details > :last-child { margin-bottom: 20px; }
  .backup { background: none; }
  @media (max-width: 520px) {
    .steps > li { padding: 18px; }
    .steps > li::before { position: static; margin: 0 0 10px; }
  }
</style>"""

# the page's own layout around the installer's parts: every id and script hook of fm1-base's <main> is in here (main() checks)
MAIN = """<header class="top"><b>Plankton</b><nav class="playlink"><a href="../">Play it in the browser</a></nav></header>
<main>
  <button type="button" class="lang" id="lang" lang="ja" hidden></button>
  <h1>Install Plankton on your FM-1</h1>
  <p class="intro">Connect, check, install: three steps, all on this page. The writing itself takes a few minutes at most.</p>
  <div id="insecure" class="note" hidden><p><strong>This address can't reach the FM-1.</strong> Browsers allow MIDI only on an https:// address, or on localhost. Open this page over https.</p></div>
  <div id="nobrowser" class="note" hidden><p><strong>This browser can't install it.</strong> Open this page in Chrome or Edge on a computer.</p></div>
  <div class="note">
    <p><strong>Before you start.</strong> The FM-1 has no spare copy of its firmware, so if something goes wrong while it is written it may not start until you <a href="https://github.com/hugelton/felucca-bsp/tree/main/tools" target="_blank" rel="noopener">recover it with a Mac<span class="sr"> (opens in a new tab)</span></a>.</p>
    <p>It replaces M-VAVE's firmware, and the patches and settings saved on the FM-1 can be lost. You can <a href="#stock" id="tostock">put M-VAVE's firmware back</a> later.</p>
  </div>
  <ol class="steps">
    <li id="step1">
      <h2>Connect the FM-1</h2>
      <ul>
        <li>Switch it on, and plug its USB cable straight into this computer, not into a hub. Use a cable that carries data.</li>
        <li>Close other music apps, and other tabs that use MIDI.</li>
      </ul>
    </li>
    <li id="step2">
      <h2>Check that it answers</h2>
      <p>This only asks the FM-1 for its name. If your browser asks to allow MIDI, allow it.</p>
      <p><button type="button" class="plain" id="check">Check the FM-1</button></p>
      <p id="checkstatus" role="status"></p>
      <div id="portpick" hidden>
        <h2 data-t="pickh"></h2>
        <p class="small" data-t="pickwhy"></p>
        <ul id="portlist" class="small"></ul>
        <p id="pickstatus" role="status"></p>
      </div>
    </li>
    <li id="step3">
      <h2>Install Plankton</h2>
      <p><strong>Keep the cable in and the FM-1 on until this page says Done.</strong> Its screen shows UPDATING, or stays dark, while it is written.</p>
      <p><button type="button" id="go" disabled data-t="install">Install</button></p>
      <div id="work">
        <label class="sr" for="bar" data-t="progress">Progress</label>
        <progress id="bar" max="100" value="0"></progress>
        <p id="status" role="status"></p>
        <p id="alert" role="alert"></p>
        <pre id="log"></pre>
      </div>
    </li>
  </ol>
  <div id="mbootopt" hidden><input type="checkbox" id="mboot"><label for="mboot" data-t="mboot"></label></div>
  <section class="more">
    <h2>If you need more</h2>
    <details>
      <summary>It stopped halfway, or the FM-1 won't start</summary>
      <ol>
        <li>Plug the USB cable in again and press Install again. An update that was cut off can normally be finished that way.</li>
        <li>After two failed starts the FM-1 goes into SAFE MODE. USB still works there, so press Install again.</li>
        <li>If it doesn't start at all, a Mac can put M-VAVE's firmware back: <a href="https://github.com/hugelton/felucca-bsp/tree/main/tools" target="_blank" rel="noopener">recovering an FM-1 that won't start<span class="sr"> (opens in a new tab)</span></a>.</li>
      </ol>
    </details>
    <details id="stock">
      <summary>Go back to M-VAVE's firmware</summary>
      <p>This writes M-VAVE's own firmware back over the same USB cable. What Plankton saved may be lost.</p>
      <ol>
        <li>Download M-VAVE's firmware: <a id="stocklink" href="https://yms-file-store.oss-cn-hongkong.aliyuncs.com/software/firmware/FM-1.fwsc">FM-1.fwsc</a></li>
        <li><label for="stockfile">Choose the file you downloaded:</label><br><input type="file" id="stockfile" accept=".fwsc"></li>
        <li>Connect the FM-1 by USB and press the button.</li>
      </ol>
      <p><button type="button" id="stockgo" disabled data-t="stockinstall">Install the stock firmware</button></p>
      <p class="small">M-VAVE's own updater, M-UPGRADE 3.11, can do it too: <a href="https://www.m-vave.com/download" target="_blank" rel="noopener">www.m-vave.com/download<span class="sr"> (opens in a new tab)</span></a></p>
    </details>
    <details>
      <summary>Report a crash</summary>
      <p data-t="reportwhy"></p>
      <p><button type="button" class="plain" id="reportgo" data-t="reportread">Read the crash report</button>
        <button type="button" id="reportcopy" hidden data-t="reportcopy">Copy</button></p>
      <p id="reportstatus" role="status"></p>
      <label class="sr" for="report" data-t="reportlabel">Crash report</label>
      <textarea id="report" readonly hidden rows="14"></textarea>
    </details>
    <details>
      <summary>Download the files</summary>
      <p><a href="plankton.fwsc" download>plankton.fwsc</a>, the firmware this page installs, and <a href="plankton-source.zip" download>plankton-source.zip</a>, its source.</p>
    </details>
  </section>
</main>"""

CHECK_JS = """
/* the check: the FM-1's name, read as the install reads it; nothing is written */
$("check").addEventListener("click", async () => {
  if (writing) return;
  const st = (txt) => { $("checkstatus").textContent = txt; };
  if (!navigator.requestMIDIAccess) { st(t("nomidi")); return; }
  let midi;
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { st(t("denied")); return; }
  $("check").disabled = true;
  $("step1").classList.remove("done"); $("step2").classList.remove("done");
  $("portpick").hidden = true;
  st("Asking...");
  try {
    const up = updater(midi), dev = await up.findAny(null);
    remember(up.answered);
    if (!dev) { st(t("notfound").replace("press Install again", "press Check again")); showPorts(midi); }
    else {
      const { id, name } = dev;
      dev.link.close();
      if (IS_OTA(id)) st(`Found an FM-1 waiting to finish an update (${id.text}). Press Install to finish it.`);
      else if (id.model !== "FM-1") st(`Found ${id.text} on "${name}". That is not an FM-1, so don't install.`);
      else {
        $("step1").classList.add("done"); $("step2").classList.add("done");
        st(`Found the FM-1 on "${name}", running ${id.text}${id.text.startsWith("FM-1_83") ? " (Plankton)" : IS_STOCK(id.text) ? " (M-VAVE's own firmware)" : ""}. Go on to step 3.`);
      }
    }
  } catch (e) { st(t("error") + (e && e.message)); }
  $("check").disabled = false;
});
if (!isSecureContext) { $("insecure").hidden = false; TEXT.en.nomidi = "MIDI is blocked at this address. Open the page over https."; show(); }
else if (!navigator.requestMIDIAccess) $("nobrowser").hidden = false;
if (location.protocol === "file:") document.querySelector(".playlink").hidden = true;   /* (the browser test needs the server) */
/* the progress and the messages beside the button they are about: under Install, or with M-VAVE's firmware */
const workTo = (el) => el.append($("work"));
$("go").addEventListener("click", () => workTo($("step3")), true);
$("stockgo").addEventListener("click", () => workTo($("stock")), true);
$("stockfile").addEventListener("change", () => workTo($("stock")), true);
$("tostock").addEventListener("click", () => { $("stock").open = true; });
</script>"""


MOVED = """<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Plankton for the FM-1</title>
<meta http-equiv="refresh" content="0; url={to}">
<p><a href="{to}">This page has moved</a></p>
</html>
"""


def counted(html, path):
    """the page with web/analytics.js, which is at path from it"""
    return swap(html, "</body>", f'<script src="{path}analytics.js"></script>\n</body>') if ANALYTICS_ID else html


def addressed(html, path, title):
    """the page with its own address for search engines, after its title"""
    return swap(html, title, f'{title}\n<link rel="canonical" href="https://{HOST}/{path}">')


def sitemap(out):
    """sitemap.xml with every page, and robots.txt, which says where it is"""
    pages = ["", *(f"{w['id']}/" for w in WORLDS), "install/"]
    urls = "".join(f"  <url><loc>https://{HOST}/{p}</loc></url>\n" for p in pages)
    (out / "sitemap.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n'
                                     f'<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{urls}</urlset>\n', encoding="utf-8")
    (out / "robots.txt").write_text(f"User-agent: *\nAllow: /\n\nSitemap: https://{HOST}/sitemap.xml\n", encoding="utf-8")


def game(out):
    """the game's page at the top, and once more for each world; the files it loads are in play/"""
    page = (APP / "build" / "page" / "index.html").read_text(encoding="utf-8")
    page = swap(page, "</body>", '<p style="margin:24px 0;text-align:center"><a style="color:inherit" href="https://github.com/rmeertens/plankton">'
                                 "Source and firmware on GitHub (MPL-2.0)</a></p>\n</body>")
    page = counted(page, "")
    if ANALYTICS_ID:
        if not re.fullmatch(r"G-[A-Z0-9]+", ANALYTICS_ID):
            raise SystemExit(f"make_site: {ANALYTICS_ID!r} is not a measurement ID")
        js = (APP / "web" / "analytics.js").read_text(encoding="utf-8")
        js = swap(swap(js, "/*ID*/", ANALYTICS_ID), "/*HOST*/", HOST)
        (out / "play" / "analytics.js").write_text(js, encoding="utf-8")
    head = '<html lang="en">\n<head>'
    title = "<title>Plankton for the FM-1</title>"
    (out / "index.html").write_text(addressed(swap(page, head, head + '\n<base href="play/">'), "", title), encoding="utf-8")
    for i, w in enumerate(WORLDS):
        own = swap(page, head, head + '\n<base href="../play/">')
        own_title = f"<title>{text.escape(w['name'])} · Plankton for the FM-1</title>"
        own = addressed(swap(own, title, own_title), f"{w['id']}/", own_title)
        own = swap(own, "\n<body>", f'\n<body data-world="{i}">')
        own = re.sub(r'<meta name="description" content="[^"]*">', lambda _: f'<meta name="description" content="{text.escape(w["what"])}">', own)
        (out / w["id"]).mkdir()
        (out / w["id"] / "index.html").write_text(own, encoding="utf-8")
    (out / "play" / "index.html").write_text(MOVED.format(to="../"), encoding="utf-8")       # the game's address before


def main():
    raw = PKG.read_bytes()
    html = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    sha = hashlib.sha256(raw).hexdigest()
    meta = json.dumps({"version": f"test build {sha[:8]}", "product": product_of(raw), "backup": False, "res": None,
                       "boot": None, "pkg": "data:application/octet-stream;base64," + base64.b64encode(raw).decode()})
    # this page's layout in place of the installer's; its script finds its parts by their ids
    start, end = html.index("<main>"), html.index("</main>") + len("</main>")
    lost = set(re.findall(r'\bid="([^"]+)"', html[start:end])) - set(re.findall(r'\bid="([^"]+)"', MAIN))
    if lost:
        raise SystemExit(f"web/installer.html has parts that make_site.py's page lacks: {sorted(lost)}")
    html = html[:start] + MAIN + html[end:]
    html = swap(html, "</style>", STYLE)
    html = swap(html, "<style>", '<link rel="stylesheet" href="../play/fonts/fonts.css">\n<style>')
    html = swap(html, 'confirmbak: "Installing can lose what {{NAME}} has saved."',
                'confirmbak: "Installing can lose the patches and settings saved on the FM-1."')
    html = swap(html, "</script>\n</body>", CHECK_JS + "\n</body>")
    html = swap(html, 'put the stock firmware back first (\\"Back to the stock firmware\\")', 'put it back first (\\"Go back to M-VAVE\'s firmware\\", below)')
    for key, val in (("RES", ""), ("RES_JA", ""), ("NAME", "Plankton"), ("REPO", "plankton-source.zip"),
                     ("REPO_SHORT", "plankton-source.zip"), ("LICENSE", "MPL-2.0"), ("CREDITS", "")):
        html = html.replace("{{" + key + "}}", val)
    for mark, val in (("/*LIB*/", lib), ("/*META*/", meta), ("/*APP*/", "null")):
        html = swap(html, mark, val)
    shutil.rmtree(TOP, ignore_errors=True)
    install = OUT / "install"
    install.mkdir(parents=True)
    title = "<title>Install · Plankton</title>"
    html = addressed(html, "install/", title)
    html = swap(html, title, title + '\n<meta name="description" content="Install Plankton, five little musical worlds, on your M-VAVE FM-1 from the browser.">')
    (install / "index.html").write_text(counted(html, "../play/"), encoding="utf-8")
    shutil.copy(PKG, install / "plankton.fwsc")
    shutil.copy(BASE / "LICENSE", install / "LICENSE.txt")
    shutil.copytree(APP / "build" / "page", OUT / "play")
    game(OUT)
    sitemap(OUT)
    shutil.copy(APP / "web" / "FLASHING.md", TOP / "FLASHING.md")
    start = TOP / "Start Plankton.command"
    shutil.copy(APP / "web" / "start.command", start)
    start.chmod(0o755)
    with zipfile.ZipFile(install / "plankton-source.zip", "w", zipfile.ZIP_DEFLATED) as z:
        built = {"build", "website", ".git", *(f.name for f in OUT.iterdir())}
        for f in sorted(APP.rglob("*")):
            rel = f.relative_to(APP)
            if f.is_file() and rel.parts[0] not in built and "__pycache__" not in rel.parts:
                z.write(f, Path("plankton") / rel)
    print(f"{TOP}  {product_of(raw)}  package sha256 {sha}")


main()
