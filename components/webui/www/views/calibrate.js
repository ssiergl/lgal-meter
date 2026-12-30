// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Calibrating step by step (docs/technical.md 7.2), in a dialog like that of the doser. The device knows what comes
// next and when a point can be stored, the dialog only shows it. So it goes on after a reload or in another browser.
import { useEffect, useLayoutEffect, useRef, useState } from 'preact/hooks';
import { api } from 'lgal/lib/api.js';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { Amount, parseNum, Seg, useMsg } from 'lgal/lib/ui.js';
import { calibrate, saveConfig } from '../lib/data.js';
import { Facts, Head, slopeRows, Water } from '../lib/parts.js';
import { calibratedChip, conductivity, digits, solution } from '../lib/readings.js';

add({
  en: {
    'cb.title': 'Calibrate',
    // Before it starts
    'cb.points': 'Points', 'cb.only': 'only {a}', 'cb.both': '{a} and {b}', 'cb.three': '{a}, {b} and {c}',
    'cb.one': 'dry + 1 solution', 'cb.two': 'dry + 2 solutions',
    'cb.k': 'Cell constant K of the probe',
    'cb.need': 'You need',
    'cb.sensor': 'Put the temperature sensor into the solution as well.',
    'cb.thermometer': 'Without a temperature sensor you need a thermometer for the solution.',
    'cb.start': 'Start',
    // The points
    'cb.solution': 'Solution {v}', 'cb.dry': 'Dry in the air', 'cb.step': 'Step {n} of {m}',
    'cb.do.ph': 'Rinse the probe and put it into the solution.',
    'cb.do.ec': 'Put the clean probe into the solution and shake it, so that no bubbles stay in it.',
    'cb.do.dry': 'Dry the probe and leave it in the air.',
    'cb.keep': 'This EZO does not give its old calibration out. It is lost as soon as the first value is stored.',
    'cb.too': 'The temperature sensor belongs there as well.',
    'cb.wait': 'Waiting until the value stands still …', 'cb.steady': 'The value stands still.',
    'cb.no_fit': 'This value does not fit the solution. Is the probe in the right one?',
    'cb.bottle': 'Value on the bottle', 'cb.bottle_at': 'Value on the bottle at {c} °C', 'cb.now': 'At {c} °C that is {v}.',
    'cb.celsius': 'Temperature of the solution',
    'cb.store': 'Store', 'cb.force': 'Store without waiting',
    // The end
    'cb.done': 'Calibrated', 'cb.back': 'Rinse the probe and put it back into the tank.', 'cb.finish': 'Finish', 'cb.discard': 'Back to the old calibration',
    // What the EZO is doing
    'cs.preparing': 'Reading the old calibration out of the EZO …', 'cs.storing': 'The EZO takes over the value …',
    'cs.restoring': 'The EZO gets its old calibration back …', 'cs.clearing': 'Deleting the calibration …',
    // What went wrong
    'cf.not_stored': 'The EZO did not take over the value. Try again.',
    'cf.not_restored': 'The old calibration is lost. The probe has to be calibrated again.',
    'cf.not_cleared': 'The calibration could not be deleted.',
    'cf.forgotten': 'The last calibration was given up because nobody went on for 30 minutes. The old one still counts.',
    'cf.interrupted': 'The device was restarted during the last calibration. The old one still counts.',
    'ce.value': 'This solution cannot have such a value', 'ce.k': 'Cell constant: 0.1 to 10', 'ce.celsius': 'Temperature: 0 to 50 °C',
    'ce.busy': 'The EZO is still at work. Please try again in a moment',
    'err.no_ezo': 'There is no EZO that can be calibrated', 'err.no_calibration': 'No calibration is running',
    'err.points_missing': 'Not all values are stored yet', 'err.all_stored': 'All values are stored already',
    'err.no_temperature': 'Type in the temperature of the solution', 'err.not_steady': 'The value is still moving',
    'err.wrong_solution': 'Not stored: the value does not fit the solution',
  },
});

// Solutions a calibration starts with, for sea and for fresh water, as in the firmware (cal_core.cpp)
const usual = {
  ph: { mid: [7, 7], low: [4, 4], high: [10, 10] },
  ec: { dry: [null, null], single: [53000, 1413], low: [12880, 84], high: [80000, 1413] },
};
const nameOf = (kind, value) => (value === null ? t('cb.dry') : t('cb.solution', { v: (kind === 'ph' ? 'pH ' : '') + solution(kind, value) }));

// Why the device refuses a request: with invalid_param its message is the name of the wrong member, and "busy"
// means something else on the pages of the core
function reason(e) {
  const key = { invalid_param: e.message, busy: 'busy' }[e.code];
  return ['value', 'k', 'celsius', 'busy'].includes(key) ? t('ce.' + key) : e;
}

// Runs requests to the device and shows why one is refused. Until the answer is there busy is true, but not for one
// that is made as a field is left (quiet): the click that leaves it would come to nothing on a disabled button.
function useRequests() {
  const [busy, setBusy] = useState(false);
  const msg = useMsg();
  const run = async (f, quiet = false) => {
    if (!quiet) setBusy(true);
    try {
      await f();
      msg.clear();
    } catch (e) {
      msg.err(reason(e));
    }
    if (!quiet) setBusy(false);
  };
  return { busy, run, note: msg.node };
}

// What the dialog shows at one step. The button that led to it is gone, so its title gets the focus: at once, a moment
// later it could take it away from a field in which somebody types already
function Step({ title, chip, onNext, children }) {
  const form = useRef(null);
  useLayoutEffect(() => form.current.querySelector('h2').focus(), []);
  return html`<form class="card dialog" role="dialog" aria-modal="true" aria-labelledby="cal-title" novalidate ref=${form}
    onSubmit=${e => { e.preventDefault(); onNext(); }}>
    <${Head} id="cal-title" title=${title} chip=${chip}/>${children}</form>`;
}

function Start({ s, pro, onClose }) {
  const { kind } = s.meter.probe;
  const [water, setWater] = useState(s.config.water);
  const [wanted, setCount] = useState(2);
  const [k, setK] = useState(s.details.k === null ? '' : digits(s.details.k, 0, 2));
  const { busy, run, note } = useRequests();
  const count = pro ? wanted : 2;
  const at = water === 'sea' ? 0 : 1, side = water === 'sea' ? 'high' : 'low';
  const points = kind === 'ph' ? { 1: ['mid'], 2: ['mid', side], 3: ['mid', 'low', 'high'] }[count] : { 2: ['dry', 'single'], 3: ['dry', 'low', 'high'] }[count];
  const value = point => solution(kind, usual[kind][point][at]);
  const choices = kind === 'ph'
    ? [[1, t('cb.only', { a: value('mid') })], [2, t('cb.both', { a: value('mid'), b: value(side) })],
      [3, t('cb.three', { a: value('mid'), b: value('low'), c: value('high') })]]
    : [[2, t('cb.one')], [3, t('cb.two')]];
  const start = () => run(async () => {
    if (water !== s.config.water) await saveConfig({ water });
    await calibrate('start', { points, ...(pro && kind === 'ec' && k.trim() && { k: parseNum(k) }) });
  });
  return html`<${Step} title=${t('cb.title')} onNext=${start}>
    <${Water} value=${water} onChange=${setWater}/>
    ${pro && html`<div class="field"><span class="lbl">${t('cb.points')}</span><${Seg} value=${count} options=${choices} onChange=${setCount}/></div>`}
    ${pro && kind === 'ec' && html`<div class="field"><label for="cal-k">${t('cb.k')}</label><${Amount} id="cal-k" value=${k} onInput=${setK}/></div>`}
    <${Facts} rows=${[[t('cb.need'), points.filter(p => p !== 'dry').map(p => nameOf(kind, usual[kind][p][at])).join(', ')]]}/>
    <p class="small mut">${t(s.meter.temperature.state === 'ok' ? 'cb.sensor' : 'cb.thermometer')} ${t('why.calibrating')}</p>
    ${note}
    <div class="row end">
      <button type="button" class="sec" disabled=${busy} onClick=${onClose}>${t('ui.cancel')}</button>
      <button type="submit" disabled=${busy}>${t('cb.start')}</button>
    </div>
  </${Step}>`;
}

// One point: the probe is in its solution, or dry in the air
function Point({ s, pro, at }) {
  const { state, failure } = s.cal, storing = state === 'storing';
  const last = useRef(s.cal);
  if (!storing) last.current = s.cal;  // the EZO takes over what stands there now
  const { kind, steps, can_restore: canRestore, expected, reading, steady, fits, solution: { celsius, source } } = last.current;
  const { value } = steps[at], dry = value === null, ph = kind === 'ph';
  const [scale] = useState(value >= 10000 && !ph ? 1000 : 1);
  const unit = ph ? 'pH' : scale === 1 ? 'µS/cm' : 'mS/cm';
  const [bottle, setBottle] = useState(ph ? digits(value, 2) : digits(value / scale, scale === 1 ? 0 : 1, 2));
  const [degrees, setDegrees] = useState(source === 'typed' ? digits(celsius, 0, 2) : '');
  const { busy, run, note } = useRequests();
  const asks = !dry && (pro || source !== 'sensor');  // for the temperature: with a sensor in the solution there is no need to

  // What was typed in. Without a temperature the one of the sensor counts
  const typed = () => {
    const c = degrees.trim() ? parseNum(degrees) : null;
    if (Number.isNaN(c)) throw new Error(t('ce.celsius'));
    return dry ? {} : { value: Math.round(parseNum(bottle) * scale * 100) / 100, ...(asks && { celsius: c }) };
  };
  // It goes to the device when a field is left, unless a button does that: this one takes it along, and an answer before
  // the mouse is up could move the button away from under it (texts get longer)
  const pressed = useRef(false);
  const send = () => { if (!pressed.current) run(() => calibrate('set', typed()), true); };
  const store = force => run(() => calibrate('store', { ...typed(), ...(force && { force }) }));

  const [shown, of] = ph ? [digits(reading, 2), 'pH'] : reading === null ? ['–', ''] : conductivity(reading);
  const still = steady === 100;
  const says = storing ? 'cs.storing' : !still ? 'cb.wait' : fits ? 'cb.steady' : 'cb.no_fit';
  return html`<${Step} title=${nameOf(kind, value)} chip=${{ cls: '', text: t('cb.step', { n: at + 1, m: steps.length }) }} onNext=${() => store(false)}>
    <p>${t(dry ? 'cb.do.dry' : 'cb.do.' + kind)} ${source === 'sensor' && !dry && t('cb.too')}</p>
    ${!canRestore && at === 0 && html`<p class="small warn">${t('cb.keep')}</p>`}
    ${s.meter.probe.state === 'no_ezo' && html`<p class="small warn">${t('why.no_ezo')}</p>`}
    <p class="big num">${shown}<span class="unit"> ${of}${!dry && celsius !== null && ` · ${digits(celsius, 1)} °C`}</span></p>
    <div class="steady"><div class=${'bar' + (storing ? ' indet' : '')}><i style=${{ width: (steady ?? 0) + '%' }}></i></div>
      <p role="status" class=${'small ' + (still && !fits ? 'warn' : 'mut')}>${t(says)}</p></div>
    ${!dry && html`<div class="row typed" onInput=${() => { pressed.current = false; }} onChange=${send}>
      <div class="field"><label for="cal-value">${celsius === null && ph ? t('cb.bottle') : t('cb.bottle_at', { c: ph ? digits(celsius, 0) : 25 })}</label>
        <${Amount} id="cal-value" value=${bottle} unit=${unit} onInput=${setBottle}/>
        ${!ph && expected !== null && celsius !== null && html`<span class="small mut">${t('cb.now', { c: digits(celsius, 0, 1), v: conductivity(expected).join(' ') })}</span>`}</div>
      ${asks && html`<div class="field"><label for="cal-celsius">${t('cb.celsius')}</label>
        <${Amount} id="cal-celsius" value=${degrees} unit="°C" placeholder=${source === 'sensor' ? digits(celsius, 1) : ''} onInput=${setDegrees}/></div>`}
    </div>`}
    ${note || failure && html`<p class="msg err" role="status">${t('cf.' + failure)}</p>`}
    <div class="row end" onPointerDown=${e => { pressed.current = e.target.matches('button:enabled'); }}>
      <button type="button" class="sec" disabled=${busy || storing} onClick=${() => run(() => calibrate('cancel'))}>${t('ui.cancel')}</button>
      ${pro && html`<button type="button" class="sec" disabled=${busy || storing || reading === null} onClick=${() => store(true)}>${t('cb.force')}</button>`}
      <button type="submit" disabled=${busy || storing || !still}>${t('cb.store')}</button>
    </div>
  </${Step}>`;
}

// All points are stored. The rating may say that the old calibration was better
function Done({ s, pro }) {
  const [made, setMade] = useState(null);
  const { busy, run, note } = useRequests();
  useEffect(() => { api('GET', 'api/v1/meter/probe').then(d => setMade(d.calibrations[0]), () => {}); }, []);
  const chip = made && calibratedChip(made.condition);
  return html`<${Step} title=${t('cb.done')} chip=${chip} onNext=${() => run(() => calibrate('finish'))}>
    ${chip && html`<p>${t('pb.' + chip.key)}</p>`}
    <p>${t('cb.back')} ${s.cal.solution.source === 'sensor' && t('cb.too')}</p>
    ${pro && made?.slope && html`<${Facts} rows=${slopeRows(made.slope)}/><p class="small mut">${t('pr.ideal')}</p>`}
    ${note}
    <div class="row end">
      ${chip?.cls === 'warn' && s.cal.can_restore && html`<button type="button" class="sec" disabled=${busy} onClick=${() => run(() => calibrate('cancel'))}>${t('cb.discard')}</button>`}
      <button type="submit" disabled=${busy}>${t('cb.finish')}</button>
    </div>
  </${Step}>`;
}

// The EZO is at work, nothing to do but wait
function Working({ s }) {
  const { busy, run, note } = useRequests();
  return html`<${Step} title=${t('cb.title')}>
    <p role="status">${t('cs.' + s.cal.state)}</p>
    <div class="bar indet"><i></i></div>
    ${s.meter.probe.state === 'no_ezo' && html`<p class="small warn">${t('why.no_ezo')}</p>`}
    ${note}
    ${s.cal.state === 'preparing' && html`<div class="row end"><button type="button" class="sec" disabled=${busy} onClick=${() => run(() => calibrate('cancel'))}>${t('ui.cancel')}</button></div>`}
  </${Step}>`;
}

function Now({ s, pro, onClose }) {
  const { state, steps } = s.cal;
  if (state === 'idle') return html`<${Start} s=${s} pro=${pro} onClose=${onClose}/>`;
  if (state === 'done') return html`<${Done} s=${s} pro=${pro}/>`;
  if (state !== 'waiting' && state !== 'storing') return html`<${Working} s=${s}/>`;
  const at = steps.findIndex(step => !step.stored);
  return html`<${Point} key=${at} s=${s} pro=${pro} at=${at}/>`;
}

// The dialog over the page. A click beside it only closes it as long as nothing has begun. Escape closes it at any
// time: a calibration that is running goes on, and the page has a button that leads back to it.
export function Calibration(props) {
  const { s, onClose } = props;
  const [opener] = useState(() => document.activeElement);
  useLayoutEffect(() => {
    const esc = e => { if (e.key === 'Escape') onClose(); };
    addEventListener('keydown', esc);
    return () => { removeEventListener('keydown', esc); opener?.focus(); };
  }, []);
  return html`<div class="overlay meter" onClick=${e => { if (e.target === e.currentTarget && s.cal.state === 'idle') onClose(); }}>
    <${Now} ...${props}/>
  </div>`;
}
