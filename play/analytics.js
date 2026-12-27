// SPDX-License-Identifier: MPL-2.0
// Google Analytics for https://plankton.meertens.dev/, and only there: not on a computer of your own, nor on another host.
// Nothing is asked of Google, and no cookie is set, before the visitor says yes. The answer is kept in this browser, and
// "Cookies" at the foot of the page asks again. web/make_site.py puts the measurement ID in; without one it leaves this out.
(() => {
  "use strict";
  const ID = "G-XXWYNZC7YH", HOST = "plankton.meertens.dev", KEY = "plankton-analytics", PREFIX = "plankton";
  if (location.hostname !== HOST) return;
  let answer = null, running = false;
  try { answer = localStorage.getItem(KEY); } catch { /* private window: it is asked each time */ }

  function start() {
    window[`ga-disable-${ID}`] = false;
    if (running) return;
    running = true;
    window.dataLayer = window.dataLayer || [];
    window.gtag = function () { window.dataLayer.push(arguments); };
    window.gtag("js", new Date());
    window.gtag("config", ID, { cookie_domain: HOST, cookie_prefix: PREFIX, allow_google_signals: false, allow_ad_personalization_signals: false });
    const s = document.createElement("script");
    s.async = true;
    s.src = `https://www.googletagmanager.com/gtag/js?id=${ID}`;
    document.head.append(s);
  }
  function stop() {                                    // and its cookies away: plankton_ga, plankton_ga_XXXX, not the _ga of other meertens.dev sites
    window[`ga-disable-${ID}`] = true;
    for (const c of document.cookie.split("; ").map((x) => x.split("=")[0]).filter((x) => x.startsWith(`${PREFIX}_ga`)))
      for (const d of ["", `; domain=${HOST}`]) document.cookie = `${c}=; path=/; max-age=0${d}`;
  }

  const style = document.createElement("style");
  style.textContent = `
    .ask { position: fixed; z-index: 10; inset: auto 16px 16px; max-width: 620px; margin: 0 auto; display: flex; flex-wrap: wrap; align-items: center;
      gap: 12px 20px; padding: 16px 20px; border-radius: 14px; background: #f2f9ff; color: #06186e; box-shadow: 0 8px 32px rgba(0, 0, 0, .4);
      font: 400 1rem/1.45 "Barlow", "Helvetica Neue", Arial, sans-serif; }
    .ask[hidden] { display: none; }
    .ask p { flex: 1 1 18rem; margin: 0; }
    .ask div { display: flex; gap: 10px; }
    .ask button { font: 600 1rem "Barlow", sans-serif; min-height: 44px; padding: 0 1.2em; border: 2px solid #06186e; border-radius: 999px;
      background: #f2f9ff; color: #06186e; cursor: pointer; }
    .ask button:focus-visible { outline: 3px solid #0f4fc0; outline-offset: 2px; }
    .askagain { text-align: center; margin: 16px 0; }
    .askagain button { font: 400 .92rem "Barlow", sans-serif; min-height: 32px; background: none; border: 0; padding: 4px 8px; color: #f2f9ff; text-decoration: underline; cursor: pointer; }`;
  const ask = document.createElement("section");
  ask.className = "ask";
  ask.setAttribute("aria-label", "Cookies");
  ask.innerHTML = `<p>May this site use Google Analytics cookies, to count visits and see which pages are used?</p>
    <div><button type="button" value="no">No</button><button type="button" value="yes">Yes</button></div>`;
  const again = document.createElement("p");
  again.className = "askagain";
  again.innerHTML = '<button type="button">Cookies</button>';
  const show = (on) => { ask.hidden = !on; };
  for (const b of ask.querySelectorAll("button")) b.addEventListener("click", () => {
    try { localStorage.setItem(KEY, b.value); } catch { /* until the page is closed */ }
    show(false);
    if (b.value === "yes") start(); else stop();
  });
  again.firstChild.addEventListener("click", () => { show(true); ask.querySelector("button").focus(); });
  document.head.append(style);
  document.body.append(again, ask);
  show(answer !== "yes" && answer !== "no");
  if (answer === "yes") start();
})();
