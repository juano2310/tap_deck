// Tap Deck site. No libraries. Everything here adds to a page that already works without it.
(() => {
  'use strict';
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => [...root.querySelectorAll(sel)];
  const read = (id) => { try { return JSON.parse($(id).textContent); } catch (e) { return null; } };
  const wait = (ms) => new Promise((done) => setTimeout(done, ms));
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

  // ---- The app used to live at this address. Remove the service worker it left here (the one at app/ stays)
  if ('serviceWorker' in navigator) {
    const here = new URL('./', location.href).pathname;
    navigator.serviceWorker.getRegistrations()
      .then((all) => all.forEach((r) => { if (new URL(r.scope).pathname === here) r.unregister(); }))
      .catch(() => {});
  }

  // ---- Design your card: start fetching the app when the pointer or the keyboard reaches a link to it
  let warmed = false;
  const warm = () => {
    if (warmed) return;
    warmed = true;
    for (const file of ['app/flutter_bootstrap.js', 'app/main.dart.js']) {
      const link = el('link');
      link.rel = 'prefetch';
      link.href = file;
      document.head.append(link);
    }
  };
  for (const a of $$('a[data-app]')) {
    a.addEventListener('pointerenter', warm, { passive: true });
    a.addEventListener('touchstart', warm, { passive: true });
    a.addEventListener('focus', warm);
  }

  // ---- Nav: mark the section that is on screen
  const links = new Map($$('.fox-sitenav__links a').map((a) => [a.getAttribute('href').slice(1), a]));
  if ('IntersectionObserver' in window && links.size) {
    const seen = new Set();
    const spy = new IntersectionObserver((entries) => {
      for (const e of entries) e.isIntersecting ? seen.add(e.target.id) : seen.delete(e.target.id);
      let current = null;
      for (const id of links.keys()) if (seen.has(id)) current = id;
      for (const [id, a] of links) id === current ? a.setAttribute('aria-current', 'true') : a.removeAttribute('aria-current');
    }, { rootMargin: '-45% 0px -50% 0px' });
    for (const id of links.keys()) { const s = document.getElementById(id); if (s) spy.observe(s); }
  }

  // ---- Albums. The list is written into the page when the site is built: names, songs, and the address
  //      of each cover in Apple's catalogue. The covers themselves are not part of this site.
  const albums = read('#albums') || [];
  const shots = read('#shots') || {};
  if (!albums.length || !('ResizeObserver' in window)) return;

  const coverUrl = (a, size) => (a.cover ? a.cover.replaceAll('{size}', size) : '');
  const cover = (a, size, cls) => {
    const box = el('span', cls);
    const url = coverUrl(a, size);
    if (url) {
      const img = new Image();
      img.alt = '';
      img.decoding = 'async';
      img.referrerPolicy = 'no-referrer';
      img.addEventListener('error', () => img.remove());        // no cover: the plain square stays
      img.src = url;
      box.append(img);
    }
    return box;
  };
  const arrived = (root) => Promise.race([wait(1500), Promise.all($$('img', root).map((img) => (img.decode ? img.decode().catch(() => {}) : null)))]);
  const clock = (s) => `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
  const total = (a) => a.tracks.reduce((sum, t) => sum + (t[1] || 0), 0);

  const cardFront = (a, size = 600) => {
    const card = el('span', 'crd');
    const text = el('span', 'crd__text');
    text.append(el('span', 'crd__title', a.title), el('span', 'crd__artist', a.artist));
    const foot = el('span', 'crd__foot');
    const minutes = Math.round(total(a) / 60);
    foot.append(el('b', '', a.service), el('span', '', `${a.tracks.length} tracks${minutes ? `\u2002${minutes} min` : ''}`));
    card.append(cover(a, size, 'crd__cover'), text, foot);
    return card;
  };
  const cardBack = (a) => {
    const card = el('span', 'crd crd--back');
    const head = el('span', 'crd__head');
    head.append(el('span', '', 'Tracks'), el('span', '', total(a) ? clock(total(a)) : ''));
    const rows = el('span', 'crd__rows');
    a.tracks.forEach((t, i) => {
      const row = el('span', 'crd__row');
      row.append(el('i', '', String(i + 1).padStart(2, '0')), el('span', '', t[0]), el('i', '', t[1] ? clock(t[1]) : ''));
      rows.append(row);
    });
    const foot = el('span', 'crd__foot');
    foot.append(el('span', '', `${a.title} / ${a.artist}`));
    card.append(head, rows, foot);
    return card;
  };
  const chevron = (d) => `<svg viewBox="0 0 8 13" aria-hidden="true"><path d="${d}"/></svg>`;
  // the signs on the 3.5 inch screens, from assets/icons/icons.py
  const SIGNS = {
    previous: '<path d="M37 13L20.5 24L37 35z" fill="currentColor" stroke-width="3"/><path d="M11.5 12v24" stroke-width="4"/>',
    play: '<path d="M17 12L37 24L17 36z" fill="currentColor" stroke-width="3"/>',
    pause: '<path d="M17 13v22M31 13v22" stroke-width="7"/>',
    next: '<path d="M11 13L27.5 24L11 35z" fill="currentColor" stroke-width="3"/><path d="M36.5 12v24" stroke-width="4"/>',
    volume: '<path d="M7 19v10h7l10 8V11l-10 8z"/><path d="M31.5 18.5a8 8 0 0 1 0 11M37 13a16 16 0 0 1 0 22"/>',
  };
  const sign = (drawing) => `<svg viewBox="0 0 48 48" aria-hidden="true">${drawing}</svg>`;
  // what the device shows while it plays; with `keys`, the three keys are real buttons
  const screen = (kind, keys) => {
    const large = kind === '35';                        // the 3.5 inch versions have another layout and signs for keys
    const box = el('span', `scr scr--${kind}`);
    const art = el('span', 'scr__cover');
    const bar = el('span', 'scr__bar');
    bar.append(el('i'));
    const title = el('span', 'scr__title'), artist = el('span', 'scr__artist'), album = el('span', 'scr__album');
    const row = el('span', 'scr__keys');
    const key = (name, label, html) => {
      const k = el(keys ? 'button' : 'span', 'scr__key');
      if (keys) { k.type = 'button'; k.dataset.key = name; k.setAttribute('aria-label', label); }
      k.innerHTML = html;
      row.append(k);
      return k;
    };
    key('previous', 'Previous song', large ? sign(SIGNS.previous) : chevron('M6.5 1.5 1.5 6.5l5 5'));
    const toggle = key('toggle', 'Pause', large ? sign(SIGNS.pause) : 'PAUSE');
    key('next', 'Next song', large ? sign(SIGNS.next) : chevron('M1.5 1.5l5 5-5 5'));
    if (!keys) row.setAttribute('aria-hidden', 'true');
    const words = el('span', 'scr__words'), by = el('span', 'scr__by');
    const loud = el('span', 'scr__volume'), number = el('span');
    if (large) {
      words.append(title, by);
      loud.innerHTML = sign(SIGNS.volume);
      loud.append(number);
    }
    const parts = large ? [art, bar, words, loud] : [art, bar, title, artist, album];
    for (const part of parts) part.setAttribute('aria-hidden', 'true');
    box.append(...parts, row);
    let shown = null, at = '38%';
    box.volume = (v) => {                               // while the knob is turned: the volume instead of the words
      box.classList.toggle('scr--volume', v != null);
      number.textContent = v == null ? '' : v;
      bar.style.setProperty('--at', v == null ? at : `${v}%`);
    };
    box.show = (a, track = 0, playing = true) => {
      if (shown !== a) { art.replaceChildren(...cover(a, 600, '').childNodes); shown = a; }
      title.textContent = a.tracks[track][0];
      artist.textContent = a.artist;
      album.textContent = a.title;
      by.textContent = `${a.artist}\u2002\u00b7\u2002${a.title}`;
      if (large) words.classList.toggle('scr__words--two', title.offsetHeight > title.offsetWidth * 0.12);     // more than one line
      at = ['38%', '12%', '64%'][track % 3];
      box.volume(null);
      if (large) toggle.innerHTML = sign(playing ? SIGNS.pause : SIGNS.play);
      else toggle.textContent = playing ? 'PAUSE' : 'PLAY';
      if (keys) toggle.setAttribute('aria-label', playing ? 'Pause' : 'Play');
    };
    return box;
  };

  // ---- A device picture with an album on it. `shot.screen(album, track, playing)` and `shot.card(album)`
  //      put things there; with nothing given, that place goes back to what the picture shows.
  const fit = new ResizeObserver((entries) => { for (const e of entries) e.target.style.setProperty('--k', e.contentRect.width / 1000); });
  const mount = (host, { keys = false } = {}) => {
    const plane = el('span', 'shot__plane');
    const scrLayer = el('span', 'shot__layer shot__layer--screen');
    const crdLayer = el(keys ? 'button' : 'span', 'shot__layer shot__layer--card');
    if (keys) { crdLayer.type = 'button'; crdLayer.classList.add('device__card'); crdLayer.setAttribute('aria-describedby', 'hint-ledge'); crdLayer.tabIndex = -1; }
    else plane.setAttribute('aria-hidden', 'true');
    const knob = el('span', 'shot__knob');
    plane.append(knob, scrLayer, crdLayer);
    host.append(plane);
    fit.observe(host);
    let scr = null, geo = null;
    const place = (name) => {
      const g = shots[name];
      if (!g) return;
      geo = g;
      host.dataset.shot = name;
      plane.style.height = `${1000 * g.ratio[1] / g.ratio[0]}px`;
      for (const [layer, part] of [[scrLayer, g.screen], [crdLayer, g.card]]) {
        layer.style.width = `${part.size[0]}px`;
        layer.style.height = `${part.size[1]}px`;
        layer.style.transform = part.matrix;
        layer.style.clipPath = part.cut.some(Boolean) ? `inset(${part.cut.map((v) => `${v}px`).join(' ')})` : '';
      }
      if (g.knob) {
        [knob.style.left, knob.style.top] = g.knob.at.map((v) => `${v}px`);
        [knob.style.width, knob.style.height] = g.knob.size.map((v) => `${v}px`);
        if (!still) {
          knob.style.backgroundImage = `url(img/${name}-knob.webp)`;
          knob.style.backgroundImage = `image-set(url(img/${name}-knob.avif) type("image/avif"), url(img/${name}-knob.webp) type("image/webp"))`;
        }
      }
      if (!scr || !scr.classList.contains(`scr--${g.kind}`)) { scr = screen(g.kind, keys); scrLayer.replaceChildren(scr); }
    };
    place(host.dataset.shot);

    // The card is put down and lifted along a path worked out from the picture's own camera: it comes in from
    // above and in front, meets the plate a little over the ledge and drops in. Lifting is the same, backwards.
    const travel = (lifting) => {
      const way = geo.card.way;
      if (still || !way || !crdLayer.animate) return Promise.resolve();
      const frames = way.map((f, i) => ({ transform: f.m, clipPath: `inset(0px 0px ${f.cut}px 0px)`, opacity: Math.min(1, i / 3) }));
      const run = crdLayer.animate(lifting ? frames.reverse() : frames, { duration: lifting ? 620 : 1250, easing: 'linear', fill: 'both' });
      return run.finished.then(() => run.cancel(), () => {});
    };
    let onLedge = null, wanted = null, settling = null;
    const settle = async () => {
      while (onLedge !== wanted) {                      // the last card asked for wins, whatever was asked on the way
        if (onLedge) {
          await travel(true);
          crdLayer.classList.remove('is-on');
          onLedge = null;
          if (wanted) await wait(still ? 0 : 260);
          continue;
        }
        const a = wanted;
        const face = cardFront(a);
        await arrived(face);
        if (wanted !== a) continue;
        crdLayer.replaceChildren(face);
        crdLayer.classList.add('is-on');
        await travel(false);
        onLedge = a;
      }
      if (keys) crdLayer.tabIndex = onLedge ? 0 : -1;
    };
    return {
      host, place,
      cardButton: crdLayer,
      async screen(a, track, playing) {
        if (!a) { scrLayer.classList.remove('is-on'); return; }
        scr.show(a, track, playing);
        await arrived(scr);
        scrLayer.classList.add('is-on');
      },
      // turns the knob: the screen counts from one volume to the other and shows it a little longer, as the device does
      async volume(from, to) {
        knob.classList.toggle('is-back', to < from);
        knob.classList.add('is-turning');
        for (let v = from; ; v += Math.sign(to - from)) {
          scr.volume(v);
          await wait(150);
          if (v === to) break;
        }
        knob.classList.remove('is-turning');
        await wait(1500);
        scr.volume(null);
      },
      // puts this album's card on the ledge (lifting the one that is there), or with nothing given, lifts it.
      // The promise is kept when the ledge holds what was last asked for.
      card(a) {
        wanted = a || null;
        if (keys) crdLayer.tabIndex = -1;
        if (!settling) settling = settle().finally(() => { settling = null; });
        return settling;
      },
    };
  };

  // ---- Hero: the albums take turns. A card is lifted (the music goes on), the next one is put down, the screen follows.
  const heroHost = $('.hero__shot');
  if (heroHost) {
    const hero = mount(heroHost);
    const tall = matchMedia('(max-aspect-ratio: 1/1)');
    const frame = () => hero.place(tall.matches ? 'hero-tall' : 'hero');
    tall.addEventListener('change', frame);
    frame();
    let at = 0, timer = 0, visible = true, busy = false, volume = 28;
    const show = async (i) => {
      busy = true;
      const a = albums[i];
      await hero.card(null);                            // the card that is there is lifted; the music goes on
      await hero.card(a);
      if (!still) await wait(220);                      // the device reads the card, then the screen changes
      await hero.screen(a, 0, true);
      if (!still) {                                     // then somebody turns the knob: up for one album, down for the next
        await wait(1900);
        const to = volume < 32 ? volume + 8 : volume - 8;
        await hero.volume(volume, to);
        volume = to;
      }
      at = i;
      busy = false;
    };
    const run = () => {
      clearInterval(timer);
      if (!still && visible && !document.hidden && albums.length > 1) timer = setInterval(() => { if (!busy) show((at + 1) % albums.length); }, 5000);
    };
    const picture = $('img', heroHost);
    (picture.decode ? picture.decode().catch(() => {}) : Promise.resolve()).then(() => wait(still ? 0 : 500)).then(() => show(0)).then(run);
    new IntersectionObserver(([e]) => { visible = e.isIntersecting; run(); }).observe(heroHost);
    document.addEventListener('visibilitychange', run);
  }

  // ---- The other pictures each show one album, from the moment they come near the window
  const later = new IntersectionObserver((entries) => {
    for (const e of entries) {
      if (!e.isIntersecting) continue;
      later.unobserve(e.target);
      const shot = mount(e.target);
      const a = albums[Number(e.target.dataset.album) % albums.length];
      shot.card(a);
      shot.screen(a, 0, true);
    }
  }, { rootMargin: '300px' });
  for (const host of $$('.shot[data-album]')) later.observe(host);

  // ---- The cards band: a front, its back, and two more fronts
  const row = $('#cards-row');
  if (row) {
    const pair = albums[1 % albums.length];
    row.append(cardFront(pair), cardBack(pair), cardFront(albums[0]), cardFront(albums[2 % albums.length]));
    const note = $('#covers-note');
    if (note && albums.some((a) => a.cover)) {
      note.append('Shown on this page: ');
      albums.forEach((a, i) => {
        const name = `${a.title}, ${a.artist}`;
        if (a.url) { const link = el('a', '', name); link.href = a.url; link.rel = 'noopener'; note.append(link); } else note.append(name);
        note.append(i < albums.length - 1 ? '; ' : '. ');
      });
      note.append('Covers come from Apple Music.');
      note.hidden = false;
    }
  }

  // ---- Demo: a card from the deck goes onto the device; the keys on its screen work
  const deviceHost = $('#device');
  const deck = $('#deck');
  if (deviceHost && deck) {
    const device = mount(deviceHost, { keys: true });
    const status = $('#demo-status');
    const cards = albums.map((a) => {
      const item = el('li');
      const button = el('button', 'deck__card');
      button.type = 'button';
      button.setAttribute('aria-pressed', 'false');
      button.setAttribute('aria-describedby', 'hint-deck');      // its name is what the card says
      button.append(cardFront(a, 200));
      item.append(button);
      deck.append(item);
      return button;
    });
    const hint = $('#deck-hint');
    let album = -1, track = 0, playing = false, ledge = -1;
    const say = () => {
      cards.forEach((b, i) => b.setAttribute('aria-pressed', String(i === ledge)));
      status.className = 'fox-status ' + (album < 0 ? 'fox-status--off' : playing ? 'fox-status--ok' : 'fox-status--muted');
      status.textContent = album < 0 ? 'Ready' : `${playing ? 'Playing' : 'Paused'}: ${albums[album].tracks[track][0]}, ${albums[album].artist}`;
    };
    const picked = () => {                              // the deck stops asking once a card has been picked
      if (!deck.classList.contains('deck--waiting')) return;
      deck.classList.remove('deck--waiting');
      if (hint) hint.textContent = 'Now try the keys on the screen, or another card.';
    };
    const tap = async (i) => {
      picked();
      ledge = i;
      say();
      await device.card(albums[i]);
      if (ledge !== i) return;                          // lifted or swapped on the way down
      album = i; track = 0; playing = true;             // the card is read when it lands
      device.screen(albums[i], track, playing);
      say();
    };
    const lift = () => { ledge = -1; say(); return device.card(null); };        // the music goes on, as on the device
    cards.forEach((b, i) => b.addEventListener('click', () => { ledge === i ? lift() : tap(i); }));
    device.cardButton.addEventListener('click', () => { const i = ledge; lift(); if (i >= 0) cards[i].focus({ preventScroll: true }); });
    deviceHost.addEventListener('click', (e) => {
      const key = e.target.closest('[data-key]');
      if (!key || album < 0) return;
      const n = albums[album].tracks.length;
      if (key.dataset.key === 'toggle') playing = !playing;
      else { track = (track + (key.dataset.key === 'next' ? 1 : n - 1)) % n; playing = true; }
      device.screen(albums[album], track, playing);
      say();
    });
    deck.classList.add('deck--waiting');
    say();
  }
})();
