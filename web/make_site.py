#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The flashing website, in one folder that runs on your own computer: fm1-base's web installer with this package inside.
    python3 web/make_site.py FM1_BASE_DIR       # build/plankton.fwsc, build/page -> build/site
The installer (index.html) holds the package itself, so it also works opened as a file. The browser test in play/ needs
a web server. build/site/website is the website: plain files with relative links, for any static host at any path.
"Start Plankton.command" beside it serves it to this computer only."""
import base64
import hashlib
import json
import shutil
import sys
import zipfile
from pathlib import Path

APP = Path(__file__).resolve().parent.parent
BASE = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(BASE / "tools"))
from make_site import product_of, strip_module  # noqa: E402

TOP = APP / "build" / "site"
OUT = TOP / "website"
PKG = APP / "build" / "plankton.fwsc"


def swap(html, old, new):
    """fm1-base's page changed since this was written: stop, rather than leave a part out"""
    if html.count(old) != 1:
        raise SystemExit(f"web/installer.html: {html.count(old)} times, not once: {old[:70]!r}")
    return html.replace(old, new)


CHECK_HTML = """<p id="insecure" class="backup" hidden><strong>This address can't reach the FM-1.</strong> Browsers allow MIDI only on an https:// address, or on localhost. Open this page over https.</p>
  <p class="small">Test build: it has run in an FM-1 emulator, not yet on a real FM-1.</p>
  <h2>1. Check the connection</h2>
  <p>Connect the FM-1 by USB, straight into the computer, and close other music apps. This only asks the FM-1 its name and writes nothing. The browser asks once to allow MIDI.</p>
  <p><button type="button" class="plain" id="check">Check the FM-1</button></p>
  <p id="checkstatus" role="status"></p>
  <h2>2. Install Plankton</h2>
  <p data-t="intro">"""

CHECK_JS = """
/* the check: the FM-1's name, read as the install reads it; nothing is written */
$("check").addEventListener("click", async () => {
  if (writing) return;
  const st = (txt) => { $("checkstatus").textContent = txt; };
  if (!navigator.requestMIDIAccess) { st(t("nomidi")); return; }
  let midi;
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { st(t("denied")); return; }
  $("check").disabled = true;
  st("Asking...");
  try {
    const up = updater(midi), dev = await up.findAny(null);
    remember(up.answered);
    if (!dev) { st(t("notfound")); showPorts(midi); }
    else {
      const { id, name } = dev;
      dev.link.close();
      if (IS_OTA(id)) st(`Found an FM-1 waiting to finish an update (${id.text}). Press Install to finish it.`);
      else if (id.model !== "FM-1") st(`Found ${id.text} on "${name}". That is not an FM-1, so don't install.`);
      else st(`Found the FM-1 on "${name}", running ${id.text}${id.text.startsWith("FM-1_83") ? " (Plankton)" : IS_STOCK(id.text) ? " (M-VAVE's own firmware)" : ""}. Ready to install.`);
    }
  } catch (e) { st(t("error") + (e && e.message)); }
  $("check").disabled = false;
});
if (!isSecureContext) { $("insecure").hidden = false; TEXT.en.nomidi = "MIDI is blocked at this address. Open the page over https."; show(); }
if (location.protocol === "file:") $("playlink").hidden = true;   /* (the browser test needs the server) */
</script>"""


def main():
    raw = PKG.read_bytes()
    html = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    sha = hashlib.sha256(raw).hexdigest()
    meta = json.dumps({"version": f"test build {sha[:8]}", "product": product_of(raw), "backup": False, "res": None,
                       "boot": None, "pkg": "data:application/octet-stream;base64," + base64.b64encode(raw).decode()})
    # the page's words, for a first install over M-VAVE's firmware and a package that is in the page
    html = swap(html, '<button type="button" class="lang" id="lang" lang="ja">', '<button type="button" class="lang" id="lang" lang="ja" hidden>')
    html = swap(html, '<p data-t="intro">', CHECK_HTML)
    html = swap(html, 'intro: "Connect the FM-1 by USB, then press Install. It works in Chrome or Edge; the browser asks once to allow MIDI: allow it."',
                'intro: "This replaces the firmware on the FM-1. It takes a few minutes at most."')
    html = swap(html, 'confirmbak: "Installing can lose what {{NAME}} has saved."',
                'confirmbak: "Installing can lose the patches and settings saved on the FM-1."')
    html = swap(html, 'manual: "Back to {{NAME}}"', 'manual: "Play Plankton in the browser, and see what each control does"')
    html = swap(html, '<p><a href="../" data-t="manual">', '<p id="playlink"><a href="play/" data-t="manual">')
    html = swap(html, "</script>\n</body>", CHECK_JS + "\n</body>")
    for key, val in (("RES", ""), ("RES_JA", ""), ("NAME", "Plankton"), ("REPO", "plankton-source.zip"),
                     ("REPO_SHORT", "plankton-source.zip"), ("LICENSE", "MPL-2.0"), ("CREDITS", "")):
        html = html.replace("{{" + key + "}}", val)
    for mark, val in (("/*LIB*/", lib), ("/*META*/", meta), ("/*APP*/", "null")):
        html = swap(html, mark, val)
    shutil.rmtree(TOP, ignore_errors=True)
    OUT.mkdir(parents=True)
    (OUT / "index.html").write_text(html, encoding="utf-8")
    shutil.copytree(APP / "build" / "page", OUT / "play")
    shutil.copy(PKG, OUT / "plankton.fwsc")
    shutil.copy(BASE / "LICENSE", OUT / "LICENSE.txt")
    shutil.copy(APP / "web" / "FLASHING.md", TOP / "FLASHING.md")
    start = TOP / "Start Plankton.command"
    shutil.copy(APP / "web" / "start.command", start)
    start.chmod(0o755)
    with zipfile.ZipFile(OUT / "plankton-source.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(APP.rglob("*")):
            rel = f.relative_to(APP)
            if f.is_file() and rel.parts[0] not in ("build", "website", ".git") and "__pycache__" not in rel.parts:
                z.write(f, Path("plankton") / rel)
    # the game as the front page of this repository's own site (GitHub Pages, from the top of main): the same page, its
    # files taken from website/play
    page = (APP / "build" / "page" / "index.html").read_text(encoding="utf-8")
    for old, new in (('<html lang="en">\n<head>', '<html lang="en">\n<head>\n<base href="website/play/">'),
                     ("</body>", '<p style="margin:24px 0;text-align:center"><a style="color:inherit" href="https://github.com/rmeertens/plankton">'
                                 "Source and firmware on GitHub (MPL-2.0)</a></p>\n</body>")):
        if page.count(old) != 1:
            raise SystemExit(f"make_site: {old} is {page.count(old)} times in the game's page")
        page = page.replace(old, new)
    (APP / "build" / "index.html").write_text(page, encoding="utf-8")
    print(f"{TOP}  {product_of(raw)}  package sha256 {sha}")


main()
