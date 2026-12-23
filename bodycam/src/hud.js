// The little that is drawn over the picture during a match.
const $ = (id) => document.getElementById(id), el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
let cardT = 0;

export function bar({ score, size, up, time, round, hot, note }) {
  const m = $('match'); m.hidden = false; for (const t of ['blue', 'red']) { const s = m.querySelector('.' + t), p = s.querySelector('.pips'); s.querySelector('b').textContent = score[t]; if (p.children.length !== size) p.replaceChildren(...Array.from({ length: size }, () => el('i'))); [...p.children].forEach((x, i) => x.classList.toggle('out', i >= up[t])); s.setAttribute('aria-label', `${t} ${score[t]}, ${up[t]} standing`); }
  m.querySelector('time').textContent = time || ' '; m.querySelector('small').textContent = `${round}, ${note.toLowerCase()}`; m.classList.toggle('hot', !!hot);
}
/** Who put whom down this round. */
export function feed(by, x, head) {
  const li = el('li'); if (by && by !== x) li.append(el('span', by.team, by.name), el('em', head ? 'head' : '', head ? 'headshot' : 'shot')); else li.append(el('em', '', by ? 'own shot' : 'blast')); li.append(el('span', x.team, x.name)); const f = $('feed'); f.append(li); while (f.children.length > 5) f.firstChild.remove();
}
export const clearFeed = () => $('feed').replaceChildren();
export function card(kicker, title, text, secs, tone = '') { const c = $('card'); clearTimeout(cardT); c.className = tone; c.hidden = false; c.querySelector('.k').textContent = kicker; c.querySelector('h2').textContent = title; c.querySelector('.d').textContent = text; c.style.animation = 'none'; void c.offsetWidth; c.style.animation = ''; cardT = setTimeout(() => { c.hidden = true; }, secs * 1000); }
export function progress(label, k) { const e = $('work'); if (!label) { e.hidden = true; return; } e.hidden = false; if (e.firstChild.textContent !== label) e.firstChild.textContent = label; e.lastElementChild.hidden = !(k > 0); e.lastElementChild.firstChild.style.width = Math.min(100, k * 100) + '%'; }
export function tag(name, x, y) { const e = $('tag'); if (!name || x < 0 || x > 1 || y < 0) { e.hidden = true; return; } e.hidden = false; if (e.textContent !== name) e.textContent = name; e.style.transform = `translate(-50%,-100%) translate(${(x * innerWidth).toFixed(1)}px,${(y * innerHeight).toFixed(1)}px)`; }
export function watching(name, key) { const e = $('spec'); const was = e.hidden ? '' : e.textContent; e.hidden = !name && !key; if (!name && key) { if (e.textContent !== key) e.textContent = key; } else if (name) { e.replaceChildren(el('b', '', name), document.createTextNode(` is still up${key ? `. ${key} for the next camera` : ''}`)); } if (!e.hidden && e.textContent !== was) { e.style.animation = 'none'; void e.offsetWidth; e.style.animation = ''; } document.body.classList.toggle('dead', !!name); }
export function table(match) {
  const out = []; for (const t of ['blue', 'red']) { const rows = [...match.stats.values()].filter((s) => s.team === t).sort((a, b) => b.k - a.k || a.d - b.d), tb = el('table', t), h = el('tr'); h.append(el('th', '', t === 'blue' ? 'Blue tape' : 'Red tape'), ...['Kills', 'Headshots', 'Deaths', ...(match.kind === 'bomb' ? ['Bomb'] : [])].map((x) => el('th', 'n', x))); const head = el('thead'); head.append(h); const body = el('tbody'); for (const s of rows) { const r = el('tr', s.name === 'You' ? 'me' : ''); r.append(el('td', '', s.name), ...[s.k, s.hs, s.d, ...(match.kind === 'bomb' ? [s.o] : [])].map((v) => el('td', 'n', v))); body.append(r); } tb.append(head, body); out.push(tb); } return out;
}
export function board(show, match) { const b = $('board'); if (b.hidden === !show) return; b.hidden = !show; if (show) { b.querySelector('p').textContent = `${match.score.blue} to ${match.score.red}, first to ${match.target}`; b.querySelector('div').replaceChildren(...table(match)); } }
export function clear() { for (const id of ['match', 'card', 'spec', 'tag', 'board', 'work']) $(id).hidden = true; $('feed').replaceChildren(); document.body.classList.remove('dead'); }
