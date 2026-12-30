// UI kit in the style of Pack Mule (rawmedium.org): the building blocks of the user interface, without any product logic.
// One global object, window.UI. Plain browser JavaScript, no libraries, no build step needed for development.
// The parts (each described in UI-PATTERNS.md):
//   $ / esc / pad                      small helpers
//   theme                              light / dark with the moon button (#bTheme); the page starts dark
//   tooltips                           every [title] shows in the styled popup (.tip) after 1.2 s
//   msg / renderStatus hook            the short message on the right of the status line
//   ask / tell / CANCEL                the one dialog (#dlg / #dlgBox): title, text, buttons, Esc and Enter
//   Session                            undo / redo of whole states (each change is one step)
//   clickSelect / isDouble             click, Shift+click and Ctrl/Cmd+click selection, double click on a row
//   frameSelect                        the selection frame (drag from between the rows, or Shift+drag)
//   saveFile / openFile                save and open files: File System Access where the browser has it, else download / file input
//   fileDrop                           drop files from the computer onto a column, with the dashed overlay (.dropov)
//   tour                               the guided tour: glowing frames around groups of controls, one window with steps
//   about                              the About window (product, quick start, links, license, disclaimer)
'use strict';
(function () {
  const UI = {};
  const $ = (s, el) => (el || document).querySelector(s);
  const esc = (s) => String(s == null ? '' : s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
  const pad = (n, w) => String(n).padStart(w || 3, '0');
  Object.assign(UI, { $, esc, pad });

  // ---------- light / dark ----------
  // The moon button switches. The page starts in dark mode; ?light in the address starts it light (for tests and screenshots).
  const MOON = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round" aria-hidden="true"><path d="M20.2 14.6A8.5 8.5 0 0 1 9.4 3.8a8.5 8.5 0 1 0 10.8 10.8z"/></svg>';
  let theme = /[?&]light\b/.test(location.search) ? 'light' : 'dark';
  UI.isDark = () => theme === 'dark';
  UI.applyTheme = function () {
    document.documentElement.setAttribute('data-theme', theme);
    const b = $('#bTheme'); if (!b) return;
    b.innerHTML = MOON; b.setAttribute('aria-pressed', String(UI.isDark()));
    b.title = UI.isDark() ? 'Dark mode is on (click for light mode)' : 'Dark mode is off (click for dark mode)';
  };
  UI.initTheme = function () { UI.applyTheme(); const b = $('#bTheme'); if (b) b.onclick = () => { theme = UI.isDark() ? 'light' : 'dark'; UI.applyTheme(); }; };

  // ---------- tooltips ----------
  // Every element with a title shows it in the styled popup after 1.2 s (the browser's own grey tooltip never appears).
  // Text rules: a line "**text" is bold, a line "---" is a separator, a line "left<TAB>right" is a header with the right part at
  // the right edge. Hidden at the next pointer press, key, wheel or scroll, and while something is dragged.
  UI.initTooltips = function (o) {
    const delay = (o && o.delay) || 1200;
    const tip = document.createElement('div'); tip.className = 'tip'; tip.id = 'tip'; tip.setAttribute('role', 'tooltip'); tip.hidden = true; document.body.appendChild(tip);
    let cur = null, timer = 0, mo = null, anc = [], dragging = false;
    const text = (el) => el.getAttribute('data-tip') || '';
    const grab = (el) => { const t = el.getAttribute('title'); if (t != null) { el.setAttribute('data-tip', t); el.removeAttribute('title'); } };
    const unpark = (e) => { if (e && e.isConnected && e.getAttribute('title') == null && e.hasAttribute('data-tip')) { e.setAttribute('title', e.getAttribute('data-tip')); e.removeAttribute('data-tip'); } };
    const place = () => { if (!cur) return; const r = cur.getBoundingClientRect(), w = tip.offsetWidth, h = tip.offsetHeight, m = 8;
      const x = Math.min(Math.max(m, r.left + r.width / 2 - w / 2), innerWidth - w - m); let y = r.bottom + 8; if (y + h > innerHeight - m) y = r.top - h - 8;
      tip.style.left = x + 'px'; tip.style.top = Math.max(m, y) + 'px'; };
    const fill = (t) => { tip.textContent = ''; const L = t.split('\n');
      L.forEach((l, i) => {
        if (l === '---') { tip.appendChild(document.createElement('hr')); return; }
        if (l.includes('\t')) { const d = document.createElement('div'), a = document.createElement('span'), b = document.createElement('span'); d.className = 'tiph'; const k = l.lastIndexOf('\t'); a.textContent = l.slice(0, k); b.textContent = l.slice(k + 1); d.append(a, b); tip.appendChild(d); return; }
        if (i && L[i - 1] !== '---' && !L[i - 1].includes('\t')) tip.appendChild(document.createElement('br'));
        if (l.startsWith('**')) { const b = document.createElement('b'); b.textContent = l.slice(2); tip.appendChild(b); } else tip.appendChild(document.createTextNode(l)); }); };
    const show = () => { if (!cur || !text(cur)) return; fill(text(cur)); tip.hidden = false; place(); requestAnimationFrame(() => tip.classList.add('on')); };
    const hide = () => { clearTimeout(timer); tip.classList.remove('on'); tip.hidden = true; if (mo) { mo.disconnect(); mo = null; } unpark(cur); anc.forEach(unpark); anc = []; cur = null; };
    document.addEventListener('pointerover', (e) => {
      if (e.pointerType === 'touch' || dragging) return;
      const el = e.target.closest && e.target.closest('[title],[data-tip]'); if (el === cur) return; hide(); if (!el) return;
      cur = el; grab(el); for (let a = el.parentElement; a; a = a.parentElement) if (a.hasAttribute('title')) { grab(a); anc.push(a); }
      mo = new MutationObserver(() => { grab(el); if (!tip.hidden) { fill(text(el)); place(); } }); mo.observe(el, { attributes: true, attributeFilter: ['title'] });
      timer = setTimeout(show, delay);
    });
    document.addEventListener('pointerout', (e) => { if (cur && !(e.relatedTarget && cur.contains(e.relatedTarget))) hide(); });
    ['pointerdown', 'keydown', 'wheel', 'scroll'].forEach((ev) => document.addEventListener(ev, () => { if (cur) { clearTimeout(timer); tip.classList.remove('on'); tip.hidden = true; } }, true));
    document.addEventListener('dragstart', () => { dragging = true; hide(); }, true);
    ['dragend', 'drop'].forEach((ev) => document.addEventListener(ev, () => { dragging = false; }, true));
  };

  // ---------- messages ----------
  // msg(text, err): the short message on the right of the status line; it goes after 8 s (12 s for warnings and errors).
  // err: false = normal (gold), 'warn' = orange, true = red (only for real failures). The page draws it in its status line:
  // UI.onStatus = () => render the status; UI.msgText / UI.msgErr hold the message.
  UI.msgText = ''; UI.msgErr = false; UI.onStatus = null; let msgT = 0;
  UI.msg = function (text, err) {
    UI.msgText = text || ''; UI.msgErr = err === 'warn' ? 'warn' : !!err; clearTimeout(msgT);
    if (text) msgT = setTimeout(() => { UI.msgText = ''; if (UI.onStatus) UI.onStatus(); }, err ? 12000 : 8000);
    if (UI.onStatus) UI.onStatus();
  };
  UI.msgHTML = () => UI.msgText ? `<span class="msg${UI.msgErr === 'warn' ? ' warn' : UI.msgErr ? ' err' : ''}" title="${esc(UI.msgText)}">${esc(UI.msgText)}</span>` : '';

  // ---------- the dialog ----------
  // ask({title, q, info, body, buttons:[{label, value, primary, danger, warn, disabled, title}], wide, cls, focus, read}) -> Promise
  // q: the question (bold-ish line), info: a grey note, body: own HTML. Esc and Cancel give null. Enter presses the primary button
  // (not in a textarea). read(value): read the fields before the dialog closes (only for buttons whose value is not null).
  // tell(title, body, {line, err, buttons}): a message window; while another dialog is open it goes to the status line instead.
  UI.CANCEL = { label: 'Cancel', value: null };
  let dlgDone = null;
  UI.dialogOpen = () => !!dlgDone;
  UI.ask = function (o) {
    return new Promise((res) => {
      const box = $('#dlgBox');
      box.className = 'mbox' + (o.wide ? ' wide' : '') + (o.cls ? ' ' + o.cls : '');
      box.innerHTML = `<h2 class="mtitle" id="dlgT">${esc(o.title)}</h2>${o.q ? `<p class="mq">${esc(o.q)}</p>` : ''}${o.info ? `<p class="note">${esc(o.info)}</p>` : ''}${o.body || ''}
        <div class="actions mact">${o.buttons.map((b, i) => `<button type="button" class="btn${b.primary ? ' primary' : ''}${b.danger ? ' danger' : ''}${b.warn ? ' warn' : ''}" data-i="${i}"${b.disabled ? ' disabled' : ''}${b.title ? ` title="${esc(b.title)}"` : ''}>${esc(b.label)}</button>`).join('')}</div>`;
      dlgDone = (v) => { $('#dlg').hidden = true; dlgDone = null; res(v); };
      box.querySelectorAll('.mact .btn').forEach((b) => b.addEventListener('click', () => { const x = o.buttons[+b.dataset.i]; dlgDone(x.value == null ? null : (o.read ? o.read(x.value) : x.value)); }));
      $('#dlg').hidden = false;
      const f = o.focus ? box.querySelector(o.focus) : box.querySelector('.mact .btn.primary:not([disabled])') || box.querySelector('.mact .btn');
      if (f) { f.focus(); if (f.select) f.select(); }
    });
  };
  UI.tell = function (title, body, o) {
    o = o || {};
    if (dlgDone) { UI.msg(o.line || title, o.err); return Promise.resolve(null); }
    return UI.ask({ title, body, cls: o.err === 'warn' ? 'warnbox' : o.err ? 'err' : '', buttons: o.buttons || [{ label: 'OK', value: true, primary: true }] });
  };
  document.addEventListener('keydown', (e) => {
    if (!dlgDone) return;
    if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); dlgDone(null); return; }
    if (e.key === 'Enter' && e.target.tagName !== 'BUTTON' && e.target.tagName !== 'TEXTAREA') { const p = $('#dlgBox .mact .btn.primary:not([disabled])'); if (p) { e.preventDefault(); p.click(); } }
  }, true);

  // ---------- undo / redo ----------
  // A session keeps the current state and two stacks. States are plain objects that are never changed in place: a change makes
  // a new state (copy, then change the copy) and gives it to apply(). markSaved() / dirty() tell whether there are unsaved changes.
  UI.Session = class {
    constructor(st) { this.st = st; this.undoStack = []; this.redoStack = []; this.saved = st; }
    apply(next) { if (!next || next === this.st) return false; this.undoStack.push(this.st); if (this.undoStack.length > 200) this.undoStack.shift(); this.redoStack = []; this.st = next; return true; }
    undo() { if (!this.undoStack.length) return false; this.redoStack.push(this.st); this.st = this.undoStack.pop(); return true; }
    redo() { if (!this.redoStack.length) return false; this.undoStack.push(this.st); this.st = this.redoStack.pop(); return true; }
    markSaved() { this.saved = this.st; }
    dirty() { return this.st !== this.saved; }
  };
  UI.clone = (o) => JSON.parse(JSON.stringify(o));

  // ---------- selection ----------
  // sel = {side, keys:Set, anchor}: one selection, on one side only. clickSelect(e, sel, side, key, order) changes it in place:
  // click = only this row, Shift+click = the range from the anchor, Ctrl/Cmd+click = add or remove one row.
  UI.newSel = () => ({ side: '', keys: new Set(), anchor: null });
  UI.clickSelect = function (e, sel, side, key, order) {
    if (sel.side !== side) { sel.keys = new Set(); sel.anchor = null; }
    sel.side = side;
    if (e.shiftKey && sel.anchor && order.includes(sel.anchor)) {
      const a = order.indexOf(sel.anchor), b = order.indexOf(key), r = order.slice(Math.min(a, b), Math.max(a, b) + 1);
      if (!(e.metaKey || e.ctrlKey)) sel.keys = new Set();
      r.forEach((k) => sel.keys.add(k));
    } else if (e.metaKey || e.ctrlKey) { if (sel.keys.has(key)) sel.keys.delete(key); else sel.keys.add(key); sel.anchor = key; }
    else { sel.keys = new Set([key]); sel.anchor = key; }
    if (!sel.keys.size) { sel.side = ''; sel.anchor = null; }
  };
  // a double click: the first click redraws the list, so the browser's dblclick may not reach the row; detected here instead
  let lastClick = { k: '', t: 0 };
  UI.isDouble = function (e, k) { const now = Date.now(), d = !e.shiftKey && !e.ctrlKey && !e.metaKey && lastClick.k === k && now - lastClick.t < 450; lastClick = d ? { k: '', t: 0 } : { k, t: now }; return d; };

  // the selection frame: a drag that starts between the rows (or Shift+drag on a row) draws a frame (.selrect) and selects every
  // row it touches. o: {list, rows: () => [row elements], key: row => key, side, onChange(keys, add), base: () => Set}
  UI.frameSelect = function (o) {
    let f = null, eat = false;
    const L = o.list;
    L.addEventListener('mousedown', (e) => {
      if (e.button !== 0 || UI.dialogOpen() || e.target.closest('button, a, input, select, textarea, .pop')) return;
      const row = e.target.closest('.r2'); if (row && !e.shiftKey) return;
      const lr = L.getBoundingClientRect(); if (e.clientX > lr.left + L.clientWidth) return;
      e.preventDefault();
      f = { x: e.clientX - lr.left + L.scrollLeft, y: e.clientY - lr.top + L.scrollTop, cx: e.clientX, cy: e.clientY, add: e.ctrlKey || e.metaKey, on: false, el: null, t: 0 };
    });
    const draw = () => {
      const lr = L.getBoundingClientRect();
      const x2 = Math.max(0, Math.min(L.scrollWidth, f.mx - lr.left + L.scrollLeft)), y2 = Math.max(0, Math.min(L.scrollHeight, f.my - lr.top + L.scrollTop));
      const x1 = Math.min(f.x, x2), y1 = Math.min(f.y, y2), w = Math.abs(x2 - f.x), h = Math.abs(y2 - f.y);
      Object.assign(f.el.style, { left: x1 + 'px', top: y1 + 'px', width: w + 'px', height: h + 'px' });
      const hit = o.rows().filter((r) => r.offsetTop < y1 + h && r.offsetTop + r.offsetHeight > y1).map(o.key);
      o.onChange(hit, f.add);
    };
    document.addEventListener('mousemove', (e) => {
      if (!f) return;
      if (!f.on) { if (Math.abs(e.clientX - f.cx) + Math.abs(e.clientY - f.cy) < 5) return; f.on = true; f.el = document.createElement('div'); f.el.className = 'selrect'; L.appendChild(f.el); }
      f.mx = e.clientX; f.my = e.clientY; draw();
      clearInterval(f.t); const lr = L.getBoundingClientRect(), d = e.clientY < lr.top + 30 ? -14 : e.clientY > lr.bottom - 30 ? 14 : 0;
      if (d) f.t = setInterval(() => { L.scrollTop += d; draw(); }, 30);
    });
    document.addEventListener('mouseup', () => { if (!f) return; const g = f; f = null; clearInterval(g.t); if (!g.on) return; g.el.remove(); eat = true; setTimeout(() => { eat = false; }, 0); if (o.onEnd) o.onEnd(); });
    L.addEventListener('click', (e) => { if (eat) { e.stopImmediatePropagation(); eat = false; } }, true);
  };

  // ---------- saving and opening files ----------
  // saveFile(name, data, {id, description, mime, ext, handle}) -> {ok, handle, name}: the browser's save dialog where it has one
  // (Chrome, Edge: the folder is remembered per id), else a download. A cancelled dialog gives ok:false and the message "Save cancelled."
  UI.saveFile = async function (name, data, o) {
    o = o || {};
    if (window.showSaveFilePicker) {
      try {
        const h = await window.showSaveFilePicker(Object.assign({ suggestedName: name, id: o.id || 'file' }, o.handle ? { startIn: o.handle } : {},
          { types: [{ description: o.description || 'File', accept: { [o.mime || 'application/octet-stream']: [o.ext || ('.' + name.split('.').pop())] } }] }));
        const w = await h.createWritable(); await w.write(data); await w.close(); return { ok: true, handle: h, name: h.name };
      } catch (e) { if (e && e.name === 'AbortError') { UI.msg('Save cancelled.'); return { ok: false }; } }
    }
    try {
      const url = URL.createObjectURL(new Blob([data], { type: o.mime || 'application/octet-stream' })), a = document.createElement('a');
      a.href = url; a.download = name; document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(url), 4000);
      return { ok: true, handle: null, name };
    } catch (e) {
      UI.tell('Saving is not possible', '<p class="sdq">This view does not allow saving files.</p><p class="note">Nothing was saved.</p>', { line: 'Saving is not possible in this view.', err: true });
      return { ok: false };
    }
  };
  // openFile({id, description, mime, ext, input}) -> {file, handle} | null: the browser's open dialog where it has one, else the
  // hidden file input given as `input` (an <input type=file>).
  UI.openFile = async function (o) {
    o = o || {};
    if (window.showOpenFilePicker) {
      try { const [h] = await window.showOpenFilePicker({ id: o.id || 'file', types: [{ description: o.description || 'File', accept: { [o.mime || 'application/octet-stream']: [o.ext] } }] }); return { file: await h.getFile(), handle: h }; }
      catch (e) { if (e && e.name === 'AbortError') return null; }
    }
    return new Promise((res) => { const i = o.input; i.onchange = () => { const f = i.files[0]; i.value = ''; res(f ? { file: f, handle: null } : null); }; i.click(); });
  };

  // ---------- files dropped from the computer ----------
  // fileDrop(column, overlay, onFiles(list of File)): the dashed overlay while files are dragged over the column; files dropped
  // anywhere else are ignored (else the browser would open them and leave the page).
  const hasFiles = (e) => !!(e.dataTransfer && [...e.dataTransfer.types].includes('Files'));
  UI.fileDrop = function (col, ov, onFiles, listEl) {
    let depth = 0;
    const show = (on) => { if (on && listEl) ov.style.top = (listEl.offsetTop + 6) + 'px'; ov.hidden = !on; };
    col.addEventListener('dragenter', (e) => { if (!hasFiles(e)) return; e.preventDefault(); depth++; show(true); });
    col.addEventListener('dragover', (e) => { if (!hasFiles(e)) return; e.preventDefault(); e.dataTransfer.dropEffect = 'copy'; });
    col.addEventListener('dragleave', (e) => { if (!hasFiles(e)) return; if (--depth <= 0) { depth = 0; show(false); } });
    col.addEventListener('drop', (e) => { if (!hasFiles(e)) return; e.preventDefault(); depth = 0; show(false); onFiles([...e.dataTransfer.files]); });
    document.addEventListener('dragover', (e) => { if (hasFiles(e) && !col.contains(e.target)) { e.preventDefault(); e.dataTransfer.dropEffect = 'none'; } });
    document.addEventListener('drop', (e) => { if (hasFiles(e) && !col.contains(e.target)) e.preventDefault(); });
  };

  // ---------- the guided tour ----------
  // tour(steps): steps = [[title, frames, lines]]; frames = list of groups, each a list of selectors that get one glowing frame
  // (a group that wraps onto several lines gets one frame per line); lines = one paragraph per function, <b>…</b> is the name
  // being explained (shown in gold), a line starting with § gets a divider above. UI.tourKey('Ctrl+S') adds a shortcut hint.
  // Keys: → or Enter next, ← previous, Esc closes; it wraps around. The window keeps one place for all steps.
  UI.tourKey = (...k) => ` <span class="tkey">Shortcut: ${k.map((x) => /^[a-z]/.test(x) ? x : `<kbd>${x}</kbd>`).join(' ')}</span>`;
  let TOUR = [], tourI = -1; const tourEls = [];
  function tourRects(sels) {
    const boxes = [];
    for (const q of sels) { const e = $(q); if (!e || e.offsetParent === null) continue; const b = e.getBoundingClientRect(); if (!b.width && !b.height) continue; boxes.push(b); }
    const rows = [];
    for (const b of boxes) { const r = rows.find((r) => b.top < r.y1 - 2 && b.bottom > r.y0 + 2); if (r) { r.x0 = Math.min(r.x0, b.left); r.y0 = Math.min(r.y0, b.top); r.x1 = Math.max(r.x1, b.right); r.y1 = Math.max(r.y1, b.bottom); } else rows.push({ x0: b.left, y0: b.top, x1: b.right, y1: b.bottom }); }
    const p = 5; return rows.map((r) => { const x0 = Math.max(2, r.x0 - p), y0 = Math.max(2, r.y0 - p), x1 = Math.min(innerWidth - 2, r.x1 + p), y1 = Math.min(innerHeight - 2, r.y1 + p); return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 }; });
  }
  function tourSeparate(rs) {   // frames side by side would overlap by their padding: split in the middle, with a gap
    const G = 10;
    for (let i = 0; i < rs.length; i++) for (let j = i + 1; j < rs.length; j++) {
      const a = rs[i], b = rs[j], ox = Math.min(a.x + a.w, b.x + b.w) - Math.max(a.x, b.x), oy = Math.min(a.y + a.h, b.y + b.h) - Math.max(a.y, b.y);
      if (oy > 0 && ox > -G && ox < oy) { const [l, r] = a.x <= b.x ? [a, b] : [b, a], m = (Math.max(a.x, b.x) + Math.min(a.x + a.w, b.x + b.w)) / 2, re = r.x + r.w; l.w = m - G / 2 - l.x; r.x = m + G / 2; r.w = re - r.x; }
      else if (ox > 0 && oy > -G) { const [t, u] = a.y <= b.y ? [a, b] : [b, a], m = (Math.max(a.y, b.y) + Math.min(a.y + a.h, b.y + b.h)) / 2, be = u.y + u.h; t.h = m - G / 2 - t.y; u.y = m + G / 2; u.h = be - u.y; }
    }
    return rs;
  }
  function tourClose() { tourI = -1; tourEls.forEach((e) => e.remove()); tourEls.length = 0; document.removeEventListener('keydown', tourKey, true); removeEventListener('resize', tourDraw); }
  function tourKey(e) {
    if (tourI < 0) return; e.stopPropagation();
    const box = $('.tourbox'), btns = box ? [...box.querySelectorAll('button')] : [];
    if (e.key === 'Tab') { e.preventDefault(); const i = btns.indexOf(document.activeElement), n = btns.length; if (n) btns[((i < 0 ? (e.shiftKey ? 0 : -1) : i) + (e.shiftKey ? -1 : 1) + n) % n].focus(); return; }
    if ((e.key === 'Enter' || e.key === ' ') && btns.includes(document.activeElement) && document.activeElement.id !== 'tNext') return;
    if (e.key === ' ' && !btns.includes(document.activeElement)) { e.preventDefault(); return; }
    if (e.key === 'Escape') { e.preventDefault(); tourClose(); } else if (e.key === 'ArrowRight' || e.key === 'Enter') { e.preventDefault(); tourGo(tourI + 1); } else if (e.key === 'ArrowLeft') { e.preventDefault(); tourGo(tourI - 1); }
  }
  function tourGo(i) { i = (i + TOUR.length) % TOUR.length; tourI = i; tourDraw(); }
  const tourLine = (l) => l[0] === '§' ? `<p class="tsep">${l.slice(1)}</p>` : `<p>${l}</p>`;
  function tourDraw() {
    if (tourI < 0) return; tourEls.forEach((e) => e.remove()); tourEls.length = 0;
    const [name, groups, text] = TOUR[tourI], rects = tourSeparate(groups.flatMap(tourRects));
    const NS = 'http://www.w3.org/2000/svg', svg = document.createElementNS(NS, 'svg'); svg.setAttribute('class', 'tourmask');
    svg.innerHTML = `<defs><mask id="tourHoles"><rect width="100%" height="100%" fill="#fff"/>${rects.map((r) => `<rect x="${r.x}" y="${r.y}" width="${r.w}" height="${r.h}" rx="9" fill="#000"/>`).join('')}</mask></defs><rect width="100%" height="100%" fill="rgba(0,0,0,.5)" mask="url(#tourHoles)"/>`;
    document.body.appendChild(svg); tourEls.push(svg);
    for (const r of rects) { const d = document.createElement('div'); d.className = 'tourhl'; Object.assign(d.style, { left: r.x + 'px', top: r.y + 'px', width: r.w + 'px', height: r.h + 'px' }); document.body.appendChild(d); tourEls.push(d); }
    const box = document.createElement('div'); box.className = 'tourbox'; box.setAttribute('role', 'dialog'); box.setAttribute('aria-modal', 'true'); box.setAttribute('aria-label', 'Tour: ' + name);
    box.innerHTML = `<div class="thead"><div><span class="tstep">Tour · ${tourI + 1} / ${TOUR.length}</span><h2>${name}</h2></div><div class="tnav"><button type="button" class="btn" id="tBack">Previous</button><button type="button" class="btn primary" id="tNext">Next</button></div></div>${text.map(tourLine).join('')}<div class="tbtns"><span class="tdots">${TOUR.map((_, k) => `<i class="${k === tourI ? 'on' : ''}"></i>`).join('')}</span><button type="button" class="btn" id="tClose">Close</button></div>`;
    document.body.appendChild(box); tourEls.push(box);
    if (tourDraw.size !== innerWidth + 'x' + innerHeight) { const keep = box.innerHTML; let mh = 0; for (const [, , tx] of TOUR) { box.innerHTML = keep.replace(/<p>[\s\S]*<div class="tbtns">/, tx.map(tourLine).join('') + '<div class="tbtns">'); mh = Math.max(mh, box.offsetHeight); } box.innerHTML = keep; tourDraw.maxH = mh; tourDraw.size = innerWidth + 'x' + innerHeight; }
    box.style.left = Math.max(16, (innerWidth - box.offsetWidth) / 2) + 'px';
    { const top = Math.max(16, Math.min(Math.round((innerHeight - 420) / 2), innerHeight - tourDraw.maxH - 16)); box.style.top = top + 'px'; box.style.maxHeight = (innerHeight - top - 16) + 'px'; box.style.overflowY = 'auto'; }
    box.querySelector('#tClose').onclick = tourClose; box.querySelector('#tBack').onclick = () => tourGo(tourI - 1); box.querySelector('#tNext').onclick = () => tourGo(tourI + 1); box.querySelector('#tNext').focus();
  }
  UI.tour = function (steps) { TOUR = steps; tourDraw.size = ''; if (document.activeElement) document.activeElement.blur(); document.addEventListener('keydown', tourKey, true); addEventListener('resize', tourDraw); tourGo(0); };
  UI.tourOpen = () => tourI >= 0;

  // ---------- About ----------
  // about({title, version, intro:[html], features:[html], quick:[html], sections:[[heading, [items], lead]], license, sources, thanks, disclaimer, website})
  UI.about = function (o) {
    let h = (o.intro || []).map((x) => `<p class="aintro">${x}</p>`).join('');
    if (o.features && o.features.length) h += `<ul class="alist">${o.features.map((x) => `<li>${x}</li>`).join('')}</ul>`;
    if (location.protocol === 'file:' && o.website) h += `<h3>Keep ${esc(o.name || 'the app')} up to date</h3><p class="aintro">You are using a downloaded copy, version ${esc(o.version)}. It does not update itself. Visit the <a class="alink" href="${esc(o.website)}" target="_blank" rel="noopener">website</a> from time to time for the latest version.</p>`;
    if (o.quick && o.quick.length) h += `<h3>Quick start for the impatient</h3><ul class="alist">${o.quick.map((i) => `<li>${i}</li>`).join('')}</ul>`;
    for (const [hd, items, lead] of (o.sections || [])) h += `<h3>${hd}</h3>${lead ? `<p class="alead">${lead}</p>` : ''}<ul class="alist">${items.map((i) => `<li>${i}</li>`).join('')}</ul>`;
    const lic = [o.license, o.sources, o.thanks].filter(Boolean);
    if (lic.length) h += '<h3>License and credits</h3>' + lic.map((x) => `<p class="alic">${x}</p>`).join('');
    if (o.disclaimer) h += `<h3>Disclaimer</h3><p class="adisc">${o.disclaimer}</p>`;
    UI.ask({ title: o.title, cls: 'infobox', body: `<p class="note">Version ${esc(o.version)}</p><div class="infobody about">${h}</div>`, buttons: [{ label: 'Close', value: 1 }] });
    const b = $('#dlgBox .infobody'); if (b) b.scrollTop = 0;
  };

  window.UI = UI;
})();
