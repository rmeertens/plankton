# Putting Plankton on the FM-1

**This build has not run on a real FM-1 yet.** It has run in an FM-1 emulator, where this website replaced M-VAVE's
V15 firmware with it.

## Before you start

- The FM-1 keeps its firmware in one place, with no spare copy. A write that is cut off can normally be finished by
  plugging in again and pressing Install, but keep the cable in until the page says Done.
- Save any patches you want to keep. This replaces the M-VAVE firmware and may overwrite what it saved.

## Install (Chrome or Edge)

1. Unzip, then double-click `Start Plankton.command`. If macOS won't open it, drag `website/install/index.html` onto
   Chrome instead and go on with step 3: the installer works that way too, only playing in the browser needs the first way.
2. Press **Install on your FM-1** on the page that opens. Connect the FM-1 by USB, straight into the Mac, and close other music apps.
3. Press **Check the FM-1**. It only asks for its name, and should answer `FM-1_015` or similar.
4. Press **Install**, and wait for **Done**.

## Hosting it on a server

`website/` is plain files with relative links: copy it to any static web host, at the top or in a subfolder.
**It must be opened over https://** (or on localhost), because browsers allow MIDI only there. The FM-1 is plugged into
the computer with the browser, not into the server.

## Going back, or if it won't start

- After two failed starts it goes into SAFE MODE, where USB still works, so you can install again.
- To go back, open **Go back to M-VAVE's firmware** on the page, with M-VAVE's `FM-1.fwsc` from their site.
- If it doesn't start at all: https://github.com/hugelton/felucca-bsp/tree/main/tools (`fm1_rescue.sh`, for macOS).

## Controls

**ENV** goes to the next world: SeaLive, Birds, ArpegiRacer, FlowerGrow, Frogbeat. What every key and knob does in
each of them is on the page where you play it, and at https://github.com/rmeertens/plankton#controls.

Built on fm1-base and felucca-bsp (MPL-2.0); the installer is fm1-base's, with a connection check added.

The keys and knobs are ignored for about the first second after switching on.
