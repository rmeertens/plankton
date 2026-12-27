// SPDX-License-Identifier: MPL-2.0
// Google Analytics for https://plankton.meertens.dev/, and only there: not on a computer of your own, nor on another host.
// web/make_site.py puts the measurement ID in; without one it leaves this out.
(() => {
  "use strict";
  const ID = "G-XXWYNZC7YH", HOST = "plankton.meertens.dev";
  if (location.hostname !== HOST) return;
  window.dataLayer = window.dataLayer || [];
  window.gtag = function () { window.dataLayer.push(arguments); };
  window.gtag("js", new Date());
  window.gtag("config", ID, { allow_google_signals: false, allow_ad_personalization_signals: false });
  const s = document.createElement("script");
  s.async = true;
  s.src = `https://www.googletagmanager.com/gtag/js?id=${ID}`;
  document.head.append(s);
})();
