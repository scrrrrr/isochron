// isochron Editor – the presets and the System settings of isochron, on the computer.
// Left: what isochron holds (System, Current State, user presets 01–32, included presets).
// Middle: the signal flow of the selected preset, or the System page. Right: the parameters of
// the clicked block, or the isochron overview. Changes are collected and written with Write
// Changes. Files are all .isochron: everything, one preset or the System settings; the
// "format" inside says which.
'use strict';
const { $, esc } = UI;
const APP_VERSION = '1.0.0';
const M = MODEL;
const OUT_IDS = ['A', 'B', 'C', 'D'];
const USER_SLOTS = 32;
// Connections to these settings take a new value at the next step by default (RhythmTarget in the firmware).
const RHYTHM_TARGETS = new Set([
  'Mode',
  'Division',
  'Steps',
  'Hits',
  'Rests',
  'Ghosts',
  'Rotate',
  'Length',
  'Phase',
  'Shape',
  'Swing',
]);
const defHold = (t) => (RHYTHM_TARGETS.has(t) ? 'Step' : 'Track');
// Actions take a trigger: CV1–CV4 or TR1–TR4; Retrigger and Sample TR1–TR4 only (time-critical).
const actionSources = (a) =>
  M.modSources.filter(
    (s) => s.startsWith('TR') || (s.startsWith('CV') && a !== 'Retrigger' && a !== 'Sample'),
  );

// Tooltips of every input's title: what it does, then its options
// (kit format: **title, --- separator, left\tright rows)
const TIPS = {
  Contrast: '**Contrast\nAdjust the display brightness.\n---\n1% to 9% one by one, then 10% to 100% in steps of 10%.',
  'Screen Saver':
    '**Screen Saver\n' +
    'Protect the display: after this time without a touch or an external start or stop, it goes dark and only a small circle blinks on the beat, moving one pixel each beat. Any control wakes it.\n' +
    '---\n' +
    '10 to 60 minutes, in steps of 10.',
  'Output "LEDs"':
    '**Output "LEDs"\n' +
    'See when each output is high: its circle or square lights up on the main screen.\n' +
    '---\n' +
    'On: light up.\n' +
    'Off: show outlines only.',
  'Menu Auto Close':
    '**Menu Auto Close\n' +
    'Return from the System and Output lists automatically after a period of inactivity.\n' +
    '---\n' +
    'Off, or 2 to 20 seconds.',
  Encoder:
    '**Encoder\n' +
    'Choose your preferred encoder direction.\n' +
    '---\n' +
    'Normal: clockwise moves forward.\n' +
    'Reversed: anticlockwise moves forward.',
  'Push&Turn for BPM':
    '**Push&Turn for BPM\n' +
    'Change the tempo from the main screen by pressing and turning the left encoder.\n' +
    '---\n' +
    'Yes or No.',
  User:
    '**User scale\n' +
    "Create your own musical scale for any output's Quantiser.\n" +
    '---\n' +
    'Click the notes you want to include. Your scale is shared by all presets.',
  TR:
    '**Role of the trigger input\n' +
    'Choose how incoming pulses control isochron.\n' +
    '---\n' +
    'Clock	sets the master tempo (Source Ext)\n' +
    'Start, Stop, Reset	control playback\n' +
    'Rotate	cycle the output settings by one position\n' +
    'Tap	tap in a tempo\n' +
    'Local	use for individual output triggers and actions',
  CV:
    '**Role of the CV input\n' +
    'Choose how incoming voltage controls isochron.\n' +
    '---\n' +
    'Start, Stop, Reset	control playback when the voltage rises\n' +
    'Rotate	cycle the output settings by one position\n' +
    'Tap	tap in a tempo\n' +
    'Mod	modulate parameters via CV1–CV4',
  'Start mode':
    '**Start mode\n' +
    'Choose how the Start input controls playback.\n' +
    '---\n' +
    'Trigger: a pulse starts playback.\n' +
    'Gate: playback continues while the input is high.',
  'First output': '**First output\nChoose where the rotation of output settings begins.\n---\nA to D.',
  'Last output': '**Last output\nChoose where the rotation of output settings ends.\n---\nA to D.',
  'clock.Source':
    '**Source\n' +
    'Choose what sets the tempo.\n' +
    '---\n' +
    'Int: use the BPM below.\n' +
    'Ext: follow the input assigned to Clock.',
  BPM: '**BPM\nSet the master tempo.\n---\n10 to 340 BPM.',
  Bar:
    '**Bar\n' +
    'Set the number of beats in a bar. This determines bar triggers, resets on the next bar and modulator rates.\n' +
    '---\n' +
    '1 to 16 beats.',
  PPQN:
    '**PPQN\n' +
    'Match the pulse rate of your external clock.\n' +
    '---\n' +
    '1, 2, 4, 8 or 24 pulses per quarter note (24 for MIDI clock).',
  Ratio:
    '**Ratio\n' +
    'Set the master tempo relative to the incoming clock.\n' +
    '---\n' +
    '/4, /3, /2: slower; x1: same tempo; x2, x3, x4: faster.',
  Start:
    '**Start\n' +
    'Choose when playback begins with an external clock.\n' +
    '---\n' +
    'Auto: on the first pulse.\n' +
    'Manual: wait for Start.',
  'clock.Swing':
    '**Swing\n' +
    'Give the rhythm a shuffle feel by delaying every second step of the swing grid.\n' +
    '---\n' +
    '50%: straight · 66.7%: triplet · 75%: dotted (strong swing).',
  'Swing grid':
    '**Swing grid\n' +
    'Choose the note length that swing follows.\n' +
    '---\n' +
    '1/4, 1/8, 1/16, 1/32 or 1/64.',
  'Reset at': '**Reset at\nChoose when the rhythm resets.\n---\nNow, Next Beat or Next Bar.',
  Mode:
    '**Mode\n' +
    'Choose how this output generates its signal.\n' +
    '---\n' +
    'Clock	regular pulses at the selected division\n' +
    'Bar Trigger	a pulse on the first beat of each bar\n' +
    'External Trigger	follows the selected trigger source\n' +
    'Euclidean	hits spaced evenly across a pattern\n' +
    'Step	a pattern you program by hand\n' +
    'Gate	high while the clock runs\n' +
    'Start, Stop	a pulse when playback starts or stops\n' +
    'Off	no output',
  Division:
    '**Division\n' +
    'Set the rhythm relative to the master tempo.\n' +
    '---\n' +
    '/ for slower rhythms, x for faster rhythms; x1 follows the beat.',
  Phase: '**Phase\nDelay the output within its cycle.\n---\n0 to 99%.',
  Probability:
    '**Probability\n' +
    'Add rhythmic variation by setting the chance that each pulse is generated.\n' +
    '---\n' +
    '0 to 100%; at 100%, every pulse is generated.',
  Steps: '**Steps\nChoose how many steps make up the pattern.\n---\n1 to 32 steps.',
  'Trigger source':
    '**Trigger source\n' +
    'Choose which input this output follows in External Trigger mode.\n' +
    '---\n' +
    'TR1–TR4 or CV1–CV4.',
  'Trigger length':
    '**Trigger length\n' +
    'Set how long each pulse lasts in External Trigger mode.\n' +
    '---\n' +
    '1/16 to 8 beats.',
  // the blocks of the signal flow and the jacks: what isochron does there
  'blk.inputs':
    '**Inputs\n' +
    'Connect isochron to the rest of your patch. Assign a role to each of the four trigger and four CV inputs.\n' +
    '---\n' +
    'Clock, Start, Stop, Reset: control the master clock and transport.\n' +
    'Rotate, Tap: rotate the outputs or tap in the tempo.\n' +
    'Local (TR) and Mod (CV): available for individual outputs and modulation connections.',
  'blk.clock':
    '**Master clock\n' +
    'Keep all four outputs on a shared musical timeline. Set the tempo, beats per bar, swing and transport.\n' +
    '---\n' +
    'Int: set the tempo (BPM) on isochron.\n' +
    'Ext: follow an external clock connected to the input assigned to Clock.',
  'blk.modulation':
    '**Modulation\n' +
    'Bring your patch to life with four internal modulators (Int 1–4) and up to eight global modulation connections.\n' +
    '---\n' +
    'Use a CV or trigger input, an output or an internal modulator (Int 1–4) to vary a setting.',
  'blk.rhythm':
    '**Rhythm\n' +
    'Choose when this output generates its signals, from steady clock pulses to rhythmic patterns.\n' +
    '---\n' +
    'Clock: regular pulses.\n' +
    '\n' +
    'Euclidean and Step: rhythmic patterns.\n' +
    '\n' +
    'External Trigger: respond to an input.\n' +
    '\n' +
    'Gate, Start, Stop, Bar Trigger: follow the transport.',
  'blk.groove':
    '**Groove\n' +
    'Give the rhythm a different feel. Swing and humanise shift the timing of pulses away from the straight grid.\n' +
    '---\n' +
    'Available in Clock, Euclidean and Step modes.',
  'blk.wave':
    '**Wave\n' +
    'Shape the signal at this output. Adjust its waveform, duration, voltage range and ratchets.\n' +
    '---\n' +
    'Create anything from a short trigger to a slow, LFO-like modulation signal per step.',
  'blk.quant':
    '**Quantiser\n' +
    'Turn the output voltage into musical notes. Every voltage is moved to the nearest note of the chosen scale, so an LFO, envelope or random voltage plays a melody on a 1 V/oct oscillator.\n' +
    '---\n' +
    'Choose a scale (18 scales or User 1–3) and its root note.\n' +
    'Off: the voltage stays unchanged.',
  'blk.mute':
    '**Mute\n' +
    'Mute this output without interrupting its pattern, so it stays in time when unmuted.\n' +
    '---\n' +
    'Click the switch to mute or unmute. On isochron: hold the right encoder on the selected output, or use a Mute action.',
  sock:
    '**Output\n' +
    'Send clock, trigger, gate or modulation signals to your patch.\n' +
    '---\n' +
    'Round: timing follows the master clock or transport.\n' +
    'Square: independent timing (External Trigger).',
  'out.SwingAmount': '**Amount\nSet the swing feel for this output.\n---\n51 to 75%; 66.7%: triplet, 75%: dotted.',
  'out.Swing':
    '**Swing\n' +
    'Choose how this output swings.\n' +
    '---\n' +
    "Global: follow the master clock's swing.\n" +
    'Off: straight timing.\n' +
    'Own: set an individual swing amount below.',
  Humanise:
    '**Humanise\n' +
    'Give the rhythm a more human feel by randomly shifting pulses slightly earlier or later.\n' +
    '---\n' +
    '0% (off) to 100%.',
  'out.Cohesion':
    '**Cohesion\n' +
    'Choose how closely the humanised outputs move together.\n' +
    '---\n' +
    '0%: one musician per output, each with a feel of their own.\n' +
    '100%: one musician playing all outputs, with only small differences.',
  Shape:
    '**Shape\n' +
    'Choose the waveform for this output, from rhythmic pulses to flowing modulation.\n' +
    '---\n' +
    'Pulse, Soft Pulse, Triangle, Trapezoid, Sine, Arch, Exp Env, Log Env, S&H or Smooth Random.',
  Width: '**Width\nSet how much of each step the pulse or waveform fills.\n---\n0 to 100%.',
  Smooth: '**Smooth\nSoften the edges of the waveform.\n---\n0% (sharp) to 100%.',
  Invert: '**Invert\nFlip the waveform upside down.\n---\nOff or On.',
  Range:
    '**Range\n' +
    'Choose the voltage range to suit your patch.\n' +
    '---\n' +
    '0 to 5 V, 0 to 6 V, −3 to 3 V or −3 to 6 V.',
  Level: '**Level\nAdjust the height of the waveform within the selected range.\n---\n0 to 100%.',
  'out.Offset': '**Offset\nShift the waveform upwards within the selected range.\n---\n0 to 100%.',
  Ratchet: '**Ratchet\nTurn each pulse into a burst of quick repeats.\n---\nOff, or 2 to 8.',
  Spacing:
    '**Spacing\n' +
    'Spread the ratchet repeats across the step or squeeze them into a shorter burst.\n' +
    '---\n' +
    '10 to 100%.',
  Scale:
    '**Scale\n' +
    'Quantise the output voltage to the notes of a musical scale.\n' +
    '---\n' +
    'Off, 18 scales, or User 1–3 from the System page.',
  Root: '**Root\nChoose the root note of the scale.\n---\nC to B.',
  Mute: '**Mute\nMute the output while its pattern continues to run.\n---\nOff or On.',
  'conn.Source':
    '**Source\n' +
    'Choose where the modulation comes from.\n' +
    '---\n' +
    'CV1–CV4, TR1–TR4, Out A–D or Int 1–4.',
  'conn.Target':
    '**Target\n' +
    'Choose the parameter you want to modulate.\n' +
    '---\n' +
    'BPM, Multiplier, Swing, Density, Rotate First or Rotate Last.',
  Amount:
    '**Amount\n' +
    'Set how strongly the source affects the target.\n' +
    '---\n' +
    '−100% to +100%; negative values reverse the modulation.',
  'conn.Offset': '**Offset\nShift the target value before applying modulation.\n---\n−100% to +100%.',
  Hold:
    '**Hold\n' +
    'Choose when modulation updates.\n' +
    '---\n' +
    'Track: continuously.\n' +
    'Step: on each step.\n' +
    'Bar: on each bar.',
  Slew:
    '**Slew\n' +
    'Smooth the movement between modulation values.\n' +
    '---\n' +
    '0 ms (instant changes) and up.',
  Int:
    '**Internal modulator\n' +
    'Create modulation that follows the master clock.\n' +
    '---\n' +
    'Shape: Sine, Triangle, Ramp Up, Ramp Down, Square, S&H Random or Smooth Random.\n' +
    'Rate: 1/4 bar to 64 bars.\n' +
    'Click Int 1–4 to adjust phase and seed.',
  Hits: '**Hits\nChoose how many hits are spread evenly across the pattern.\n---\n0 to Steps.',
  Rests: '**Rests\nAdd steps without hits to the end of the pattern.\n---\n0 to 32 minus Steps.',
  Ghosts:
    '**Ghosts\n' +
    'Add surprise hits on empty steps, with a new selection on each pass.\n' +
    '---\n' +
    '0 to the number of steps without a hit.',
  'out.Rotate':
    '**Rotate\n' +
    'Shift the pattern by a number of steps to change where the hits fall.\n' +
    '---\n' +
    '0 to Steps + Rests − 1.',
  'int.Phase': "**Phase\nChoose the starting point in the modulator's cycle.\n---\n0 to 100%.",
  'int.Seed':
    '**Seed\n' +
    'Choose a repeatable random sequence. The same seed produces the same sequence of values.\n' +
    '---\n' +
    '0 to 255.',
  'conn.Kind':
    '**Kind\n' +
    'Choose how the source affects the output.\n' +
    '---\n' +
    'Setting: modulate a parameter.\n' +
    'Action: trigger an action.',
  'conn.Action':
    '**Action\n' +
    'Choose how the source controls the output.\n' +
    '---\n' +
    'Reset	return to step 1\n' +
    'Mute	toggle mute with each trigger\n' +
    'Hold	freeze the output while the gate is high\n' +
    'Retrigger	restart the waveform (TR only)\n' +
    'Sample	pick a new random S&H value (TR only)\n' +
    'Fill	activate every step while the gate is high\n' +
    'Ratchet	apply the selected Ratchet count while the gate is high',
  'conn.OutTarget':
    '**Target\nChoose which output parameter to modulate.\n---\nOne connection per parameter.',
};
const tipOf = (label, key) => TIPS[key] || TIPS[label] || TIPS[(label || '').replace(/\s*\d+$/, '')] || '';

// ---------- the document (undoable): what isochron holds, as edited here ----------
// {system, current: {from, preset}, slots: [null, preset|null × 32]}; included presets are not edited.
const emptyDoc = () => ({ system: null, current: null, slots: Array(USER_SLOTS + 1).fill(null) });
let ses = new UI.Session(emptyDoc());
let base = emptyDoc(); // as read from isochron (or opened from a file while not connected): what "changed" means
let factory = {}; // slot → preset (33–56), read only
let info = null; // INFO of the module
let loaded = false; // anything to show
let fileName = ''; // the file the document came from or went to
let fileHandle = null;
let savedDoc = null; // the document as last saved to a file (for the warning on leaving)
let view = { res: null, blk: null, conn: null, intOpen: -1, multi: new Set() };
// res: selected resource; blk, conn: clicked block and connection; intOpen: open Int row;
// multi: user presets selected together (Shift or Ctrl/Cmd + click, Shift + drag), for Delete
let working = false; // reading or writing

const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const pad2 = (n) => String(n).padStart(2, '0');

// Fills the defaults of the connections in, so that a preset read twice compares equal.
function normPreset(p) {
  if (!p) return p;
  p = UI.clone(p);
  for (const o of p.outputs || []) {
    o.mod = (o.mod || []).map((m) =>
      m.action
        ? { source: m.source, action: m.action }
        : {
            source: m.source,
            target: m.target,
            amount: m.amount ?? 100,
            offset: m.offset ?? 0,
            hold: m.hold || defHold(m.target),
            slew_ms: m.slew_ms ?? 0,
          },
    );
  }
  p.modulation = (p.modulation || []).map((m) => ({
    row: m.row,
    source: m.source,
    target: m.target,
    amount: m.amount ?? 100,
    offset: m.offset ?? 0,
    hold: m.hold || 'Track',
    slew_ms: m.slew_ms ?? 0,
  }));
  p.modulators = p.modulators || UI.clone(M.initPreset.modulators);
  return p;
}
// A preset to send: the connections without their empty lists.
function sendPreset(p) {
  const q = UI.clone(p);
  for (const o of q.outputs) if (!o.mod.length) delete o.mod;
  if (!q.modulation.length) delete q.modulation;
  return q;
}

// one user action = one undo step
function change(fn, msg) {
  const next = UI.clone(ses.st);
  if (fn(next) === false) return false;
  if (same(next, ses.st)) return false;
  ses.apply(next);
  render();
  if (msg) UI.msg(msg);
  return true;
}

// ---------- what changed against isochron ----------
// The name of the Current State comes from its slot on isochron ("Current" without one): not compared.
const curKey = (c) => c && { from: c.from, preset: { ...c.preset, name: '' } };
function changes(st = ses.st) {
  const c = [];
  if (!base.system) return c;
  if (!same(st.system, base.system)) c.push({ kind: 'system', label: 'System' });
  if (!same(curKey(st.current), curKey(base.current))) c.push({ kind: 'current', label: 'Current State' });
  for (let n = 1; n <= USER_SLOTS; n++) {
    if (same(st.slots[n], base.slots[n])) continue;
    const p = st.slots[n],
      b = base.slots[n];
    c.push({
      kind: 'slot',
      slot: n,
      label: pad2(n) + ' ' + (p ? p.name : b.name),
      what: !p ? 'delete' : !b ? 'new' : 'change',
    });
  }
  return c;
}
const isChanged = (key) => {
  if (!base.system) return false;
  if (key === 'system') return !same(ses.st.system, base.system);
  if (key === 'current') return !same(curKey(ses.st.current), curKey(base.current));
  return typeof key === 'number' && key <= USER_SLOTS && !same(ses.st.slots[key], base.slots[key]);
};

// ---------- names ----------
// A name no other user preset (01–32 apart from `slot`) has: "Verse" → "Verse2" (as on the module).
function uniqueName(st, name, slot) {
  const taken = (n) => st.slots.some((p, s) => p && s !== slot && p.name === n);
  if (!taken(name)) return name;
  let stem = name.length;
  while (stem > 0 && /[0-9]/.test(name[stem - 1])) stem--;
  if (stem === 0) stem = name.length;
  for (let k = 2; k <= 99; k++) {
    const num = String(k);
    let keep = Math.min(stem, M.nameLen - num.length);
    while (keep > 0 && name[keep - 1] === ' ' && keep < stem) keep--;
    const n = name.slice(0, keep) + num;
    if (!taken(n)) return n;
  }
  return null;
}
const cleanName = (s) =>
  [...s]
    .filter((ch) => M.nameChars.includes(ch))
    .join('')
    .trim()
    .slice(0, M.nameLen);

// ---------- the preset being shown ----------
function shown(st = ses.st) {
  const r = view.res;
  if (r === 'current') return st.current ? st.current.preset : null;
  if (typeof r === 'number' && r <= USER_SLOTS) return st.slots[r];
  if (typeof r === 'number') return factory[r] || null;
  return null;
}
const readOnly = () => typeof view.res === 'number' && view.res > USER_SLOTS;
// The preset of the selected resource inside a document copy (to change it).
function target(st) {
  if (view.res === 'current') return st.current.preset;
  if (typeof view.res === 'number' && view.res <= USER_SLOTS) return st.slots[view.res];
  return null;
}

// ---------- output helpers (as the firmware's menu) ----------
const isGrid = (m) => m === 'Clock' || m === 'Euclidean' || m === 'Step';
const isPattern = (m) => m === 'Euclidean' || m === 'Step';
const hasProb = (m) => isGrid(m) || m === 'External Trigger' || m === 'Bar Trigger';
const takesShape = (m) => isGrid(m) || m === 'Bar Trigger' || m === 'External Trigger';
const usesWidth = (sh) => !['Sine', 'Arch', 'S&H', 'Smooth Random'].includes(sh);
const takesRatchet = (m, sh) => takesShape(m) && sh !== 'Smooth Random';
const glyph = (m) => (m === 'Off' ? 'none' : m === 'External Trigger' ? 'square' : 'round');
const STAGE_OF = {
  Mode: 'rhythm',
  Division: 'rhythm',
  Steps: 'rhythm',
  Hits: 'rhythm',
  Rests: 'rhythm',
  Ghosts: 'rhythm',
  Rotate: 'rhythm',
  Length: 'rhythm',
  Probability: 'rhythm',
  Phase: 'rhythm',
  Swing: 'groove',
  Humanise: 'groove',
  Cohesion: 'groove',
  Shape: 'wave',
  Width: 'wave',
  Smooth: 'wave',
  Level: 'wave',
  Offset: 'wave',
  Range: 'wave',
  Invert: 'wave',
  Ratchet: 'wave',
  Spacing: 'wave',
  Scale: 'quant',
  Root: 'quant',
};
const srcName = (s) => s.replace(/^Out([A-D])$/, 'Out $1').replace(/^Int(\d)$/, 'Int $1');
// The scale names written out (the module shortens them to fit its display).
const SCALE_LONG = {
  'Harm. Minor': 'Harmonic Minor',
  'Mel. Minor': 'Melodic Minor',
  'Major Pent.': 'Major Pentatonic',
  'Minor Pent.': 'Minor Pentatonic',
  'Hung. Minor': 'Hungarian Minor',
  'Phryg. Dom.': 'Phrygian Dominant',
};
const scaleName = (i) => SCALE_LONG[M.scales[i]] || M.scales[i] || 'Off';
const NOTES = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'];
const swingText = (o, p) =>
  o.swing === 'global'
    ? 'global ' + p.clock.swing + '\u00a0%'
    : o.swing === 'off'
      ? 'off'
      : o.swing + '\u00a0%';

// Keeps the values of an output in the ranges that depend on each other (the firmware refuses others).
function fixOutput(o) {
  o.steps = Math.max(1, Math.min(32, o.steps | 0));
  o.hits = Math.max(0, Math.min(o.steps, o.hits | 0));
  o.rests = Math.max(0, Math.min(32, o.rests | 0));
  o.ghosts = Math.max(0, Math.min(o.steps - o.hits, o.ghosts | 0));
  o.rotate = Math.max(0, Math.min(o.steps + o.rests - 1, o.rotate | 0));
  if (o.pattern.length < 32) o.pattern = (o.pattern + '.'.repeat(32)).slice(0, 32);
}

// ---------- the left column ----------
function presetLine(p) {
  return p ? `${p.clock.bpm} BPM · ${p.clock.source}` : '';
}
function rowHTML(key, no, name, line, colour, tip, empty) {
  const selected = view.res === key;
  const many = view.multi.has(key) ? ' msel' : '';
  if (empty)
    return `<div class="r2 empty${selected ? ' sel' : ''}" data-r="${key}" title="Empty slot. Drop a preset here or import a preset file into this slot."><span class="no">${pad2(no)}</span><span class="st" style="background:transparent;box-shadow:none"></span><span class="lines"><span class="a"><span class="nm">empty</span><span class="sp"></span>${isChanged(key) ? '<span class="chgdot" title="Slot cleared in the editor; not yet sent to isochron."></span>' : ''}</span></span></div>`;
  return `<div class="r2${selected ? ' sel' : ''}${many}" data-r="${key}" draggable="${key === 'system' ? 'false' : 'true'}" title="${esc(tip)}"><span class="no">${no ? pad2(no) : ''}</span><span class="st" style="background:${colour}"></span><span class="lines">
    <span class="a"><span class="nm">${esc(name)}</span><span class="sp"></span>${isChanged(key) ? '<span class="chgdot" title="Edited here; not yet sent to isochron."></span>' : ''}</span>
    <span class="b"><span class="ty">${esc(line)}</span></span></span></div>`;
}
function renderRes() {
  const st = ses.st,
    n = changes().length;
  $('#dirtyAll').textContent = n ? n + (n === 1 ? ' change' : ' changes') : '';
  $('#dirtyAll').className = 'dirty' + (n ? ' on' : '');
  $('#dirtyAll').title = n
    ? 'Edited here; not yet sent to isochron: ' +
      changes()
        .map((c) => c.label)
        .join(', ')
    : '';
  if (!loaded) {
    $('#resList').innerHTML = '';
    return;
  }
  let h = rowHTML(
    'system',
    0,
    'System',
    'Screen, controls, user\u00a0scales',
    'var(--t-none)',
    'Adjust the display, controls and three custom scales.',
  );
  if (st.current)
    h += rowHTML(
      'current',
      0,
      'Current State',
      `${st.current.preset.clock.bpm} BPM` + (st.current.from ? ' · from ' + pad2(st.current.from) : ''),
      'var(--t-hybrid)',
      'The settings currently active on isochron, including any edits. Drag the Current State onto a slot to save it there.',
    );
  const used = st.slots.filter(Boolean).length;
  h += `<div class="grp-h">User presets<span class="sp"></span><small>${used} / ${USER_SLOTS}</small></div>`;
  for (let s = 1; s <= USER_SLOTS; s++) {
    const p = st.slots[s];
    h += p
      ? rowHTML(
          s,
          s,
          p.name,
          presetLine(p),
          'var(--t-util)',
          'Select to view this preset. Drag to move it, or hold Alt while dragging to copy it.',
        )
      : rowHTML(s, s, '', '', '', '', true);
  }
  const fac = Object.keys(factory)
    .map(Number)
    .sort((a, b) => a - b);
  if (fac.length) {
    h += `<div class="grp-h" id="facHead" title="Included presets are read-only. Drag one to a user slot to make an editable copy. Click to collapse.">Included presets ${view.facOpen === false ? '▸' : '▾'}<span class="sp"></span><small>${fac.length}</small></div>`;
    if (view.facOpen !== false)
      for (const s of fac)
        h += rowHTML(
          s,
          s,
          factory[s].name,
          presetLine(factory[s]),
          'var(--t-tool)',
          'Included preset (read-only). Drag to a user slot to make an editable copy.',
        );
  }
  $('#resList').innerHTML = h;
}

// ---------- the signal flow ----------
function modsOf(o) {
  return o.mod || [];
}
function mark(o, param) {
  const m = modsOf(o).find((x) => x.target === param);
  return m
    ? `<span class="mod" data-mod="${esc(o.id)}:${esc(param)}" title="Modulated by ${esc(srcName(m.source))} (amount ${m.amount > 0 ? '+' : ''}${m.amount} %). Click to view the connection.">~${esc(srcName(m.source))}</span>`
    : '';
}
function gmark(p, param) {
  const m = p.modulation.find((x) => x.target === param);
  return m
    ? `<span class="mod" data-gmod="${m.row}" title="Modulated by ${esc(srcName(m.source))} (global connection ${m.row}). Click to view the connection.">~${esc(srcName(m.source))}</span>`
    : '';
}
// The wave as a small picture (as WaveValue in the firmware): two steps, S&H and Smooth Random
// four, with the module's fixed random values; Level sets the height, Invert turns it over.
const turnCos = (u) => Math.cos(2 * Math.PI * u);
const ease = (x) => 0.5 - 0.5 * turnCos(0.5 * Math.max(0, Math.min(1, x)));
const shVal = (k) => (Math.imul(k + 7, 2654435761) >>> 16) / 65535;
function waveValue(o, p, k) {
  const w = o.width / 100;
  switch (o.shape) {
    case 'Pulse':
      return p < (o.width >= 100 ? 1 : Math.max(0.02, w)) ? 1 : 0;
    case 'Soft Pulse': {
      let e = Math.min(0.1, w, 1 - w);
      if (e <= 0) return p < w ? 1 : 0;
      return p < w ? ease(p / e) : 1 - ease((p - w) / e);
    }
    case 'Triangle':
      if (w <= 0) return 1 - p;
      if (w >= 1) return p;
      return p < w ? p / w : (1 - p) / (1 - w);
    case 'Trapezoid': {
      const r = (1 - w) / 2;
      if (r <= 0) return 1;
      return p < r ? p / r : p < r + w ? 1 : (1 - p) / r;
    }
    case 'Sine':
      return 0.5 - 0.5 * turnCos(p);
    case 'Arch':
      return Math.sin(Math.PI * p);
    case 'Exp Env': {
      if (p < 0.02) return p / 0.02;
      return Math.exp((-5 * (p - 0.02)) / Math.max(0.01, w));
    }
    case 'Log Env': {
      const d = Math.max(0.01, w);
      if (p < d) return (1 - Math.exp((-4 * p) / d)) / (1 - 0.018315639);
      return Math.max(0, 1 - (p - d) / 0.05);
    }
    case 'S&H':
      return shVal(k);
    case 'Smooth Random': {
      const v0 = shVal(k - 2),
        v1 = shVal(k - 1),
        v2 = shVal(k),
        v3 = shVal(k + 1),
        g = o.smooth / 100;
      const lin = v1 + (v2 - v1) * p,
        p2 = p * p,
        p3 = p2 * p;
      const cr =
        0.5 *
        (2 * v1 + (v2 - v0) * p + (2 * v0 - 5 * v1 + 4 * v2 - v3) * p2 + (3 * v1 - v0 - 3 * v2 + v3) * p3);
      return Math.max(0, Math.min(1, (1 - g) * lin + g * cr));
    }
  }
  return 1;
}
function waveSVG(o) {
  const W = 56,
    H = 26,
    top = 3,
    bot = H - 3,
    lift = (bot - top) * Math.max(0.08, o.level / 100);
  const rat = takesRatchet(o.mode, o.shape) && o.ratchet > 1 ? o.ratchet : 1,
    span = rat > 1 ? o.spacing / 100 : 1;
  const shape = (p, k) => {
    if (rat === 1) return waveValue(o, p, k);
    if (p >= span) return 0;
    const part = span / rat,
      q = (p % part) / part;
    return waveValue(o, Math.min(q, 1), k * rat + Math.floor(p / part));
  };
  const val = (p, k) => {
    let v;
    if (!takesShape(o.mode)) v = o.mode === 'Gate' ? 1 : p < 0.15 ? 1 : 0;
    else v = shape(p, k);
    return o.invert ? 1 - v : v;
  };
  const steps = rat > 1 ? 1 : o.shape === 'S&H' || o.shape === 'Smooth Random' ? 4 : 2,
    n = 168,
    pts = [];
  for (let i = 0; i <= n; i++) {
    const t = (i / n) * steps,
      k = Math.min(steps - 1, Math.floor(t)),
      p = i === n ? 1 : t - k;
    const x = ((i / n) * W).toFixed(1),
      y = (bot - val(p, k) * lift).toFixed(1);
    if (i && i < n && Math.floor(((i - 1) / n) * steps) !== k) {
      const yp = (bot - val(1, k - 1) * lift).toFixed(1);
      pts.push(x + ',' + yp);
    }
    pts.push(x + ',' + y);
  }
  return `<svg class="wavepic" viewBox="0 0 ${W} ${H}" aria-hidden="true"><line x1="0" y1="${bot}" x2="${W}" y2="${bot}" class="base"/><polyline points="${pts.join(' ')}"/></svg>`;
}
// Does step i start a bar? As on the module: i steps make whole bars at this division.
function barStart(o, bar, i) {
  const r = M.divRatio[M.divisions.indexOf(o.division)];
  if (!r) return i % 16 === 0;
  return (i * r[1]) % (bar * r[0]) === 0;
}
// The pattern as it plays: Steps + Rests long, moved by Rotate (as EuclidHit in the firmware).
// Drawn like the module: a hit filled, an empty step as an outline, a rest as a small
// square, the first step of a bar without its top left corner; all cells the same size.
function stepsHTML(o, bar) {
  const len = o.steps + o.rests,
    mask = M.euclid[o.steps] ? M.euclid[o.steps][Math.min(o.hits, o.steps)] : 0;
  let h = '<div class="steps">';
  for (let i = 0; i < len; i++) {
    const b = (((i - o.rotate) % len) + len) % len;
    const on = b < o.steps && (o.mode === 'Step' ? o.pattern[b] === 'x' : (mask >>> b) & 1);
    h += `<i class="${on ? 'on' : ''}${b >= o.steps ? ' rest' : ''}${barStart(o, bar, i) ? ' barstart' : ''}" title="Step ${i + 1}${b >= o.steps ? ': rest' : on ? ': hit' : ''}"></i>`;
  }
  return h + '</div>';
}
// ---------- what changed inside the shown preset (gold dots in blocks and fields) ----------
// Compared with what isochron holds in the same place; none for a slot that was empty there
// (the row's dot says "new"), for included presets, and before anything was read.
function baseShown() {
  if (!base.system && !loaded) return null;
  if (view.res === 'current') return base.current ? base.current.preset : null;
  if (typeof view.res === 'number' && view.res <= USER_SLOTS) return base.slots[view.res];
  return null;
}
const safeGet = (obj, path) => {
  try {
    return path.split('.').reduce((o, k) => (o == null ? undefined : o[k]), obj);
  } catch (e) {
    return undefined;
  }
};
const OUT_STAGE = {
  mode: 'rhythm',
  division: 'rhythm',
  steps: 'rhythm',
  hits: 'rhythm',
  rests: 'rhythm',
  ghosts: 'rhythm',
  rotate: 'rhythm',
  pattern: 'rhythm',
  probability: 'rhythm',
  phase: 'rhythm',
  trig_source: 'rhythm',
  trig_length: 'rhythm',
  swing: 'groove',
  humanise: 'groove',
  cohesion: 'groove',
  shape: 'wave',
  width: 'wave',
  smooth: 'wave',
  level: 'wave',
  offset: 'wave',
  range: 'wave',
  invert: 'wave',
  ratchet: 'wave',
  spacing: 'wave',
  pulse_ms: 'wave',
  scale: 'quant',
  root: 'quant',
  mute: 'mute',
};
const ACTION_STAGE = {
  Reset: 'rhythm',
  Fill: 'rhythm',
  Mute: 'mute',
  Hold: 'wave',
  Retrigger: 'wave',
  Sample: 'wave',
  Ratchet: 'wave',
};
function changedBlocks(p, b) {
  const out = new Set();
  if (!p || !b) return out;
  if (!same(p.inputs, b.inputs)) out.add('inputs');
  if (!same(p.clock, b.clock)) out.add('clock');
  if (!same(p.modulators, b.modulators) || !same(p.modulation, b.modulation)) out.add('modulation');
  p.outputs.forEach((o, i) => {
    const q = b.outputs[i];
    for (const k of Object.keys(OUT_STAGE)) if (!same(o[k], q[k])) out.add(o.id + '-' + OUT_STAGE[k]);
    const sig = (m) => JSON.stringify(m),
      was = new Set(q.mod.map(sig)),
      now = new Set(o.mod.map(sig));
    for (const m of [...o.mod.filter((x) => !was.has(sig(x))), ...q.mod.filter((x) => !now.has(sig(x)))]) {
      out.add(o.id + '-' + (m.action ? ACTION_STAGE[m.action] : STAGE_OF[m.target] || 'rhythm'));
      out.add('modulation');
    }
  });
  return out;
}
let changedNow = new Set();
// "On isochron: …" for a field whose value differs from isochron's, else ''
function wasText(path, v, list, unit) {
  const b = baseShown();
  if (!b) return '';
  const bv = safeGet(b, path);
  if (bv === undefined || String(bv) === String(v)) return '';
  let t = String(bv);
  if (list) {
    const hit = list.find((x) => String(Array.isArray(x) ? x[0] : x) === String(bv));
    if (hit) t = String(Array.isArray(hit) ? hit[1] : hit);
  } else if (unit) t += ' ' + unit;
  return 'On isochron: ' + t;
}
const dot = (was) => (was ? `<span class="fdot" title="${esc(was)}"></span>` : '');
const blk = (id, title, body, off) =>
  `<div class="blk${view.blk === id ? ' sel' : ''}${off ? ' unused' : ''}" data-b="${id}" title="${esc(TIPS['blk.' + id.replace(/^[A-D]-/, '')] || 'Edit ' + title)}"><h5>${esc(title)}${changedNow.has(id) ? '<span class="sp"></span><span class="chgdot" title="Edited here; not yet sent to isochron."></span>' : ''}</h5>${body}</div>`;
const arrow = '<div class="arrow"></div>';
function rhythmBody(o, bar) {
  const m = o.mode;
  let h = `<p><b>${esc(m)}</b>${mark(o, 'Mode')}`;
  if (isGrid(m)) h += ` · ${esc(o.division)}${mark(o, 'Division')}`;
  if (m === 'Step') h += ` · ${o.steps} steps${mark(o, 'Steps')}`;
  if (m === 'Euclidean') h += ` · ${o.hits} of ${o.steps}${mark(o, 'Hits')}`;
  if (m === 'External Trigger') h += ` · ${esc(o.trig_source)} · ${esc(o.trig_length)}`;
  h += '</p>';
  if (isPattern(m)) h += stepsHTML(o, bar);
  if (hasProb(m)) h += `<p>Probability <b>${o.probability}&nbsp;%</b>${mark(o, 'Probability')}</p>`;
  const acts = modsOf(o).filter((x) => x.action);
  if (acts.length)
    h += `<p>${acts.map((a) => `<span class="mod" data-mod="${esc(o.id)}:${esc(a.action)}" title="Action ${esc(a.action)} from ${esc(srcName(a.source))}">${esc(srcName(a.source))} ${esc(a.action)}</span>`).join(' ')}</p>`;
  return h;
}
function renderFlow() {
  const p = shown();
  if (!p) {
    if (typeof view.res === 'number' && view.res <= USER_SLOTS && loaded) {
      $('#midCol').innerHTML =
        `<div class="colHead"><div class="row1"><h2>Preset ${pad2(view.res)}</h2><span class="note" style="margin:0">empty</span></div></div>
        <div class="blankmid"><div class="newp"><h3>This slot is empty. Start a new preset:</h3>
        <div class="acts"><button class="btn primary" id="bNewPreset" title="Start from the factory settings, as isochron starts after Restore Defaults.">New Preset</button><button class="btn" id="bCopyCurrent" ${ses.st.current && ses.st.current.preset ? '' : 'disabled'} title="Copy the settings currently active on isochron into this slot.">Copy Current State</button><button class="btn" id="bCopyFactory" ${Object.keys(factory).length ? '' : 'disabled'} title="Start from a copy of one of the included presets.">Copy an Included Preset</button></div>
        <p class="hint">Or drag a preset onto the slot.</p></div></div>`;
      const slot = view.res;
      $('#bNewPreset').onclick = () =>
        fillSlot(slot, fullPreset(M.newPreset), `New preset in slot ${pad2(slot)}.`);
      $('#bCopyCurrent').onclick = () =>
        fillSlot(slot, UI.clone(ses.st.current.preset), `Copied the Current State to ${pad2(slot)}.`);
      $('#bCopyFactory').onclick = () => copyFactory(slot);
      return;
    }
    $('#midCol').innerHTML = '<div class="blankmid"><p>Select a preset on the left to get started.</p></div>';
    return;
  }
  const ro = readOnly(),
    key = view.res;
  const title = key === 'current' ? 'Current State' : ro ? 'Included preset ' + key : 'Preset ' + pad2(key);
  const nameField =
    key === 'current'
      ? `<span class="note" style="margin:0">${ses.st.current.from ? 'from ' + pad2(ses.st.current.from) + ' “' + esc(ses.st.current.preset.name) + '”' : 'Not from a saved preset'}</span>`
      : `<input class="field setname" id="pName" value="${esc(p.name)}" ${ro ? 'disabled' : ''} maxlength="${M.nameLen}" spellcheck="false" title="Give your preset a unique name of up to ${M.nameLen} characters.">`;
  let h = `<div class="colHead"><div class="row1"><h2>${esc(title)}</h2>${nameField}<span class="dirty${isChanged(key) ? ' on' : ''}">${isChanged(key) ? 'Changed' : ''}</span><span class="sp"></span>
    <button class="btn" id="bSavePreset" title="Save just this preset to your computer as an .isochron file.">Save Preset File</button>
    ${ro ? '' : `<button class="btn" id="bRevert" ${isChanged(key) && base.system ? '' : 'disabled'} title="${base.system ? 'Restore the version last loaded from isochron.' : 'No data loaded yet.'}">Revert</button>`}
    ${typeof key === 'number' && !ro ? deleteButton() : ''}</div></div>`;
  changedNow = changedBlocks(p, baseShown());
  const c = p.clock,
    i = p.inputs;
  h += '<div class="flowwrap"><div class="flow"><div class="top3">';
  const jacks = (kind, roles) =>
    `<div class="jacks">${roles.map((r, n) => `<span class="jack"><i>${kind}${n + 1}</i>${esc(r)}</span>`).join('')}</div>`;
  h += blk(
    'inputs',
    'Inputs',
    jacks('TR', i.tr) +
      jacks('CV', i.cv) +
      `<p>Start <b>${esc(i.start_mode)}</b> · Rotate <b>${esc(i.rotate_first)}–${esc(i.rotate_last)}</b></p>`,
  );
  h += blk(
    'clock',
    'Master clock',
    `<p><b>${esc(c.source)}</b> · <b>${c.bpm} BPM</b>${gmark(p, 'BPM')} · bar <b>${c.bar}</b></p><p>Swing <b>${c.swing}&nbsp;%</b>${gmark(p, 'Swing')} on ${esc(c.swing_grid)}</p><p>Reset <b>${esc(c.reset)}</b>${c.source === 'Ext' ? ` · <b>${c.ext_ppqn}</b> PPQN` : ''}</p>`,
  );
  const nconn = p.outputs.reduce((a, o) => a + modsOf(o).length, 0);
  h += blk(
    'modulation',
    'Modulation',
    `<p>Int 1–4 <b>${p.modulators.map((m) => esc(m.type) + ' ' + esc(m.rate)).join(' · ')}</b></p><p><b>${nconn}</b> connection${nconn === 1 ? '' : 's'} in outputs · <b>${p.modulation.length}</b> global</p>`,
  );
  h += `</div><div class="clockbar">master clock · ${c.source === 'Ext' ? 'external' : c.bpm + ' BPM'} · common tempo, bar and transport</div>`;
  const row = (f) => p.outputs.map(f).join('');
  h += row(() => arrow);
  const conn = (o, ...names) => modsOf(o).some((m) => names.includes(m.target) || names.includes(m.action));
  const effSwing = (o) => (o.swing === 'off' ? 50 : o.swing);
  const stages = [
    ['rhythm', 'Rhythm', (o) => rhythmBody(o, p.clock.bar), (o) => (o.mode === 'Off' ? 'Output off' : '')],
    [
      'groove',
      'Groove',
      (o) =>
        `<p>Swing <b>${esc(swingText(o, p))}</b>${mark(o, 'Swing')}</p><p>Humanise <b>${o.humanise ? o.humanise + ' %' : 'off'}</b>${mark(o, 'Humanise')}</p>` +
        (o.humanise || conn(o, 'Humanise') ? `<p>Cohesion <b>${o.cohesion} %</b>${mark(o, 'Cohesion')}</p>` : ''),
      (o) =>
        !isGrid(o.mode)
          ? 'Available in Clock, Euclidean and Step modes only'
          : o.swing !== 'global' && effSwing(o) === 50 && !o.humanise && !conn(o, 'Swing', 'Humanise')
            ? 'Straight timing, no humanise'
            : '',
    ],
    [
      'wave',
      'Wave',
      (o) =>
        waveSVG(o) +
        `<div class="wtext"><p>${takesShape(o.mode) ? `<b>${esc(o.shape)}</b>${mark(o, 'Shape')}` : 'pulse'}${o.mode !== 'Gate' && usesWidth(o.shape) ? ` · width&nbsp;<b>${o.width}&nbsp;%</b>${mark(o, 'Width')}` : ''}</p><p>${esc(o.range).replace(/ /g, '&nbsp;')}${takesRatchet(o.mode, o.shape) ? ` · ratchet&nbsp;<b>${o.ratchet > 1 ? o.ratchet : 'off'}</b>${mark(o, 'Ratchet')}` : ''}</p></div>`,
      (o) => (o.mode === 'Off' ? 'Output off' : ''),
    ],
    [
      'quant',
      'Quantiser',
      (o) =>
        `<p><b>${esc(scaleName(o.scale))}</b>${o.scale > 1 ? ' · ' + NOTES[o.root] : ''}${mark(o, 'Scale')}</p>`,
      (o) =>
        o.mode === 'Off' ? 'Output off' : !o.scale && !conn(o, 'Scale', 'Root') ? 'No scale selected' : '',
    ],
    [
      'mute',
      'Mute',
      (o) =>
        `<button class="mtog${o.mute ? ' on' : ''}" data-mute="${esc(o.id)}" ${readOnly() ? 'disabled' : ''} title="${o.mute ? 'Muted: click to unmute.' : 'Click to mute this output.'}" aria-pressed="${o.mute}"><span class="mlab">${o.mute ? 'On' : 'Off'}</span><span class="mtrack"></span></button>` +
        `<div class="wtext"><p>${o.mute ? '<b>Muted</b>' : 'Unmuted'}${
          conn(o, 'Mute')
            ? ' · ' +
              modsOf(o)
                .filter((m) => m.action === 'Mute')
                .map(
                  (m) =>
                    `<span class="mod" data-mod="${esc(o.id)}:Mute" title="Each trigger at ${esc(srcName(m.source))} toggles mute.">~${esc(srcName(m.source))}</span>`,
                )
                .join('')
            : ''
        }</p></div>`,
      () => '',
    ],
  ];
  for (const [k, t, f, off] of stages) {
    h += row((o) => {
      const why = off(o);
      return blk(o.id + '-' + k, t, why ? '<p>off</p>' : f(o), why);
    });
    h += row(() => arrow);
  }
  h += row((o) => {
    const g = glyph(o.mode);
    const sock =
      g === 'none'
        ? `<span class="sock none" title="Output ${o.id}: off">${o.id}</span>`
        : `<span class="sock${g === 'round' ? ' round' : ''}${o.mute ? ' muted' : ''}" title="${esc(TIPS.sock)}${o.mute ? ' Muted.' : ''}">${o.id}</span>`;
    return `<div class="ohead"><b>Output</b>${sock}<small>${esc(o.mode)}</small></div>`;
  });
  h += '</div></div>';
  $('#midCol').innerHTML = h;
}

// ---------- form fields (right column and System page) ----------
// data-k: the path of the value in the preset (or in the system with data-sys); data-t: how to read it.
// options: plain values, or [value, label] pairs
// 'sep': the values after which a line divides the menu into groups, as on the module.
const opt = (list, v, sep = []) =>
  list
    .map((x, i) => {
      const [val, lab] = Array.isArray(x) ? x : [x, x];
      return (
        `<option value="${esc(String(val))}"${String(val) === String(v) ? ' selected' : ''}>${esc(String(lab))}</option>` +
        (sep.includes(val) && i < list.length - 1 ? '<hr>' : '')
      );
    })
    .join('');
// The groups of the module's menus: Mode; the roles after the transport roles Start, Stop,
// Reset; the scales between Off and User 1–3.
const SEP = {
  mode: ['Step', 'Gate', 'External Trigger'],
  role: ['Reset'],
  scale: [0, 18],
};
function field(label, html, key, cls = '', was = '') {
  return `<label class="${cls}" title="${esc(tipOf(label, key))}">${dot(was)}${esc(label)}</label><div class="vrow${cls ? ' ' + cls : ''}">${html}</div>`;
}
function fSel(label, path, v, list, o = {}) {
  return field(
    label,
    `<select class="field" data-k="${path}" data-t="${o.t || 's'}" ${readOnly() || o.dis ? 'disabled' : ''}>${opt(list, v, o.sep)}</select>${o.extra || ''}`,
    o.tip,
    o.cls,
    o.was !== undefined ? o.was : wasText(path, v, list),
  );
}
// Slider and number field side by side for one value: either sets it, the other follows.
// The slider changes the value while it moves and makes one undo step when it is let go.
// attr: data-k (preset) or data-sys (System). o.step: step; o.curve 'slew': the slider is
// finer at small values (the square of its position).
const CURVE_STEPS = 1000;
const toSlider = (v, max, curve) => (curve ? Math.round(CURVE_STEPS * Math.sqrt(v / max)) : v);
const fromSlider = (x, max, step = 1) => Math.round((max * (x / CURVE_STEPS) ** 2) / step) * step;

// The filled part of the bar: from the left end, or from 0 when the range reaches below 0.
function sliderFill(el) {
  const lo = +el.min,
    hi = +el.max,
    at = (x) => ((Math.min(hi, Math.max(lo, x)) - lo) / (hi - lo || 1)) * 100;
  const p = at(+el.value),
    z = lo < 0 ? at(0) : 0;
  return `--a:${Math.min(z, p)}%;--b:${Math.max(z, p)}%`;
}
function sliderPair(attr, path, v, min, max, o = {}) {
  const dis = readOnly() || o.dis ? 'disabled' : '';
  const step = o.step || 1;
  const pos = o.curve ? toSlider(v, max, true) : v;
  const lo = o.curve ? 0 : min,
    hi = o.curve ? CURVE_STEPS : max;
  const range =
    `min="${lo}" max="${hi}" step="${o.curve ? 1 : step}" value="${pos}"` +
    (o.curve ? ` data-max="${max}"` : '') +
    ` style="${sliderFill({ min: lo, max: hi, value: pos })}"`;
  return (
    `<input class="slider${o.curve ? '' : ''}" type="range" ${attr}="${path}"` +
    ` data-t="${o.curve ? 'curve' : 'i'}" data-snap="${step}" ${range} ${dis}` +
    ` aria-label="${esc(path)}">` +
    `<input class="field num" type="number" ${attr}="${path}" data-t="${o.swing ? 'sw' : 'i'}" min="${min}" max="${max}"` +
    ` step="${o.swing ? 'any' : step}" value="${esc(String(v))}" ${dis} title="${min} to ${max}${o.swing ? ', or 66.7 for triplet swing' : ''}">` +
    `<small>${esc(o.unit || '')}</small>` // always there, so the fields line up
  );
}
// Swing: three buttons under the slider for the usual feels. 'straight' is what Straight
// sets: 50 for the master clock, "off" for an output.
const swingButtons = (path, straight) =>
  `<span class="swbtns">${[
    ['Straight', straight, 'Straight timing (50 %).'],
    ['Triplet', 66.7, 'Triplet swing (66.7 %): the second note of each pair on the last triplet.'],
    ['Dotted', 75, 'Dotted swing (75 %): a dotted note and a short one.'],
  ]
    .map(
      ([t, v, tip]) =>
        `<button class="btn" data-swset="${path}" data-v="${v}" title="${tip}" ${readOnly() ? 'disabled' : ''}>${t}</button>`,
    )
    .join('')}</span>`;
function fNum(label, path, v, min, max, o = {}) {
  return field(
    label,
    // a modulation mark goes on its own line under the slider, so the slider keeps its width
    sliderPair('data-k', path, v, min, max, o) +
      (o.swing ? swingButtons(path, o.swing) : '') +
      (o.extra ? `<span class="modline">${o.extra}</span>` : ''),
    o.tip,
    o.cls,
    o.was !== undefined ? o.was : wasText(path, v, null, o.unit),
  );
}
const sec = (title, body, cls = '') =>
  `<div class="psec ${cls}">${title ? `<h4>${title}</h4>` : ''}${body}</div>`;
const kvf = (rows) => `<div class="kvf">${rows}</div>`;
const note = (t) => `<p class="note" style="margin:0">${t}</p>`;

function inspInputs(p) {
  const i = p.inputs;
  return (
    sec(
      'Trigger inputs',
      kvf(i.tr.map((r, n) => fSel('TR' + (n + 1), `inputs.tr.${n}`, r, M.trRoles, { sep: SEP.role })).join('')) +
        note(
          'Local: use this input for individual output triggers and actions rather than the master clock.',
        ),
    ) +
    sec(
      'CV inputs',
      kvf(i.cv.map((r, n) => fSel('CV' + (n + 1), `inputs.cv.${n}`, r, M.cvRoles, { sep: SEP.role })).join('')) +
        note('Mod: use this input as a modulation source (CV1–CV4).'),
    ) +
    sec('Transport', kvf(fSel('Start mode', 'inputs.start_mode', i.start_mode, M.startModes))) +
    sec(
      'Rotate',
      kvf(
        fSel('First output', 'inputs.rotate_first', i.rotate_first, OUT_IDS) +
          fSel('Last output', 'inputs.rotate_last', i.rotate_last, OUT_IDS),
      ) + note('An input assigned to Rotate cycles the settings of these outputs by one position.'),
    )
  );
}
function inspClock(p) {
  const c = p.clock,
    ext = c.source === 'Ext';
  return (
    sec(
      '',
      kvf(
        fSel('Source', 'clock.source', c.source, M.sources, { tip: 'clock.Source' }) +
          fNum('BPM', 'clock.bpm', c.bpm, M.bpm[0], M.bpm[1], { extra: gmark(p, 'BPM') }) +
          fNum('Bar', 'clock.bar', c.bar, M.bar[0], M.bar[1], { unit: 'beats' }),
      ),
    ) +
    sec(
      'External clock',
      kvf(
        fSel('PPQN', 'clock.ext_ppqn', c.ext_ppqn, M.ppqn, { t: 'i', cls: ext ? 'dep' : 'dep off' }) +
          fSel('Ratio', 'clock.ext_ratio', c.ext_ratio, M.ratios, { cls: ext ? 'dep' : 'dep off' }) +
          fSel('Start', 'clock.ext_start', c.ext_start, M.extStarts, { cls: ext ? 'dep' : 'dep off' }),
      ) + (ext ? '' : note('Available when Source is Ext.')),
    ) +
    sec(
      'Groove',
      kvf(
        fNum('Swing', 'clock.swing', c.swing, M.swing[0], M.swing[1], {
          unit: '%',
          swing: 50,
          tip: 'clock.Swing',
          extra: gmark(p, 'Swing'),
        }) + fSel('Swing grid', 'clock.swing_grid', c.swing_grid, M.swingGrids, { cls: 'dep' }),
      ),
    ) +
    sec('Reset', kvf(fSel('Reset at', 'clock.reset', c.reset, M.resets)))
  );
}
function connHTML(m, where, open) {
  const label = m.action
    ? `<b>${esc(srcName(m.source))}</b><small>→</small>${esc(m.action)} <small>(action)</small>`
    : `<b>${esc(srcName(m.source))}</b><small>→</small>${esc(m.target)}`;
  const b = baseShown(),
    list = b && (where[0] === 'g' ? b.modulation : b.outputs[+where.slice(1).split('.')[0]].mod);
  const isNew = b && !list.some((x) => same(x, m));
  return `<div class="conn${open ? ' on' : ''}" data-conn="${esc(where)}" title="Click to edit the modulation connection.">${isNew ? dot('New or edited connection; not yet sent to isochron.') : ''}${label}<span class="sp"></span>${m.action ? '' : `<small>${m.amount > 0 ? '+' : ''}${m.amount} %</small>`}</div>`;
}
function connEditor(m, path, global) {
  const ro = readOnly();
  let rows = '';
  const srcs = !global && m.action ? actionSources(m.action) : M.modSources;
  rows += fSel(
    'Source',
    path + '.source',
    m.source,
    srcs.map((s) => [s, srcName(s)]),
    { tip: 'conn.Source' },
  );
  if (global)
    rows += fSel(
      'Target',
      path + '.target',
      m.target,
      M.globalTargets.map((t) => t.name),
      { tip: 'conn.Target' },
    );
  else {
    rows += fSel(
      'Kind',
      path + '.$kind',
      m.action ? 'action' : 'setting',
      [
        ['setting', 'Setting'],
        ['action', 'Action'],
      ],
      { tip: 'conn.Kind' },
    );
    rows += m.action
      ? fSel('Action', path + '.action', m.action, M.actions, { tip: 'conn.Action' })
      : fSel(
          'Target',
          path + '.target',
          m.target,
          M.targets.map((t) => t.name),
          { tip: 'conn.OutTarget' },
        );
  }
  if (!m.action)
    rows +=
      fNum('Amount', path + '.amount', m.amount, -100, 100, { unit: '%' }) +
      fNum('Offset', path + '.offset', m.offset, -100, 100, { unit: '%', tip: 'conn.Offset' }) +
      fSel('Hold', path + '.hold', m.hold, M.holds) +
      fNum('Slew', path + '.slew_ms', m.slew_ms, 0, M.slewMax, { unit: 'ms', curve: true, step: 10 });
  return `<div class="connedit">${kvf(rows)}${ro ? '' : `<div class="acts"><span class="sp"></span><button class="btn tog warn" data-del="${esc(path)}" title="Remove this modulation connection.">Remove</button></div>`}</div>`;
}
function inspModulation(p) {
  let h = sec(
    'Internal modulators · Int 1–4',
    p.modulators
      .map(
        (m, n) =>
          `<div class="imod${view.intOpen === n ? ' open' : ''}"><b title="${esc(TIPS.Int)}" data-int="${n}">Int ${n + 1}</b><select class="field" data-k="modulators.${n}.type" data-t="s" ${readOnly() ? 'disabled' : ''}>${opt(M.intTypes, m.type)}</select><select class="field" data-k="modulators.${n}.rate" data-t="s" ${readOnly() ? 'disabled' : ''}>${opt(M.intRates, m.rate)}</select></div>` +
          (view.intOpen === n
            ? `<div class="imodx">${kvf(fNum('Phase', `modulators.${n}.phase`, m.phase, 0, 100, { unit: '%', tip: 'int.Phase' }) + fNum('Seed', `modulators.${n}.seed`, m.seed, 0, 255, { tip: 'int.Seed' }))}</div>`
            : ''),
      )
      .join('') + note('Select Int 1–4 to adjust phase and seed.'),
  );
  h += sec(
    `Global connections · ${p.modulation.length} of ${M.globalRows}`,
    p.modulation
      .map(
        (m, n) =>
          connHTML(m, 'g' + n, view.conn === 'g' + n) +
          (view.conn === 'g' + n ? connEditor(m, `modulation.${n}`, true) : ''),
      )
      .join('') +
      (readOnly()
        ? ''
        : `<div><button class="btn tog" id="bAddGlobal" ${p.modulation.length >= M.globalRows ? 'disabled title="All 8 connections are in use."' : 'title="Modulate BPM, Multiplier, Swing, Density, Rotate First or Rotate Last."'}>Add Connection</button></div>`),
  );
  const all = [];
  p.outputs.forEach((o, oi) => modsOf(o).forEach((m, mi) => all.push([o, oi, m, mi])));
  h += sec(
    `Connections in the outputs · ${all.length}`,
    all.length
      ? all
          .map(
            ([o, oi, m, mi]) =>
              `<div class="conn" data-goto="${oi}:${mi}" title="View at Output ${o.id}"><b>${esc(srcName(m.source))}</b><small>→</small>${o.id} · ${esc(m.target || m.action)}<span class="sp"></span>${m.action ? '' : `<small>${m.amount > 0 ? '+' : ''}${m.amount} %</small>`}</div>`,
          )
          .join('')
      : note('No connections yet.'),
  );
  return h;
}
function outConns(p, oi) {
  const o = p.outputs[oi];
  return sec(
    `Connections of Output ${o.id} · ${modsOf(o).length} of ${M.modsPerOutput}`,
    modsOf(o)
      .map(
        (m, mi) =>
          connHTML(m, `o${oi}.${mi}`, view.conn === `o${oi}.${mi}`) +
          (view.conn === `o${oi}.${mi}` ? connEditor(m, `outputs.${oi}.mod.${mi}`, false) : ''),
      )
      .join('') +
      (readOnly()
        ? ''
        : `<div><button class="btn tog" data-addconn="${oi}" ${modsOf(o).length >= M.modsPerOutput ? 'disabled title="All 8 connections are in use."' : 'title="Use CV, TR, Out A–D or Int 1–4 to modulate a parameter or trigger an action on this output."'}>Add Connection</button></div>`),
  );
}
function inspStage(p, oi, part) {
  const o = p.outputs[oi],
    P = `outputs.${oi}.`,
    m = o.mode,
    grid = isGrid(m);
  let h = '';
  if (part === 'rhythm') {
    let r = fSel('Mode', P + 'mode', m, M.modes, { extra: mark(o, 'Mode'), sep: SEP.mode });
    if (grid) r += fSel('Division', P + 'division', o.division, M.divisions, { extra: mark(o, 'Division') });
    if (m === 'External Trigger')
      r +=
        fSel('Source', P + 'trig_source', o.trig_source, M.trigSources, { tip: 'Trigger source' }) +
        fSel(
          'Length',
          P + 'trig_length',
          o.trig_length,
          M.trigLengths.map((l) => [l, l + (l.includes('/') ? ' beat' : l === '1' ? ' beat' : ' beats')]),
          { tip: 'Trigger length' },
        );
    if (hasProb(m))
      r += fNum('Probability', P + 'probability', o.probability, 0, 100, {
        unit: '%',
        extra: mark(o, 'Probability'),
      });
    if (grid) r += fNum('Phase', P + 'phase', o.phase, 0, 99, { unit: '%', extra: mark(o, 'Phase') });
    h += sec('', kvf(r));
    if (m === 'Euclidean')
      h += sec(
        'Pattern',
        kvf(
          fNum('Steps', P + 'steps', o.steps, 1, 32, { extra: mark(o, 'Steps') }) +
            fNum('Hits', P + 'hits', o.hits, 0, o.steps, { extra: mark(o, 'Hits') }) +
            fNum('Rests', P + 'rests', o.rests, 0, 32, { extra: mark(o, 'Rests') }) +
            fNum('Ghosts', P + 'ghosts', o.ghosts, 0, o.steps - o.hits, {
              extra: mark(o, 'Ghosts'),
            }) +
            fNum('Rotate', P + 'rotate', o.rotate, 0, o.steps + o.rests - 1, {
              tip: 'out.Rotate',
              extra: mark(o, 'Rotate'),
            }),
        ) + stepsHTML(o, p.clock.bar),
      );
    if (m === 'Step')
      h += sec(
        `Pattern · ${o.steps} steps`,
        `<div class="pat">${[...o.pattern.slice(0, o.steps)].map((ch, n) => `<button class="${ch === 'x' ? 'on' : ''}${barStart(o, p.clock.bar, n) ? ' barstart' : ''}" data-step="${n}" ${readOnly() ? 'disabled' : ''} title="Step ${n + 1}: ${ch === 'x' ? 'on' : 'off'}. Click to change."></button>`).join('')}</div>` +
          kvf(
            fNum('Steps', P + 'steps', o.steps, 1, 32, { extra: mark(o, 'Steps') }) +
              fNum('Rests', P + 'rests', o.rests, 0, 32, { extra: mark(o, 'Rests') }) +
              fNum('Rotate', P + 'rotate', o.rotate, 0, o.steps + o.rests - 1, {
                tip: 'out.Rotate',
                extra: mark(o, 'Rotate'),
              }),
          ),
      );
  } else if (part === 'groove') {
    if (!grid) h += note('Groove is available in Clock, Euclidean and Step modes.');
    else {
      // Swing: Global, Off or Own; with Own, its amount below
      const modes = [
        ['global', 'Global (' + p.clock.swing + ' %)'],
        ['off', 'Off'],
        ['own', 'Own'],
      ];
      const swingMode = (x) => (typeof x === 'number' ? 'own' : x);
      const b = baseShown();
      const bMode = b ? swingMode(b.outputs[oi].swing) : swingMode(o.swing);
      const modeWas =
        bMode !== swingMode(o.swing) ? 'On isochron: ' + modes.find((x) => x[0] === bMode)[1] : '';
      h += sec(
        '',
        kvf(
          fSel('Swing', P + 'swing$mode', swingMode(o.swing), modes, {
            tip: 'out.Swing',
            extra: mark(o, 'Swing'),
            was: modeWas,
          }) +
            (typeof o.swing === 'number'
              ? fNum('Amount', P + 'swing', o.swing, 51, 75, {
                  unit: '%',
                  swing: 'off',
                  cls: 'dep',
                  tip: 'out.SwingAmount',
                  was:
                    b && typeof b.outputs[oi].swing === 'number' && b.outputs[oi].swing !== o.swing
                      ? 'On isochron: ' + b.outputs[oi].swing + ' %'
                      : '',
                })
              : '') +
            fNum('Humanise', P + 'humanise', o.humanise, 0, 100, { unit: '%', extra: mark(o, 'Humanise') }) +
            // Cohesion: while Humanise is on or connected, as on the module
            (o.humanise || modsOf(o).some((m) => m.target === 'Humanise')
              ? fNum('Cohesion', P + 'cohesion', o.cohesion, 0, 100, {
                  unit: '%',
                  cls: 'dep',
                  tip: 'out.Cohesion',
                  extra: mark(o, 'Cohesion'),
                })
              : ''),
        ),
      );
    }
  } else if (part === 'wave') {
    if (m === 'Off') h += note('This output is switched off.');
    else {
      let r = '';
      if (takesShape(m)) r += fSel('Shape', P + 'shape', o.shape, M.shapes, { extra: mark(o, 'Shape') });
      if (o.shape === 'Smooth Random' && takesShape(m))
        r += fNum('Smooth', P + 'smooth', o.smooth, 0, 100, {
          unit: '%',
          cls: 'dep',
          extra: mark(o, 'Smooth'),
        });
      if (m !== 'Gate' && usesWidth(takesShape(m) ? o.shape : 'Pulse'))
        r += fNum('Width', P + 'width', o.width, 0, 100, { unit: '%', extra: mark(o, 'Width') });
      h += sec(
        'Shape',
        kvf(
          r +
            fSel(
              'Invert',
              P + 'invert',
              String(o.invert),
              [
                ['false', 'Off'],
                ['true', 'On'],
              ],
              { t: 'b', extra: mark(o, 'Invert') },
            ),
        ),
      );
      h += sec(
        'Voltage',
        kvf(
          fSel('Range', P + 'range', o.range, M.ranges, { extra: mark(o, 'Range') }) +
            fNum('Level', P + 'level', o.level, 0, 100, { unit: '%', extra: mark(o, 'Level') }) +
            fNum('Offset', P + 'offset', o.offset, 0, 100, {
              unit: '%',
              tip: 'out.Offset',
              extra: mark(o, 'Offset'),
            }),
        ),
      );
      if (takesRatchet(m, o.shape)) {
        const showSp = o.ratchet > 1 || modsOf(o).some((x) => x.target === 'Ratchet');
        h += sec(
          'Ratchet',
          kvf(
            fNum('Ratchet', P + 'ratchet', o.ratchet, 1, 8, {
              unit: o.ratchet > 1 ? 'parts' : 'off',
              extra: mark(o, 'Ratchet'),
            }) +
              (showSp
                ? fNum('Spacing', P + 'spacing', o.spacing, 10, 100, {
                    step: 5,
                    unit: '%',
                    cls: 'dep',
                    extra: mark(o, 'Spacing'),
                  })
                : ''),
          ),
        );
      }
    }
  } else if (part === 'quant') {
    if (m === 'Off') h += note('This output is switched off.');
    else
      h += sec(
        '',
        kvf(
          fSel(
            'Scale',
            P + 'scale',
            o.scale,
            M.scales.map((n, i) => [i, scaleName(i)]),
            { t: 'i', extra: mark(o, 'Scale'), sep: SEP.scale },
          ) +
            (o.scale > 1
              ? fSel(
                  'Root',
                  P + 'root',
                  o.root,
                  NOTES.map((n, i) => [i, n]),
                  { t: 'i', cls: 'dep', extra: mark(o, 'Root') },
                )
              : ''),
        ) + note('Create or edit User 1–3 scales on the <a href="#" class="golink" data-gosys="scales" title="Open the System page at Scales.">System page</a>.'),
      );
  } else if (part === 'mute') {
  }
  return h + outConns(p, oi);
}
function overviewHTML() {
  const st = ses.st,
    p = shown();
  const kv = (rows) =>
    `<div class="kv">${rows.map(([k, v]) => `<span class="k">${esc(k)}</span><span>${v}</span>`).join('')}</div>`;
  let h = '';
  if (info)
    h += sec(
      'Device',
      kv([
        ['Firmware', esc('isochron ' + info.firmware)],
        ['Connection', Link.port ? 'connected <small class="dim">· USB</small>' : 'not connected'],
        ['Serial', esc(info.serial)],
        ['Calibration', esc(info.calibration)],
        ['Memory', `${info.memory.used_kb} of ${info.memory.total_kb} KB · ${esc(info.memory.state)}`],
        ['Temperature', info.cpu_temp_c + ' °C'],
      ]),
    );
  if (loaded)
    h += sec(
      'Contents',
      kv([
        ['User presets', st.slots.filter(Boolean).length + ' of ' + USER_SLOTS],
        ['Included', Object.keys(factory).length + ' <small class="dim">· read-only</small>'],
        ...(st.current
          ? [
              [
                'Current State',
                st.current.from
                  ? `from ${pad2(st.current.from)} “${esc(st.current.preset.name)}”`
                  : 'Not from a saved preset',
              ],
            ]
          : []),
        ['Source', esc(source)],
      ]),
    );
  if (p && view.res !== 'system') {
    const who =
      view.res === 'current'
        ? 'Current State'
        : (typeof view.res === 'number' ? pad2(view.res) + ' ' : '') + p.name;
    const tag = `<small style="text-transform:none;letter-spacing:0">· ${esc(who)}</small>`;
    const conn = (inp) => {
      const ms = [];
      if (p.modulation.some((m) => m.source === inp))
        ms.push(...p.modulation.filter((m) => m.source === inp).map((m) => m.target));
      p.outputs.forEach((o) =>
        modsOf(o)
          .filter((m) => m.source === inp)
          .forEach((m) => ms.push(o.id + ' · ' + (m.target || m.action))),
      );
      return ms.length
        ? `<small class="dim">→ ${esc(ms.join(', '))}</small>`
        : '<small class="dim">· not connected</small>';
    };
    h += sec(
      'Inputs ' + tag,
      kv([
        ...p.inputs.tr.map((r, n) => [
          'TR' + (n + 1),
          esc(r) + (r === 'Local' ? ' ' + conn('TR' + (n + 1)) : ''),
        ]),
        ...p.inputs.cv.map((r, n) => [
          'CV' + (n + 1),
          esc(r) + (r === 'Mod' ? ' ' + conn('CV' + (n + 1)) : ''),
        ]),
      ]),
    );
    h += sec(
      'Outputs ' + tag,
      kv(
        p.outputs.map((o) => [
          o.id,
          esc(o.mode) +
            (isGrid(o.mode) ? ' · ' + esc(o.division) : '') +
            (o.mode === 'Euclidean'
              ? ` · ${o.hits} of ${o.steps}`
              : o.mode === 'Step'
                ? ` · ${o.steps} steps`
                : '') +
            (o.mode !== 'Off'
              ? ` <small class="dim">· ${esc(takesShape(o.mode) ? o.shape : 'Pulse')} · ${esc(o.range)}${o.scale ? ' · ' + esc(scaleName(o.scale)) : ''}${o.mute ? ' · muted' : ''}</small>`
              : ''),
        ]),
      ),
    );
  }
  const ch = changes();
  if (ch.length)
    h += sec(
      `Pending changes · ${ch.length}`,
      `<div class="chglist">${ch.map((c) => `<div class="conn" data-show="${c.kind === 'slot' ? c.slot : c.kind}"><b>${esc(c.label)}</b><span class="sp"></span><small>${c.what === 'delete' ? 'emptied' : c.what === 'new' ? 'new' : 'changed'}</small></div>`).join('')}</div>` +
        note(
          Link.port
            ? 'Select Write Changes to send these edits to isochron.'
            : 'Connect to isochron, then select Write Changes to send your edits.',
        ),
    );
  if (!h) h = note('No data loaded yet.');
  return h;
}
let source = '';
function renderInsp() {
  const c = $('#inspCol'),
    p = shown();
  let title = 'isochron overview',
    body = '';
  if (!loaded || !view.blk || view.res === 'system' || !p) body = overviewHTML();
  else if (view.blk === 'inputs') {
    title = 'Inputs';
    body = inspInputs(p);
  } else if (view.blk === 'clock') {
    title = 'Master clock';
    body = inspClock(p);
  } else if (view.blk === 'modulation') {
    title = 'Modulation';
    body = inspModulation(p);
  } else {
    const [id, part] = view.blk.split('-'),
      oi = OUT_IDS.indexOf(id);
    const names = { rhythm: 'Rhythm', groove: 'Groove', wave: 'Wave', quant: 'Quantiser', mute: 'Mute' };
    title = `Output ${id} · ${names[part]}`;
    body = inspStage(p, oi, part);
  }
  if (readOnly() && view.blk)
    body = note('Included preset (read-only). Drag to a user slot to make an editable copy.') + body;
  const keep = c.querySelector('.pb') ? c.querySelector('.pb').scrollTop : 0;
  c.innerHTML = `<div class="colHead"><div class="row1"><h2 style="font-size:13px">${esc(title)}</h2><span class="sp"></span>${view.blk && view.res !== 'system' ? '<button class="btn tog" id="bClose" title="Close (Esc)">Close</button>' : ''}</div></div><div class="pb">${body}</div>`;
  if (c.dataset.blk === String(view.blk)) c.querySelector('.pb').scrollTop = keep;
  c.dataset.blk = String(view.blk);
}

// ---------- the System page ----------
function renderSystem() {
  const s = ses.st.system;
  if (!s) {
    $('#midCol').innerHTML = '<div class="blankmid"><p>No System settings loaded yet.</p></div>';
    return;
  }
  const sysWas = (path, v, list) => {
    const bv = base.system && base.system[path];
    if (bv === undefined || String(bv) === String(v)) return '';
    const hit = list.find((x) => String(Array.isArray(x) ? x[0] : x) === String(bv));
    return 'On isochron: ' + (hit ? (Array.isArray(hit) ? hit[1] : hit) : bv);
  };
  const sel = (label, path, v, list, t = 's') =>
    field(
      label,
      `<select class="field" data-sys="${path}" data-t="${t}">${opt(list, v)}</select>`,
      undefined,
      '',
      sysWas(path, v, list),
    );
  const num = (label, path, v, min, max, o = {}) => {
    const bv = base.system && base.system[path];
    const was = bv === undefined || bv === v ? '' : 'On isochron: ' + (o.show ? o.show(bv) : bv);
    return field(label, sliderPair('data-sys', path, v, min, max, o), undefined, '', was);
  };
  const mins = (l) => l.map((m) => [m, m ? m + ' min' : 'Off']);
  const keys = (k) =>
    `<div class="keys"><span title="${esc(tipOf('User'))}">${k.replace('user', 'User ')}</span>${NOTES.map((n, i) => `<button class="${n.length > 1 ? 'blackkey' : ''}${s.scales[k][i] === 'x' ? ' on' : ''}" data-scale="${k}" data-note="${i}" title="${n}: ${s.scales[k][i] === 'x' ? 'in the scale' : 'not in the scale'}. Click to change.">${n}</button>`).join('')}</div>`;
  $('#midCol').innerHTML =
    `<div class="colHead"><div class="row1"><h2>System</h2><span class="dirty${isChanged('system') ? ' on' : ''}">${isChanged('system') ? 'Changed' : ''}</span><span class="sp"></span><button class="btn" id="bSaveSystem" title="Save just the System settings to your computer as an .isochron file.">Save System File</button><button class="btn" id="bRevert" ${isChanged('system') ? '' : 'disabled'} title="Restore the System settings last loaded from isochron.">Revert</button></div></div>
  <div class="flowwrap"><div class="sys">
    <div class="card"><h4>Setup · display</h4><div class="kvf">${sel('Contrast', 'contrast', s.contrast, [10, 20, 30, 40, 50, 60, 70, 80, 90, 100].map((x) => [x, x + ' %']), 'i')}${sel('Screen Saver', 'screen_saver_min', s.screen_saver_min, mins(M.saverMin), 'i')}${sel(
      'Output "LEDs"',
      'output_leds',
      String(s.output_leds),
      [
        ['true', 'On'],
        ['false', 'Off'],
      ],
      'b',
    )}</div></div>
    <div class="card"><h4>Setup · controls</h4><div class="kvf">${num('Menu Auto Close', 'auto_close_s', s.auto_close_s, 0, M.closeS[1], {
      unit: s.auto_close_s ? 's' : 'off',
      show: (x) => (x ? x + ' s' : 'Off'),
    })}${sel('Encoder', 'encoder', s.encoder, [
      ['normal', 'Normal'],
      ['reversed', 'Reversed'],
    ])}${sel(
      'Push&Turn for BPM',
      'push_turn_bpm',
      String(s.push_turn_bpm),
      [
        ['true', 'Yes'],
        ['false', 'No'],
      ],
      'b',
    )}</div></div>
    <div class="card wide" id="sysScales"><h4>Scales</h4><div style="display:flex;flex-direction:column;gap:6px">${keys('user1')}${keys('user2')}${keys('user3')}</div><p class="note" style="margin:8px 0 0">Create custom scales for the Quantiser on any output. These scales are shared by all presets.</p></div>
  </div><p class="note" style="margin:12px 2px 0;max-width:1000px">Inputs, Modulators and Modulation are saved with each preset, even though they also appear in the System menu on isochron. Edit them in the preset's signal flow.</p></div>`;
}

// ---------- status and buttons ----------
function renderStatus() {
  const n = changes().length,
    conn = !!Link.port;
  const left =
    conn && info
      ? `isochron ${esc(info.firmware)} · connected · serial ${esc(info.serial)} · calibration ${esc(info.calibration)}`
      : conn
        ? 'connected'
        : 'Not connected';
  const mid = loaded
    ? `${ses.st.slots.filter(Boolean).length} user presets · ${Object.keys(factory).length} included${fileName ? ' · ' + esc(fileName) : ''}`
    : 'Nothing loaded';
  $('#status').innerHTML = `<span>${left}</span><span>${mid}</span>${UI.msgHTML()}`;
  const bc = $('#bConn');
  const sup = Link.supported();
  bc.textContent = conn ? 'Disconnect' : 'Connect';
  bc.classList.toggle('conn', !conn && sup);
  // Without Web Serial the button stays grey and shows why when hovered: a disabled button
  // gets no pointer events in some browsers, so it is only marked as unavailable.
  bc.classList.toggle('nosup', !sup);
  bc.setAttribute('aria-disabled', String(!sup));
  bc.title = conn
    ? '**Disconnect from isochron\nReturn isochron to its USB screen.'
    : sup
      ? 'Connect to isochron via USB Serial Mode and load its settings and presets.'
      : '**Connect is not available in this browser\nThis browser does not support Web Serial, the USB connection to isochron.\n---\nTo connect to isochron, open the editor in Chrome or Edge on a computer.';
  bc.disabled = working;
  $('#bRead').disabled = !conn || working;
  $('#bRead').title = conn
    ? 'Load the System settings, Current State and all presets from isochron.'
    : 'Connect to isochron first.';
  const w = $('#bWrite');
  w.disabled = !conn || !n || working;
  w.classList.toggle('go', conn && n > 0 && !working);
  w.title = !conn
    ? 'Connect to isochron first.'
    : n
      ? `**Write ${n} change${n === 1 ? '' : 's'} to isochron (Ctrl+Enter)\n---\nReview your changes before sending. Only edited items are sent.`
      : 'No changes to send.';
  $('#bSave').disabled = !loaded || working;
  $('#bSave').title = loaded
    ? '**Save File (Ctrl+S)\nSave System settings, Current State and all presets as one .isochron backup.'
    : 'Nothing to save yet.';
  $('#bOpen').disabled = working;
  $('#bOpen').title =
    "**Open an .isochron file\nOpen a backup, preset or System settings. The editor recognises the file type.\n---\nComplete backup: replaces the editor's current contents.\nIndividual preset: choose a destination slot.\nSystem settings: opens the System page.";
  $('#bUndo').disabled = !ses.undoStack.length;
  $('#bRedo').disabled = !ses.redoStack.length;
  $('#bUndo').title = 'Undo (Ctrl+Z)';
  $('#bRedo').title = 'Redo (Ctrl+Shift+Z)';
}
UI.onStatus = renderStatus;

function render() {
  renderRes();
  if (!loaded)
    $('#midCol').innerHTML =
      Link.supported()
        ? '<div class="blankmid"><p>Connect to isochron or open a saved file to get started.</p></div>'
        : '<div class="blankmid"><div><p>This browser does not support Web Serial.<br>To connect to isochron, use Chrome or Edge.</p>' +
          '<p>You can still open, edit and save .isochron files here.</p></div></div>';
  else if (view.res === 'system') renderSystem();
  else renderFlow();
  renderInsp();
  renderStatus();
}

// ---------- reading and writing isochron ----------
async function connect() {
  if (!Link.supported()) return;  // the button only explains why (tooltip)
  if (Link.port) {
    await Link.close();
    info = null;
    UI.msg('Disconnected.');
    render();
    return;
  }
  if (
    changes().length &&
    !(await guard(
      'Connecting loads everything from isochron. Your current edits have not been sent to the module yet.',
    ))
  )
    return;
  try {
    working = true;
    renderStatus();
    await Link.open(APP_VERSION);
    UI.msg('Connected.');
    await readAll();
  } catch (e) {
    if (e && e.name === 'NotFoundError') UI.msg('No USB port selected.');
    else
      UI.tell(
        'Not connected',
        `<p class="sdq">${esc(e.message || String(e))}</p><p class="note">Power up isochron with only USB connected to enter USB Serial Mode. Close any other browser pages using the module.</p>`,
        { err: 'warn' },
      );
  } finally {
    working = false;
    render();
  }
}
async function readAll() {
  working = true;
  renderStatus();
  try {
    UI.msg('Loading…');
    info = await Link.json('INFO');
    const list = await Link.json('LIST');
    const system = await Link.json('SYSTEM');
    const cur = await Link.readCurrent();
    const doc = emptyDoc();
    doc.system = system;
    doc.current = { from: cur.from, preset: normPreset(cur.preset) };
    const fac = {};
    let n = 0;
    for (const e of list) {
      const p = normPreset(await Link.json('GET ' + e.slot));
      if (e.slot <= USER_SLOTS) doc.slots[e.slot] = p;
      else fac[e.slot] = p;
      if (++n % 6 === 0) UI.msg(`Loading presets: ${n} of ${list.length}…`);
    }
    base = UI.clone(doc);
    factory = fac;
    loaded = true;
    source =
      'loaded from isochron, ' + new Date().toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
    ses = new UI.Session(doc);
    savedDoc = null;
    fileName = '';
    fileHandle = null;
    if (view.res === null || (typeof view.res === 'number' && view.res <= USER_SLOTS && !doc.slots[view.res]))
      view.res = 'current';
    UI.msg(
      `Loaded ${list.filter((e) => e.slot <= USER_SLOTS).length} presets, System settings and the Current State.`,
    );
  } catch (e) {
    UI.tell(
      'Loading stopped',
      `<p class="sdq">${esc(e.message)}</p><p class="note">Previously loaded data remains unchanged.</p>`,
      { err: true },
    );
  } finally {
    working = false;
    render();
  }
}
// Two user presets may not share a name: a preset to be written whose name another slot has
// would be renamed by isochron. The later slot of such a pair gets a number first (as isochron does).
function numberDuplicates() {
  const renamed = [];
  change((st) => {
    for (let guard = 0; guard < 64; guard++) {
      const put = new Set(
        changes(st)
          .filter((c) => c.kind === 'slot' && c.what !== 'delete')
          .map((c) => c.slot),
      );
      let hit = null;
      for (const c of put)
        for (let o = 1; o <= USER_SLOTS && !hit; o++)
          if (o !== c && st.slots[o] && st.slots[o].name === st.slots[c].name) hit = Math.max(o, c);
      if (!hit) break;
      const n = uniqueName(st, st.slots[hit].name, hit);
      if (!n) break;
      renamed.push(`${pad2(hit)} “${st.slots[hit].name}” → “${n}”`);
      st.slots[hit].name = n;
    }
  });
  return renamed;
}
async function writeChanges() {
  if (!changes().length || !Link.port) return;
  const dups = numberDuplicates();
  const ch = changes();
  const ok = await UI.ask({
    title: 'Write changes to isochron',
    q: `Write ${ch.length} change${ch.length === 1 ? '' : 's'} to isochron?`,
    body: `<ul class="wlist">${ch.map((c) => `<li><b>${esc(c.label)}</b> – ${c.kind === 'slot' ? (c.what === 'delete' ? 'emptied' : c.what === 'new' ? 'new' : 'changed') : 'changed'}</li>`).join('')}</ul>${dups.length ? `<p class="note">User preset names must be unique. Numbers were added to these names: ${dups.map(esc).join(', ')}.</p>` : ''}<p class="note">Only the listed changes will be sent. The editor will then reload everything from isochron.</p>`,
    buttons: [UI.CANCEL, { label: 'Write Changes', value: 1, primary: true }],
  });
  if (!ok) {
    if (dups.length) {
      ses.undo();
      render();
    }
    return;
  }
  working = true;
  renderStatus();
  const done = [],
    failed = [],
    renamed = [];
  const st = ses.st;
  try {
    const rank = (c) => (c.kind !== 'slot' ? 0 : c.what === 'delete' ? 1 : 2);
    for (const c of [...ch].sort((x, y) => rank(x) - rank(y))) {
      try {
        if (c.kind === 'system') await Link.cmd('SYSTEM ' + JSON.stringify(st.system), 10000);
        else if (c.kind === 'current')
          await Link.writeCurrent(st.current.from, sendPreset(st.current.preset));
        else if (c.what === 'delete') await Link.cmd('DELETE ' + c.slot, 10000);
        else {
          const r = await Link.cmd(`PUT ${c.slot} ${JSON.stringify(sendPreset(st.slots[c.slot]))}`, 10000);
          if (r.startsWith('renamed ')) renamed.push(c.slot);
        }
        done.push(c.label);
        UI.msg(`Sending changes: ${done.length} of ${ch.length}…`);
      } catch (e) {
        failed.push(`${c.label}: ${e.message}`);
      }
    }
    for (const slot of renamed.splice(0)) {
      try {
        const r = await Link.cmd(`PUT ${slot} ${JSON.stringify(sendPreset(st.slots[slot]))}`, 10000);
        if (r.startsWith('renamed ')) renamed.push(`${pad2(slot)} as “${r.slice(8)}”`);
      } catch (e) {
        failed.push(`${pad2(slot)} ${st.slots[slot].name}: ${e.message}`);
      }
    }
  } finally {
    working = false;
  }
  const keep = ses.st;
  await readAll();
  if (failed.length) {
    const doc = UI.clone(ses.st);
    for (const c of ch)
      if (failed.some((f) => f.startsWith(c.label + ':'))) {
        if (c.kind === 'system') doc.system = keep.system;
        else if (c.kind === 'current') doc.current = keep.current;
        else doc.slots[c.slot] = keep.slots[c.slot];
      }
    ses.apply(doc);
    render();
    UI.tell(
      'Some changes could not be sent',
      `<p class="sdq">${done.length} sent, ${failed.length} failed.</p><ul class="wlist">${failed.map((f) => `<li>${esc(f)}</li>`).join('')}</ul><p class="note">Unsent edits remain in the editor.</p>`,
      { err: 'warn' },
    );
  } else
    UI.msg(
      `Sent ${done.length} change${done.length === 1 ? '' : 's'} to isochron.` +
        (renamed.length ? ' Renamed: ' + renamed.join(', ') + '.' : ''),
      renamed.length ? 'warn' : false,
    );
}
async function guard(what) {
  const v = await UI.ask({
    title: 'Unsent changes',
    q: what,
    info: 'Save your edits to a file first if you want to keep them.',
    buttons: [
      UI.CANCEL,
      { label: 'Save File…', value: 'save' },
      { label: 'Discard Changes', value: 'go', warn: true },
    ],
  });
  if (v === 'save') return (await saveFile()) ? true : false;
  return v === 'go';
}

// ---------- files ----------
function moduleFile() {
  const st = ses.st;
  return {
    format: 'isochron-module',
    version: 1,
    app: 'isochron Editor',
    editor: APP_VERSION,
    firmware: info ? info.firmware : base.firmware || '',
    serial: info ? info.serial : '',
    saved: new Date().toISOString(),
    system: st.system,
    current: st.current
      ? {
          format: 'isochron-current',
          version: 1,
          from: st.current.from,
          preset: sendPreset(st.current.preset),
        }
      : null,
    presets: {
      format: 'isochron-preset-list',
      version: 1,
      presets: st.slots.map((p, s) => (p ? { slot: s, preset: sendPreset(p) } : null)).filter(Boolean),
    },
    factory: Object.keys(factory).map((s) => ({ slot: +s, preset: sendPreset(factory[s]) })),
  };
}
const today = () => new Date().toISOString().slice(0, 10);
async function saveFile() {
  if (!loaded) return false;
  const name = fileName || `isochron-${today()}.isochron`;
  const r = await UI.saveFile(name, JSON.stringify(moduleFile(), null, 2) + '\n', {
    id: 'isochron',
    description: 'isochron file',
    mime: 'application/json',
    ext: '.isochron',
    handle: fileHandle,
  });
  if (!r.ok) return false;
  fileName = r.name;
  fileHandle = r.handle;
  savedDoc = ses.st;
  UI.msg('Saved as ' + r.name + '.');
  render();
  return true;
}
async function savePresetFile() {
  const p = shown();
  if (!p) return;
  const r = await UI.saveFile(
    `${p.name.replace(/[^A-Za-z0-9 _.-]/g, '').trim() || 'preset'}.isochron`,
    JSON.stringify(sendPreset(p), null, 2) + '\n',
    { id: 'isochron-preset', description: 'isochron file', mime: 'application/json', ext: '.isochron' },
  );
  if (r.ok) UI.msg('Saved the preset as ' + r.name + '.');
}
async function saveSystemFile() {
  const r = await UI.saveFile(
    `isochron-system-${today()}.isochron`,
    JSON.stringify(ses.st.system, null, 2) + '\n',
    { id: 'isochron-system', description: 'isochron file', mime: 'application/json', ext: '.isochron' },
  );
  if (r.ok) UI.msg('Saved the System settings as ' + r.name + '.');
}
async function openFile() {
  let got = null;
  if (window.showOpenFilePicker) {
    try {
      const [h] = await window.showOpenFilePicker({
        id: 'isochron',
        types: [{ description: 'isochron files', accept: { 'application/json': ['.isochron', '.json'] } }],
      });
      got = { file: await h.getFile(), handle: h };
    } catch (e) {
      if (e && e.name === 'AbortError') return;
    }
  }
  if (!got) got = await UI.openFile({ input: $('#inOpen') });
  if (got) await openText(got.file.name, await got.file.text(), got.handle);
}
// Checks a preset as far as the editor can: the firmware checks it fully when it is written.
function presetProblem(p) {
  if (!p || p.format !== 'isochron-preset') return 'not an isochron preset';
  if (p.version > 1) return 'created with a newer version of isochron';
  if (!p.clock || !p.inputs || !Array.isArray(p.outputs) || p.outputs.length !== 4)
    return 'some data is missing';
  return '';
}
// A compact preset (as in a backup) filled up from the format's defaults.
function fullPreset(p) {
  const d = UI.clone(M.initPreset),
    q = UI.clone(p);
  const out = {
    ...d,
    ...q,
    clock: { ...d.clock, ...(q.clock || {}) },
    inputs: { ...d.inputs, ...(q.inputs || {}) },
  };
  out.outputs = d.outputs.map((o, i) => ({ ...o, ...((q.outputs || [])[i] || {}), id: OUT_IDS[i] }));
  out.modulators = q.modulators || d.modulators;
  return normPreset(out);
}
async function openText(name, text, handle) {
  let doc;
  try {
    doc = JSON.parse(text);
  } catch (e) {
    UI.tell(
      'Could not open file',
      `<p class="sdq">${esc(name)} is not a JSON file.</p><p class="note">Nothing was changed.</p>`,
      { err: 'warn' },
    );
    return;
  }
  const fmt = doc && doc.format;
  if (fmt === 'isochron-preset') return openPreset(name, doc);
  if (fmt === 'isochron-system') {
    change(
      (st) => {
        st.system = doc;
      },
      'Opened the System settings from ' + name + '.',
    );
    view.res = 'system';
    render();
    return;
  }
  if (fmt !== 'isochron-module' && fmt !== 'isochron-preset-list') {
    UI.tell(
      'Could not open file',
      `<p class="sdq">${esc(name)} is not an isochron file.</p><p class="note">Nothing was changed.</p>`,
      { err: 'warn' },
    );
    return;
  }
  if (doc.version > 1) {
    UI.tell(
      'Could not open file',
      `<p class="sdq">${esc(name)} was made by a newer version.</p><p class="note">Nothing was changed.</p>`,
      { err: 'warn' },
    );
    return;
  }
  if (
    changes().length &&
    Link.port === null &&
    !(await guard("Opening a file replaces the editor's current contents."))
  )
    return;
  const list = fmt === 'isochron-module' ? doc.presets : doc;
  const next = loaded ? UI.clone(ses.st) : emptyDoc();
  const bad = [];
  if (list && Array.isArray(list.presets)) {
    for (let s = 1; s <= USER_SLOTS; s++) next.slots[s] = null;
    for (const e of list.presets) {
      if (!e || e.deleted) continue;
      const pr = presetProblem(e.preset);
      if (pr || !(e.slot >= 1 && e.slot <= USER_SLOTS)) {
        bad.push(`${e.slot ? pad2(e.slot) : '–'}: ${pr || 'needs a slot from 1 to 32'}`);
        continue;
      }
      next.slots[e.slot] = fullPreset(e.preset);
    }
  }
  if (fmt === 'isochron-module') {
    if (doc.system) next.system = doc.system;
    const cur = doc.current || doc.active;
    if (cur && cur.preset) next.current = { from: cur.from || 0, preset: fullPreset(cur.preset) };
    if (!Link.port && Array.isArray(doc.factory) && doc.factory.length) {
      factory = {};
      for (const e of doc.factory)
        if (e && e.preset && !presetProblem(e.preset)) factory[e.slot] = fullPreset(e.preset);
    }
  }
  if (!next.system) next.system = base.system || null;
  if (!Link.port) {
    base = UI.clone(next);
    info = null;
  }
  loaded = true;
  source = 'file ' + name;
  ses.apply(next);
  fileName = fmt === 'isochron-module' ? name : '';
  fileHandle = fmt === 'isochron-module' ? handle : null;
  savedDoc = ses.st;
  if (view.res === null) view.res = next.current ? 'current' : 'system';
  render();
  UI.msg(`Opened ${name}.` + (Link.port ? ' Select Write Changes to send your edits to isochron.' : ''));
  if (bad.length)
    UI.tell(
      'Some presets were skipped',
      `<ul class="wlist">${bad.map((b) => `<li>${esc(b)}</li>`).join('')}</ul>`,
      { err: 'warn' },
    );
}
async function openPreset(name, doc) {
  const pr = presetProblem(doc);
  if (pr) {
    UI.tell(
      'Could not open file',
      `<p class="sdq">${esc(name)}: ${esc(pr)}.</p><p class="note">Nothing was changed.</p>`,
      { err: 'warn' },
    );
    return;
  }
  if (!loaded) {
    loaded = true;
    base = emptyDoc();
    ses = new UI.Session(emptyDoc());
  }
  const st = ses.st;
  const first = st.slots.findIndex((p, s) => s && !p);
  const def = typeof view.res === 'number' && view.res <= USER_SLOTS ? view.res : first > 0 ? first : 1;
  const slots = [];
  for (let s = 1; s <= USER_SLOTS; s++)
    slots.push([s, pad2(s) + ' ' + (st.slots[s] ? st.slots[s].name : '(empty)')]);
  const slot = await UI.ask({
    title: 'Import preset',
    q: `Choose a slot for “${doc.name}”.`,
    body: `<div class="kvf"><label>Slot</label><select class="field" id="slotSel">${opt(slots, def)}</select></div><p class="note">Any preset in this slot will be replaced. You can restore it with Undo.</p>`,
    buttons: [UI.CANCEL, { label: 'Import Here', value: 1, primary: true }],
    read: () => +$('#slotSel').value,
  });
  if (!slot) return;
  change(
    (s) => {
      const p = fullPreset(doc);
      p.name = uniqueName(s, cleanName(p.name) || 'Preset', slot) || p.name;
      s.slots[slot] = p;
    },
    `Imported ${name} into slot ${pad2(slot)}.`,
  );
  view.res = slot;
  view.blk = null;
  render();
}

// ---------- editing: one field change = one undo step ----------
function setPath(obj, path, v) {
  const ks = path.split('.');
  let o = obj;
  for (let i = 0; i < ks.length - 1; i++) o = o[ks[i]];
  o[ks[ks.length - 1]] = v;
}
const getPath = (obj, path) => path.split('.').reduce((o, k) => o[k], obj);
function readValue(el) {
  const t = el.dataset.t,
    v = el.value;
  if (t === 'i') {
    const n = parseInt(v, 10);
    if (isNaN(n)) return null;
    const lo = el.getAttribute('min'),
      hi = el.getAttribute('max'),
      min = lo !== null ? +lo : -1e9,
      max = hi !== null ? +hi : 1e9;
    const step = +el.getAttribute('step') || 1,
      base = lo !== null ? +lo : 0;
    return Math.max(min, Math.min(max, base + Math.round((n - base) / step) * step));
  }
  if (t === 'curve') return fromSlider(+v, +el.dataset.max, +el.dataset.snap || 1);
  if (t === 'b') return v === 'true';
  if (t === 'swing') return v === 'global' || v === 'off' ? v : +v;
  if (t === 'sw') {
    // a swing amount: whole percents, or 66.7 (anything between 66 and 67) for triplet swing
    const n = parseFloat(String(v).replace(',', '.'));
    if (isNaN(n)) return null;
    if (n > 66 && n < 67) return 66.7;
    return Math.max(+el.getAttribute('min'), Math.min(+el.getAttribute('max'), Math.round(n)));
  }
  return v;
}
function editPreset(el) {
  const path = el.dataset.k,
    v = readValue(el);
  if (path.endsWith('.swing$mode')) {
    // Swing of an output: Global, Off, or Own with an amount (the last one, or 60 %)
    const sp = path.slice(0, -5);
    change((st) => {
      const p = target(st);
      const cur = getPath(p, sp);
      setPath(p, sp, v === 'own' ? (typeof cur === 'number' ? cur : 60) : v);
    });
    return;
  }
  if (v === null) {
    render();
    return;
  }
  change((st) => {
    const p = target(st);
    if (!p) return false;
    if (path.endsWith('.$kind')) {
      // a connection between setting and action
      const mp = path.slice(0, -6),
        m = getPath(p, mp),
        oi = +mp.split('.')[1],
        o = p.outputs[oi];
      if (v === 'action') {
        const free = M.actions.find((a) => !o.mod.some((x) => x.action === a));
        if (!free) return false;
        setPath(p, mp, { source: actionSources(free).includes(m.source) ? m.source : 'TR1', action: free });
      } else {
        const free = M.targets.map((t) => t.name).find((t) => !o.mod.some((x) => x.target === t));
        if (!free) return false;
        setPath(p, mp, {
          source: m.source,
          target: free,
          amount: 100,
          offset: 0,
          hold: defHold(free),
          slew_ms: 0,
        });
      }
      return;
    }
    const parts = path.split('.');
    if (parts[0] === 'outputs' && parts[2] === 'mod' && (parts[4] === 'target' || parts[4] === 'action')) {
      const o = p.outputs[+parts[1]];
      if (o.mod.some((x, i) => i !== +parts[3] && x[parts[4]] === v)) {
        UI.msg(`Output ${o.id} already has a connection to ${v}.`, 'warn');
        return false;
      }
      if (parts[4] === 'action' && !actionSources(v).includes(o.mod[+parts[3]].source))
        o.mod[+parts[3]].source = 'TR1';
      if (parts[4] === 'target') o.mod[+parts[3]].hold = defHold(v);
    }
    if (
      parts[0] === 'modulation' &&
      parts[2] === 'target' &&
      p.modulation.some((x, i) => i !== +parts[1] && x.target === v)
    ) {
      UI.msg(`There is already a global connection to ${v}.`, 'warn');
      return false;
    }
    setPath(p, path, v);
    if (parts[0] === 'outputs') fixOutput(p.outputs[+parts[1]]);
  });
}
function editSystem(el) {
  let v = readValue(el);
  if (v === null) return render();
  // Menu Auto Close: Off, or 2 to 20 s
  if (el.dataset.sys === 'auto_close_s' && v > 0 && v < M.closeS[0]) v = M.closeS[0];
  change((st) => {
    st.system[el.dataset.sys] = v;
  });
}

// While a slider moves, its number field shows the value (the change itself comes when it
// is let go, as one undo step).
document.addEventListener('input', (e) => {
  const el = e.target;
  if (el.type !== 'range' || !el.classList.contains('slider')) return;
  el.setAttribute('style', (el.getAttribute('style') || '').replace(/--a:.*$/, '') + sliderFill(el));
  const num = el.parentElement.querySelector('input.num');
  if (num) num.value = readValue(el);
});
function rename(input) {
  const key = view.res;
  if (typeof key !== 'number' || key > USER_SLOTS) return;
  const want = cleanName(input.value);
  if (!want) {
    input.value = ses.st.slots[key].name;
    UI.msg('Please give the preset a name.', 'warn');
    return;
  }
  change((st) => {
    const n = uniqueName(st, want, key);
    if (!n) return false;
    st.slots[key].name = n;
    if (n !== want) UI.msg(`The name “${want}” is already in use. Renamed to “${n}”.`, 'warn');
  });
  input.value = ses.st.slots[key].name;
}

// ---------- drag and drop in the left column ----------
let drag = null;
// Fills an empty slot with a new preset, shows it and puts the cursor in its name.
function fillSlot(slot, p, msg) {
  change((s) => {
    p.name = uniqueName(s, p.name, slot) || p.name;
    s.slots[slot] = p;
  }, msg);
  view.res = slot;
  view.blk = null;
  render();
  const f = $('#pName');
  if (f) {
    f.focus();
    f.select();
  }
}
// Asks which included preset to copy into the empty slot.
async function copyFactory(slot) {
  const fac = Object.keys(factory)
    .map(Number)
    .sort((a, b) => a - b);
  const list = fac.map((s) => [s, `${s} ${factory[s].name} · ${presetLine(factory[s])}`]);
  const s = await UI.ask({
    title: 'Copy included preset',
    q: `Choose an included preset to copy into slot ${pad2(slot)}.`,
    body: `<div class="kvf"><label>Preset</label><select class="field" id="facSel">${opt(list, fac[0])}</select></div><p class="note">The copy can be edited. The included preset stays as it is.</p>`,
    buttons: [UI.CANCEL, { label: 'Copy Here', value: 1, primary: true }],
    read: () => +$('#facSel').value,
  });
  if (!s) return;
  fillSlot(slot, UI.clone(factory[s]), `Copied included preset “${factory[s].name}” to ${pad2(slot)}.`);
}
function dropOn(slot, alt) {
  if (!drag || slot === drag) return;
  const from = drag,
    copy = alt || from === 'current' || (typeof from === 'number' && from > USER_SLOTS);
  const st = ses.st,
    srcP = from === 'current' ? st.current.preset : from > USER_SLOTS ? factory[from] : st.slots[from];
  const doIt = () =>
    change(
      (s) => {
        const p = UI.clone(srcP);
        if (!copy) s.slots[from] = null;
        s.slots[slot] = null;
        p.name = uniqueName(s, p.name, slot) || p.name;
        s.slots[slot] = p;
      },
      `${copy ? 'Copied' : 'Moved'} “${srcP.name}” to ${pad2(slot)}.`,
    );
  if (st.slots[slot])
    UI.ask({
      title: 'Replace preset',
      q: `Replace ${pad2(slot)} “${st.slots[slot].name}” with “${srcP.name}”?`,
      info: 'You can restore the previous preset with Undo.',
      buttons: [UI.CANCEL, { label: 'Replace', value: 1, warn: true }],
    }).then((v) => {
      if (v) {
        doIt();
        view.res = slot;
        render();
      }
    });
  else {
    doIt();
    view.res = slot;
    render();
  }
}

// ---------- events ----------
$('#resList').addEventListener('click', (e) => {
  if (e.target.closest('#facHead')) {
    view.facOpen = view.facOpen === false;
    render();
    return;
  }
  const r = e.target.closest('[data-r]');
  if (!r) return;
  const k = r.dataset.r,
    key = k === 'system' || k === 'current' ? k : +k;
  const isUser = typeof key === 'number' && key <= USER_SLOTS && ses.st.slots[key];
  if (lassoUsed) return; // the click that ends a Shift + drag
  if ((e.shiftKey || e.metaKey || e.ctrlKey) && isUser) {
    // add the preset to the multiple selection, or take it out
    if (!view.multi.size && typeof view.res === 'number' && view.res <= USER_SLOTS && ses.st.slots[view.res])
      view.multi.add(view.res);
    if (view.multi.has(key)) view.multi.delete(key);
    else view.multi.add(key);
    view.res = key;
    view.blk = null;
    render();
    return;
  }
  view.multi.clear();
  if (r.classList.contains('empty')) {
    view.res = key;
    view.blk = null;
    render();
    return;
  }
  if (view.res !== key) view.blk = null;
  view.res = key;
  view.conn = null;
  render();
});
// Shift + drag over the user presets: a frame selects every preset it touches.
let lasso = null,
  lassoUsed = false;
$('#resList').addEventListener('mousedown', (e) => {
  if (!e.shiftKey || e.button !== 0 || !loaded) return;
  e.preventDefault(); // no text selection, no moving of presets
  const list = $('#resList'),
    box = list.getBoundingClientRect();
  const at = (ev) => ({ x: ev.clientX - box.left, y: ev.clientY - box.top + list.scrollTop });
  const start = at(e);
  const before = new Set(view.multi);
  if (!before.size && typeof view.res === 'number' && view.res <= USER_SLOTS && ses.st.slots[view.res])
    before.add(view.res);
  lasso = document.createElement('div');
  lasso.className = 'lasso';
  list.appendChild(lasso);
  lassoUsed = false;
  const move = (ev) => {
    const now = at(ev),
      x = Math.min(start.x, now.x),
      y = Math.min(start.y, now.y),
      w = Math.abs(now.x - start.x),
      h = Math.abs(now.y - start.y);
    if (w + h < 4) return;
    lassoUsed = true;
    Object.assign(lasso.style, { left: x + 'px', top: y + 'px', width: w + 'px', height: h + 'px' });
    const top = y - list.scrollTop + box.top,
      bottom = top + h;
    view.multi = new Set(before);
    for (const row of list.querySelectorAll('.r2[data-r]')) {
      const key = +row.dataset.r;
      if (!(key >= 1 && key <= USER_SLOTS) || !ses.st.slots[key]) continue;
      const rb = row.getBoundingClientRect();
      const hit = rb.bottom > top && rb.top < bottom;
      row.classList.toggle('msel', hit || before.has(key));
      if (hit) view.multi.add(key);
    }
  };
  const up = () => {
    removeEventListener('mousemove', move);
    removeEventListener('mouseup', up);
    if (lasso) lasso.remove();
    lasso = null;
    if (lassoUsed) render();
    setTimeout(() => (lassoUsed = false), 0);
  };
  addEventListener('mousemove', move);
  addEventListener('mouseup', up);
});
$('#resList').addEventListener('dragstart', (e) => {
  if (e.shiftKey) {
    e.preventDefault();
    return;
  }
  const r = e.target.closest('[data-r]');
  if (!r || r.dataset.r === 'system') {
    e.preventDefault();
    return;
  }
  drag = r.dataset.r === 'current' ? 'current' : +r.dataset.r;
  e.dataTransfer.effectAllowed = 'copyMove';
  e.dataTransfer.setData('text/plain', String(drag));
});
$('#resList').addEventListener('dragover', (e) => {
  const r = e.target.closest('[data-r]');
  if (!r || !drag) return;
  const k = +r.dataset.r;
  if (!(k >= 1 && k <= USER_SLOTS)) return;
  e.preventDefault();
  e.dataTransfer.dropEffect = e.altKey || drag === 'current' || drag > USER_SLOTS ? 'copy' : 'move';
  document.querySelectorAll('.r2.dropon').forEach((x) => x !== r && x.classList.remove('dropon'));
  r.classList.add('dropon');
});
$('#resList').addEventListener('dragleave', (e) => {
  const r = e.target.closest('[data-r]');
  if (r) r.classList.remove('dropon');
});
$('#resList').addEventListener('drop', (e) => {
  const r = e.target.closest('[data-r]');
  document.querySelectorAll('.r2.dropon').forEach((x) => x.classList.remove('dropon'));
  if (!r || !drag) return;
  e.preventDefault();
  const k = +r.dataset.r;
  if (k >= 1 && k <= USER_SLOTS) dropOn(k, e.altKey);
  drag = null;
});
$('#resList').addEventListener('dragend', () => {
  drag = null;
  document.querySelectorAll('.r2.dropon').forEach((x) => x.classList.remove('dropon'));
});

$('#midCol').addEventListener('click', (e) => {
  const mk = e.target.closest('[data-mod]');
  if (mk) {
    const [id, param] = mk.dataset.mod.split(':'),
      oi = OUT_IDS.indexOf(id),
      mi = shown().outputs[oi].mod.findIndex((m) => m.target === param || m.action === param);
    view.blk = id + '-' + (STAGE_OF[param] || 'rhythm');
    view.conn = `o${oi}.${mi}`;
    render();
    return;
  }
  const gm = e.target.closest('[data-gmod]');
  if (gm) {
    const n = shown().modulation.findIndex((m) => m.row === +gm.dataset.gmod);
    view.blk = 'modulation';
    view.conn = 'g' + n;
    render();
    return;
  }
  const mt = e.target.closest('[data-mute]');
  if (mt) {
    if (readOnly()) return;
    const oi = OUT_IDS.indexOf(mt.dataset.mute);
    change((st) => {
      const p = target(st);
      if (!p) return false;
      p.outputs[oi].mute = !p.outputs[oi].mute;
    });
    return;
  }
  const b = e.target.closest('[data-b]');
  if (b && /-mute$/.test(b.dataset.b)) return;
  if (b) {
    view.blk = view.blk === b.dataset.b ? null : b.dataset.b;
    view.conn = null;
    render();
    return;
  }
  if (e.target.closest('[data-scale]')) {
    const k = e.target.dataset.scale,
      i = +e.target.dataset.note;
    change((st) => {
      const s = st.system.scales[k];
      st.system.scales[k] = s.slice(0, i) + (s[i] === 'x' ? '.' : 'x') + s.slice(i + 1);
    });
    return;
  }
  const id = e.target.id;
  if (id === 'bSavePreset') savePresetFile();
  else if (id === 'bSaveSystem') saveSystemFile();
  else if (id === 'bRevert')
    change((st) => {
      if (view.res === 'system') st.system = UI.clone(base.system);
      else if (view.res === 'current') st.current = UI.clone(base.current);
      else st.slots[view.res] = UI.clone(base.slots[view.res]);
    }, 'Original settings restored.');
  else if (id === 'bDelete') deleteSlot();
});
$('#midCol').addEventListener('change', (e) => {
  if (e.target.id === 'pName') rename(e.target);
  else if (e.target.dataset.sys) editSystem(e.target);
});
$('#midCol').addEventListener('keydown', (e) => {
  if (e.target.id === 'pName' && e.key === 'Enter') e.target.blur();
  if (e.target.id === 'pName' && e.key === 'Escape') {
    e.target.value = shown().name;
    e.target.blur();
  }
});
$('#inspCol').addEventListener('change', (e) => {
  if (e.target.dataset.k) editPreset(e.target);
});
$('#inspCol').addEventListener('click', (e) => {
  if (e.target.id === 'bClose') {
    view.blk = null;
    view.conn = null;
    render();
    return;
  }
  if (e.target.closest('[data-gosys]')) {
    // the link to the System page: open it at the Scales
    e.preventDefault();
    view.multi.clear();
    view.res = 'system';
    view.blk = null;
    view.conn = null;
    render();
    const c = document.getElementById('sysScales');
    if (c) c.scrollIntoView({ block: 'center' });
    return;
  }
  const sw = e.target.closest('[data-swset]');
  if (sw) {
    const v = sw.dataset.v;
    change((s) => setPath(target(s), sw.dataset.swset, v === 'off' ? 'off' : +v));
    return;
  }
  const st = e.target.closest('.pat [data-step]');
  if (st) {
    const n = +st.dataset.step,
      oi = OUT_IDS.indexOf(view.blk.split('-')[0]);
    change((s) => {
      const o = target(s).outputs[oi];
      o.pattern = o.pattern.slice(0, n) + (o.pattern[n] === 'x' ? '.' : 'x') + o.pattern.slice(n + 1);
    });
    return;
  }
  const it = e.target.closest('[data-int]');
  if (it) {
    view.intOpen = view.intOpen === +it.dataset.int ? -1 : +it.dataset.int;
    renderInsp();
    return;
  }
  const del = e.target.closest('[data-del]');
  if (del) {
    const path = del.dataset.del.split('.');
    change((s) => {
      const p = target(s);
      if (path[0] === 'modulation') {
        p.modulation.splice(+path[1], 1);
      } else p.outputs[+path[1]].mod.splice(+path[3], 1);
    }, 'Connection removed.');
    view.conn = null;
    render();
    return;
  }
  if (e.target.id === 'bAddGlobal') {
    change((s) => {
      const p = target(s);
      const used = new Set(p.modulation.map((m) => m.row));
      let row = 1;
      while (used.has(row)) row++;
      const t = M.globalTargets.map((x) => x.name).find((x) => !p.modulation.some((m) => m.target === x));
      if (!t) return false;
      p.modulation.push({ row, source: 'CV1', target: t, amount: 100, offset: 0, hold: 'Track', slew_ms: 0 });
      p.modulation.sort((a, b) => a.row - b.row);
    });
    view.conn = 'g' + (shown().modulation.length - 1);
    render();
    return;
  }
  const add = e.target.closest('[data-addconn]');
  if (add) {
    const oi = +add.dataset.addconn;
    change((s) => {
      const o = target(s).outputs[oi];
      const stage = view.blk.split('-')[1];
      const t =
        M.targets
          .map((x) => x.name)
          .find((x) => STAGE_OF[x] === stage && !o.mod.some((m) => m.target === x)) ||
        M.targets.map((x) => x.name).find((x) => !o.mod.some((m) => m.target === x));
      if (!t) return false;
      o.mod.push({ source: 'CV1', target: t, amount: 100, offset: 0, hold: defHold(t), slew_ms: 0 });
    });
    view.conn = `o${oi}.${shown().outputs[oi].mod.length - 1}`;
    render();
    return;
  }
  const go = e.target.closest('[data-goto]');
  if (go) {
    const [oi, mi] = go.dataset.goto.split(':').map(Number),
      m = shown().outputs[oi].mod[mi];
    view.blk = OUT_IDS[oi] + '-' + (STAGE_OF[m.target] || 'rhythm');
    view.conn = `o${oi}.${mi}`;
    render();
    return;
  }
  const c = e.target.closest('[data-conn]');
  if (c) {
    view.conn = view.conn === c.dataset.conn ? null : c.dataset.conn;
    renderInsp();
    return;
  }
  const sh = e.target.closest('[data-show]');
  if (sh) {
    const k = sh.dataset.show;
    view.res = k === 'system' || k === 'current' ? k : +k;
    view.blk = null;
    render();
    return;
  }
  const mk = e.target.closest('[data-mod]');
  if (mk) {
    const [id, param] = mk.dataset.mod.split(':'),
      oi = OUT_IDS.indexOf(id),
      mi = shown().outputs[oi].mod.findIndex((m) => m.target === param || m.action === param);
    view.conn = `o${oi}.${mi}`;
    renderInsp();
    return;
  }
  const gm = e.target.closest('[data-gmod]');
  if (gm) {
    view.blk = 'modulation';
    view.conn = 'g' + shown().modulation.findIndex((m) => m.row === +gm.dataset.gmod);
    render();
  }
});
// The user presets Delete acts on: the multiple selection, or the shown preset.
function toDelete() {
  const many = [...view.multi].filter((k) => ses.st.slots[k]).sort((a, b) => a - b);
  if (many.length > 1) return many;
  const k = view.res;
  return typeof k === 'number' && k <= USER_SLOTS && ses.st.slots[k] ? [k] : [];
}
function deleteButton() {
  const n = toDelete().length;
  return n > 1
    ? `<button class="btn warn" id="bDelete" title="Clear the ${n} selected preset slots (Del).">Delete ${n} Presets</button>`
    : '<button class="btn warn" id="bDelete" title="Clear this preset slot (Del).">Delete</button>';
}
function deleteMany(slots) {
  const list = slots.map((k) => `<li><b>${pad2(k)}</b> ${esc(ses.st.slots[k].name)}</li>`).join('');
  UI.ask({
    title: 'Delete presets',
    q: `Delete the presets in these ${slots.length} slots?`,
    body: `<ul class="wlist">${list}</ul><p class="note">You can restore them with Undo. The presets remain on isochron until you select Write Changes.</p>`,
    buttons: [UI.CANCEL, { label: `Delete ${slots.length} Presets`, value: 1, warn: true }],
  }).then((v) => {
    if (!v) return;
    change((s) => {
      for (const k of slots) s.slots[k] = null;
    }, `Cleared ${slots.length} slots.`);
    view.multi.clear();
    view.blk = null;
    render();
  });
}
function deleteSlot() {
  const slots = toDelete();
  if (slots.length > 1) return deleteMany(slots);
  const k = slots[0];
  if (!k) return;
  const name = ses.st.slots[k].name;
  UI.ask({
    title: 'Delete preset',
    q: `Delete the preset in slot ${pad2(k)} “${name}”?`,
    info: 'You can restore it with Undo. The preset remains on isochron until you select Write Changes.',
    buttons: [UI.CANCEL, { label: 'Delete', value: 1, warn: true }],
  }).then((v) => {
    if (v) {
      change(
        (s) => {
          s.slots[k] = null;
        },
        `Cleared slot ${pad2(k)}.`,
      );
      view.blk = null;
      render();
    }
  });
}

$('#bConn').onclick = connect;
$('#bRead').onclick = async () => {
  if (
    changes().length &&
    !(await guard('Read All replaces your edits with the settings and presets currently on isochron.'))
  )
    return;
  readAll();
};
$('#bWrite').onclick = writeChanges;
$('#bOpen').onclick = () => openFile();
$('#bSave').onclick = saveFile;
$('#bUndo').onclick = () => {
  if (ses.undo()) {
    render();
    UI.msg('Last change undone.');
  }
};
$('#bRedo').onclick = () => {
  if (ses.redo()) {
    render();
    UI.msg('Change reapplied.');
  }
};
document.addEventListener('keydown', (e) => {
  if (UI.dialogOpen() || UI.tourOpen()) return;
  const mod = e.ctrlKey || e.metaKey,
    typing = /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName);
  if (mod && e.key.toLowerCase() === 's') {
    e.preventDefault();
    saveFile();
    return;
  }
  if (mod && e.key === 'Enter') {
    e.preventDefault();
    writeChanges();
    return;
  }
  if (typing) return;
  if (mod && e.key.toLowerCase() === 'z') {
    e.preventDefault();
    if (e.shiftKey ? ses.redo() : ses.undo()) render();
    return;
  }
  if (mod && e.key.toLowerCase() === 'y') {
    e.preventDefault();
    if (ses.redo()) render();
    return;
  }
  if (e.key === 'Escape' && view.multi.size) {
    view.multi.clear();
    render();
    return;
  }
  if (e.key === 'Escape' && view.blk) {
    view.blk = null;
    view.conn = null;
    render();
    return;
  }
  if ((e.key === 'Delete' || e.key === 'Backspace') && typeof view.res === 'number') {
    e.preventDefault();
    deleteSlot();
  }
});
addEventListener('beforeunload', (e) => {
  if (changes().length && savedDoc !== ses.st) {
    e.preventDefault();
    e.returnValue = '';
  }
});
Link.onLost = () => {
  info = null;
  UI.msg('Connection to isochron lost.', 'warn');
  render();
};

// ---------- About and Tour ----------
$('#bAbout').onclick = () =>
  UI.about({
    name: 'isochron Editor',
    title: 'isochron Editor – Preset and System Editor',
    version: APP_VERSION,
    website: 'https://www.rawmedium.org/isochron/',
    intro: [
      'Shape your rhythms and modulation, organise your presets and adjust your System settings on your computer. Send your edits to isochron over USB.',
    ],
    features: [
      '<b>Signal flow:</b> see the entire preset at a glance and click any block to shape it.',
      '<b>Read All, Write Changes:</b> load everything from isochron, then review and send only your edits.',
      '<b>Files:</b> save a full backup, a single preset or your System settings as .isochron files. The editor recognises each file type, and you can work without the module connected.',
      '<b>Drag and drop:</b> move presets between slots, or hold Alt to copy. Included presets and the Current State are always copied.',
    ],
    quick: [
      'Power up isochron with only USB connected to enter USB Serial Mode.',
      'Click <b class="abtn">Connect</b> and select isochron.',
      'Choose a preset on the left, select a block in the signal flow and adjust its settings on the right.',
      'Click <b class="abtn">Write Changes</b> to send your edits to isochron.',
    ],
    sections: [
      [
        'Good to know',
        [
          'A yellow dot marks edits that have not yet been sent to isochron.',
          'The “Current State” holds the settings currently active on isochron, including any edits.',
          'Calibration takes place on isochron itself and is not included in saved files.',
        ],
      ],
      [
        'Support',
        [
          'Website: <a class="alink" href="https://www.rawmedium.org/isochron/" target="_blank" rel="noopener">www.rawmedium.org/isochron/</a>',
          'Menu Reference: <a class="alink" href="https://www.rawmedium.org/isochron/reference/" target="_blank" rel="noopener">www.rawmedium.org/isochron/reference/</a>',
          'Included Presets: <a class="alink" href="https://www.rawmedium.org/isochron/included-presets/" target="_blank" rel="noopener">www.rawmedium.org/isochron/included-presets/</a>',
          'Mail: isochron@rawmedium.org',
        ],
      ],
    ],
    license:
      'Free software under the GNU General Public License v3.0. Copyright © 2026 alh (Support: isochron@rawmedium.org, alh on Discord: clddstllr).',
    sources: 'Fonts: Space Grotesk, Barlow Semi Condensed and Megrim (SIL Open Font License 1.1).',
    disclaimer:
      'An independent, non-commercial project. Eurorack is a trademark of Doepfer Musikelektronik GmbH.',
  });
const K = UI.tourKey;
$('#bTour').onclick = () =>
  UI.tour([
    [
      'isochron',
      [['#bConn', '#bRead', '#bWrite']],
      [
        '<b>Connect</b> links the editor to isochron in USB Serial Mode and loads its settings and presets.',
        '<b>Read All</b> reloads everything from isochron.',
        '<b>Write Changes</b> lets you review your edits before sending only the changed items to isochron.' +
          K('Ctrl+Enter'),
      ],
    ],
    [
      'Files',
      [['#bOpen', '#bSave']],
      [
        '<b>Open File</b> opens a full backup, a single preset or System settings from your computer. The editor recognises the file type automatically.',
        '<b>Save File</b> saves a complete backup of your System settings, Current State and all presets as one file on your computer.' +
          K('Ctrl+S'),
        '§Your files stay on your computer; nothing is uploaded. Work on your presets without isochron connected, or open a backup and restore it using Write Changes.',
      ],
    ],
    [
      'Your settings and presets',
      [['#resCol']],
      [
        '<b>System</b>: display, controls and custom scales. <b>Current State</b>: the currently active settings. Below are your 32 user slots and the included presets.',
        'A yellow dot marks your edits. Drag a preset to another slot to move it, or hold Alt while dragging to copy it.',
      ],
    ],
    [
      'The signal flow',
      [['#midCol']],
      [
        'See the entire preset at a glance: inputs, master clock, modulation and all four outputs, from rhythm to waveform.',
        '<b>~CV2</b> shows that a parameter is modulated. Click it to explore the connection.',
      ],
    ],
    [
      'Parameters',
      [['#inspCol']],
      [
        'Select a block to adjust its parameters here. Hover over a title for a quick explanation.',
        "When no block is selected, you'll see the <b>isochron overview</b>.",
      ],
    ],
    [
      'Undo',
      [['#bUndo', '#bRedo']],
      [
        '<b>Undo</b> and <b>Redo</b> let you explore changes and return to earlier settings.' + K('Ctrl+Z'),
        'On a Mac, use Cmd instead of Ctrl for the shortcuts in this tour.',
      ],
    ],
  ]);

UI.initTheme();
UI.initTooltips();
render();
if (!Link.supported())
  UI.msg('This browser does not support Web Serial. To connect to isochron, use Chrome or Edge.', 'warn');
