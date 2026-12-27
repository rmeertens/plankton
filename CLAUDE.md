# Working on Plankton

- **Always merge to main.** Finished, tested work goes into `main`; don't leave it waiting on a branch or in an open pull
  request.
- Merging publishes: <https://plankton.meertens.dev/> is served from the top of `main`. So run the simulator scripts in
  `tests/` first, and when the firmware or the page changed, rebuild `website/` and `index.html` (see README.md, "Build it").
- Fetch `main` before you merge. Keep `CNAME` and `.nojekyll`.
