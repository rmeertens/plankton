# Working on Plankton

- **Always merge to main.** Finished, tested work goes into `main`; don't leave it waiting on a branch or in an open pull
  request.
- Merging publishes: <https://plankton.meertens.dev/> is served from the top of `main`. So run the simulator scripts in
  `tests/` first, and when the firmware or the page changed, rebuild the website, which is
  at the top of this repository (see README.md, "Build it"). `website/` only sends the old addresses on.
- Fetch `main` before you merge. Keep `CNAME` and `.nojekyll`.
