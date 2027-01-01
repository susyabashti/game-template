// The page where things are approved: cards, answers that are saved, and the large 3D view, which loads when it is first needed.

const $ = (id) => document.getElementById(id);
const el = (tag, props = {}, ...kids) => {
  const n = Object.assign(document.createElement(tag), props);
  for (const [k, v] of Object.entries(props)) if (k.includes('-')) n.setAttribute(k, v);
  n.append(...kids.filter((k) => k != null));
  return n;
};
const icon = (path) => { const n = el('span', { className: 'round' }); n.innerHTML = `<svg viewBox="0 0 24 24"><path d="${path}"/></svg>`; return n; };
const roundButton = (path, label, press) => { const b = el('button', { className: 'round', type: 'button', 'aria-label': label, onclick: press }); b.innerHTML = `<svg viewBox="0 0 24 24"><path d="${path}"/></svg>`; return b; };

const { cover, groups } = await (await fetch('list.json')).json();
const items = new Map(groups.flatMap((g) => g.items.map((i) => [i.id, i])));

// ------------------------------------------------------------ answers
// One document for each thing, in the collection `reviews`: { status: 'approved' | 'changes' | 'open', note, chosen, at }

const answers = new Map(), drafts = new Map(), unsaved = new Map(), painters = new Set();
let db = null, off = false, writing = false;
const answer = (id) => answers.get(id) ?? { status: 'open', note: '' };
const repaint = () => painters.forEach((f) => f());
const paints = (f) => { painters.add(f); f(); };

function say(text) {
  $('toast').textContent = text;
  $('toast').classList.add('on');
  clearTimeout(say.timer);
  say.timer = setTimeout(() => $('toast').classList.remove('on'), 3200);
}

function save(id, status, note = '', chosen = answer(id).chosen) {
  const value = { status, note: note.slice(0, 4000), at: new Date().toISOString(), ...(chosen ? { chosen } : {}) };
  answers.set(id, value);
  unsaved.set(id, value);
  repaint();
  if (off) say('This view cannot save. Open the page while signed in to Claude.');
  flush();
}

async function flush() {
  if (!db || writing) return;
  writing = true;
  for (const [id, value] of [...unsaved]) {
    try {
      await db.doc(`reviews/${id}`).set(value);
      if (unsaved.get(id) === value) unsaved.delete(id);
    } catch {
      unsaved.delete(id);
      say('That was not saved. Check your connection and press it again.');
    }
  }
  writing = false;
  if (unsaved.size) flush();
}

async function connect() {
  db = await window.claude?.use?.('db').catch(() => null) ?? null;
  off = !db;
  if (!db) return;
  db.collection('reviews').onSnapshot((snap) => {
    for (const d of snap.docs) if (!unsaved.has(d.id)) answers.set(d.id, d.data());
    repaint();
  }, () => say('Your earlier answers could not be loaded. Reload the page to try again.'));
  flush();
}

function reviewBox({ id, name, choose }) {
  const go = el('button', { className: 'btn go', type: 'button' });
  const ask = el('button', { className: 'btn ask', type: 'button', textContent: 'Ask for changes' });
  const said = el('p', { className: 'said' }), box = el('div', { className: 'review' }, go, ask, said);
  let note = null;
  go.onclick = () => {
    const on = answer(id).status !== 'approved';
    drafts.delete(id);
    save(id, on ? 'approved' : 'open');
    if (on) say(`${name}: approved`);
  };
  ask.onclick = () => {
    if (drafts.has(id)) drafts.delete(id); else drafts.set(id, answer(id).note ?? '');
    repaint();
    note?.querySelector('textarea').focus();
  };
  paints(() => {
    const a = answer(id);
    go.hidden = Boolean(choose);   // The answer is one of the pictures.
    go.textContent = a.status === 'approved' ? 'Approved' : 'Approve';
    go.setAttribute('aria-pressed', a.status === 'approved');
    ask.setAttribute('aria-pressed', a.status === 'changes');
    ask.setAttribute('aria-expanded', drafts.has(id));
    said.hidden = a.status !== 'changes' || drafts.has(id);
    said.textContent = `To change: ${a.note}`;
    if (drafts.has(id) && !note) {
      const text = el('textarea', { value: drafts.get(id), placeholder: 'What should be different?', 'aria-label': `What should be different about ${name}?`, oninput: () => drafts.set(id, text.value) });
      note = el('div', { className: 'note' }, text, el('button', { className: 'btn go', type: 'button', textContent: 'Save what should change', onclick: () => {
        const words = text.value.trim();
        drafts.delete(id);
        save(id, words ? 'changes' : 'open', words);
        if (words) say('Saved');
      } }));
      box.append(note);
    } else if (!drafts.has(id) && note) { note.remove(); note = null; }
  });
  return box;
}

// ------------------------------------------------------------ the cards

const shows = {
  pictures(item) {
    const strip = el('div', { className: 'strip', tabIndex: 0, 'aria-label': `Pictures of ${item.name}` }, ...item.pictures.map((p) => {
      const pick = item.choose && el('button', { className: 'btn go', type: 'button', onclick: () => { save(item.id, 'approved', '', p.name); say(`Chosen: ${p.name}`); } });
      if (pick) paints(() => {
        const on = answer(item.id).chosen === p.name;
        pick.textContent = on ? 'Your choice' : 'Choose this one';
        pick.setAttribute('aria-pressed', on);
      });
      const img = el('img', { src: p.file, alt: p.name, loading: 'lazy', onclick: () => { $('large').querySelector('img').src = p.file; $('large').showModal(); } });
      return el('figure', {}, img, el('figcaption', {}, el('span', { textContent: p.name }), pick || null));
    }));
    if (item.pictures.length < 2) return strip;
    const at = () => Math.round(strip.scrollLeft / strip.clientWidth);
    const to = (d) => strip.scrollTo({ left: (at() + d) * strip.clientWidth, behavior: 'smooth' });
    const back = roundButton('M15 5l-7 7 7 7', 'Previous picture', () => to(-1)), on = roundButton('M9 5l7 7-7 7', 'Next picture', () => to(1));
    const edge = () => { back.disabled = at() === 0; on.disabled = at() === item.pictures.length - 1; };
    strip.addEventListener('scroll', edge, { passive: true });
    strip.addEventListener('keydown', (e) => { const d = { ArrowLeft: -1, ArrowRight: 1 }[e.key]; if (d) { e.preventDefault(); to(d); } });
    edge();
    return el('div', {}, strip, el('div', { className: 'turn' }, back, on));
  },
  film: (item) => el('video', { src: item.film, controls: true, playsInline: true, preload: 'metadata', loop: true }),
  sound: (item) => el('ul', { className: 'sounds' }, ...item.sounds.map(({ name, file }) => {
    const sound = new Audio();
    sound.preload = 'none';
    sound.src = file;
    const b = el('button', { type: 'button' }, icon('M8 5v14l11-7z'), el('span', { textContent: name }), el('span'));
    const clock = () => {
      b.lastChild.textContent = sound.duration ? `${Math.floor(sound.duration / 60)}:${String(Math.round(sound.duration % 60)).padStart(2, '0')}` : '';
      b.style.setProperty('--at', sound.paused ? '0%' : `${(100 * sound.currentTime) / (sound.duration || 1)}%`);
      b.querySelector('path').setAttribute('d', sound.paused ? 'M8 5v14l11-7z' : 'M7 5h4v14H7zM14 5h4v14h-4z');
    };
    for (const t of ['timeupdate', 'pause', 'play', 'loadedmetadata', 'ended']) sound.addEventListener(t, clock);
    b.onclick = () => {
      if (!sound.paused) return sound.pause();
      if (shows.playing && shows.playing !== sound) shows.playing.pause();
      shows.playing = sound;
      sound.currentTime = 0;
      sound.play().catch(() => say('This sound could not be played.'));
    };
    return el('li', {}, b);
  })),
  model: (item) => opener(item, 'Turn it around'),
  map: (item) => opener(item, 'Walk around in it'),
};

// A picture that opens the 3D view. A model without one is drawn here, when it comes into sight.
function opener(item, what) {
  const face = item.cover ? el('img', { src: item.cover, alt: item.name, loading: 'lazy' }) : el('canvas', { width: 800, height: 600 });
  if (!item.cover) {
    const near = new IntersectionObserver(async ([e]) => {
      if (!e.isIntersecting) return;
      near.disconnect();
      (await viewer()).portrait(item, face).catch(console.error);
    }, { rootMargin: '300px' });
    near.observe(face);
  }
  return el('button', { className: 'open', type: 'button', 'aria-label': `${what}: ${item.name}`, onclick: () => open(item) }, face, el('b', { textContent: what }));
}

const card = (item) => el('article', { className: `card${item.wide ? ' wide' : ''}`, id: item.id }, el('div', { className: 'show' }, shows[item.kind](item)),
  el('div', { className: 'words' }, el('h3', { textContent: item.name }), item.facts?.length ? el('p', { className: 'facts' }, ...item.facts.map((f) => el('span', { textContent: f }))) : null,
    item.note ? el('p', { textContent: item.note }) : null, reviewBox(item)));

// ------------------------------------------------------------ the 3D view

let lib = null;
const viewer = () => (lib ??= import('./viewer.js').then((m) => new m.Viewer($('v-canvas'), { tip: (t) => { $('v-tip').textContent = t; }, stick: $('v-stick') })));

function chips(title, options, press, chosen = 0) {
  const row = el('div', { className: 'chips', role: 'group', 'aria-label': title }, ...options.map((name, i) => el('button', { type: 'button', textContent: name, 'aria-pressed': String(i === chosen), onclick: () => {
    [...row.children].forEach((b, k) => b.setAttribute('aria-pressed', k === i));
    press(i);
  } })));
  return [el('h3', { textContent: title }), row];
}

async function open(item) {
  $('v-name').textContent = item.name;
  $('v-note').textContent = item.note ?? '';
  $('v-choices').replaceChildren();
  $('v-review').replaceChildren(reviewBox(item));
  $('v-load').textContent = 'Loading…';
  $('v-tip').textContent = '';
  $('viewer').showModal();
  try {
    const v = await viewer(), choices = await v.show(item);
    if (!$('viewer').open) return;
    $('v-choices').replaceChildren(...choices.flatMap((c) => chips(c.title, c.options, c.press, c.chosen)));
    $('v-load').textContent = '';
    $('v-canvas').focus({ preventScroll: true });
  } catch (e) {
    console.error(e);
    $('v-load').textContent = '3D could not start in this browser. The pictures on the page show the same thing.';
  }
}
$('v-close').onclick = () => $('viewer').close();
$('viewer').onclose = async () => { (await viewer()).stop(); };
for (const b of [$('large'), $('large').querySelector('button')]) b.onclick = () => $('large').close();

// ------------------------------------------------------------ start

function start(kept) {
  for (const [id, text] of kept?.drafts ?? []) drafts.set(id, text);   // A new version of the page keeps half-written notes.
  if (cover) { $('cover').src = cover; $('cover').hidden = false; }
  $('main').replaceChildren(...groups.map((g) => el('section', {}, el('div', { className: 'wrap' }, el('h2', { textContent: g.name }), g.about ? el('p', { className: 'lead', textContent: g.about }) : null,
    el('div', { className: 'grid' }, ...g.items.map(card))))));
  $('all').onclick = () => {
    const left = [...items.values()].filter((i) => answer(i.id).status !== 'approved'), choices = left.filter((i) => i.choose);
    for (const i of left) if (!i.choose) { drafts.delete(i.id); save(i.id, 'approved'); }
    say(choices.length ? `Approved. Still to choose: ${choices.map((i) => i.name).join(', ')}` : 'Everything approved');
  };
  paints(() => {
    const of = (s) => [...items.keys()].filter((id) => answer(id).status === s).length, yes = of('approved'), no = of('changes');
    $('count').textContent = yes === items.size ? 'Everything is approved' : `${yes} of ${items.size} approved${no ? `, ${no} to change` : ''}`;
    const [a, b] = document.querySelectorAll('.bar i');
    a.style.width = `${(100 * yes) / items.size}%`;
    b.style.width = `${(100 * no) / items.size}%`;
    $('all').hidden = yes === items.size;
  });
  connect();
}
const hot = window.claude?.hot;
hot?.snapshot?.(() => ({ drafts: [...drafts] }));
if (hot?.ready) hot.ready(start); else start(hot?.data);
