// Mare Nox pages: one switch between English and Danish.
// The page is English without this script. The choice is kept in localStorage;
// until the reader chooses, the first of the browser's languages that is Danish or English decides.
(function () {
  'use strict';
  var KEY = 'marenox-lang';
  var root = document.documentElement;

  function fromBrowser() {
    var list = (navigator.languages && navigator.languages.length) ? navigator.languages : [navigator.language || 'en'];
    for (var i = 0; i < list.length; i++) {
      var code = String(list[i] || '').toLowerCase().slice(0, 2);
      if (code === 'da' || code === 'en') { return code; }
    }
    return 'en';
  }

  function remembered() {
    try {
      var v = window.localStorage.getItem(KEY);
      return (v === 'en' || v === 'da') ? v : null;
    } catch (e) {
      return null;
    }
  }

  function remember(lang) {
    try { window.localStorage.setItem(KEY, lang); } catch (e) { /* no storage: the choice holds for this page */ }
  }

  function alts() {
    var imgs = document.querySelectorAll('img[data-alt-da]');
    for (var i = 0; i < imgs.length; i++) {
      if (!imgs[i].hasAttribute('data-alt-en')) { imgs[i].setAttribute('data-alt-en', imgs[i].getAttribute('alt') || ''); }
    }
    return imgs;
  }

  function show(lang) {
    root.setAttribute('data-l', lang);
    root.setAttribute('lang', lang);
    var t = document.querySelector('title');
    if (t && t.getAttribute('data-' + lang)) { document.title = t.getAttribute('data-' + lang); }
    var m = document.querySelector('meta[name=description]');
    if (m && m.getAttribute('data-' + lang)) { m.setAttribute('content', m.getAttribute('data-' + lang)); }
    var imgs = alts();
    for (var i = 0; i < imgs.length; i++) {
      imgs[i].setAttribute('alt', lang === 'da' ? imgs[i].getAttribute('data-alt-da') : imgs[i].getAttribute('data-alt-en'));
    }
    var buttons = document.querySelectorAll('.lang button[data-set]');
    for (var j = 0; j < buttons.length; j++) {
      buttons[j].setAttribute('aria-pressed', buttons[j].getAttribute('data-set') === lang ? 'true' : 'false');
    }
  }

  show(remembered() || fromBrowser());

  var buttons = document.querySelectorAll('.lang button[data-set]');
  for (var k = 0; k < buttons.length; k++) {
    buttons[k].addEventListener('click', function () {
      var lang = this.getAttribute('data-set') === 'da' ? 'da' : 'en';
      remember(lang);
      show(lang);
    });
  }
})();
