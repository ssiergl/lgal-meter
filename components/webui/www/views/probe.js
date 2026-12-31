// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The page of the meter: the readings and their limits, how good the probe is, when it was calibrated and with what
// (docs/technical.md 7.3), its settings, calibrating it and adjusting the temperature. One device has one probe, so
// everything is here.
import { useEffect, useRef, useState } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { usePrefs } from 'lgal/lib/prefs.js';
import { useStore } from 'lgal/lib/store.js';
import { ask, useMsg } from 'lgal/lib/ui.js';
import { LastDay } from '../lib/chart.js';
import { calibrate, loadConfig, loadDetails } from '../lib/data.js';
import { calibrationDates, Facts, Head, slopeRows, slopes } from '../lib/parts.js';
import { date, digits, kindOf, limitOfProbe, limitsOf, probeHint, probeValue, rating, solution, stateChip, temperatureHint } from '../lib/readings.js';
import { adjustedBy, Adjusting } from './adjust.js';
import { Calibration } from './calibrate.js';
import { Limits } from './limits.js';
import { Settings } from './settings.js';

add({
  en: {
    'pb.with': 'Calculated with', 'pb.sensor': '{v} °C from the sensor', 'pb.last': '{v} °C, last value of the sensor', 'pb.fixed': '{v} °C, fixed value',
    'pb.ezo': 'EZO firmware', 'pb.ohms': 'Resistance',
    'pb.condition': 'Condition',
    // what the rating means
    'pb.good': 'It measures like a new probe.',
    'pb.aging': 'It still measures, but it will have to be replaced before long.',
    'pb.worn': 'Clean the probe and calibrate it again with fresh solutions. If that does not help, replace it.',
    'pb.doubtful': 'The result is better than a probe can be: a solution was too old or the wrong one. Calibrate again with fresh solutions.',
    'pb.calibrated': 'This probe does not wear out. Calibrate it again only when the probe, its cable or the device has changed.',
    'pb.k': 'Cell constant K',
    'pb.earlier': 'Last calibrations',
    'pb.running': 'A calibration is running.', 'pb.go_on': 'Continue',
    'pb.clear': 'Delete calibration',
    'pb.clear.q': 'Delete the calibration of the probe? Its values cannot be relied on until it is calibrated again.',
  },
});

function Reading({ cls, title, state, text, unit, more, hint, limits, facts, value, children }) {
  const rows = [limits.range && [t('lm.range'), limits.range], ...facts].filter(Boolean);
  return html`<section class=${'card reading ' + cls}>
    <${Head} title=${title} chip=${limits.chip || stateChip(state)}/>
    <p class="big num">${text}${unit && html`<span class="unit"> ${unit}</span>`}</p>
    ${more && html`<p class="small mut">${more}</p>`}
    ${limits.hint && html`<p class="small err">${limits.hint}</p>`}
    ${hint && html`<p class="small">${hint}</p>`}
    ${value && html`<${LastDay} value=${value}/>`}
    ${rows.length > 0 && html`<${Facts} rows=${rows}/>`}
    ${children}
  </section>`;
}

function Temperature({ s, pro, onAdjust }) {
  const { temperature } = s.meter, { state, celsius, ohms } = temperature;
  const facts = pro ? [ohms !== null && [t('pb.ohms'), digits(ohms, 1) + ' Ω'], s.adjusted.points.length > 0 && [t('ad.adjusted'), adjustedBy(s.adjusted)]] : [];
  return html`<${Reading} cls="warmth" state=${state} title=${t('m.temperature')} text=${digits(celsius, 1)} unit=${celsius === null ? '' : '°C'}
    hint=${temperatureHint(temperature)} limits=${limitsOf(s, 'temperature')} value="celsius" facts=${facts}>
    ${state === 'ok' && html`<div class="row"><button type="button" class="sec" onClick=${onAdjust}>${t('ad.open')}</button></div>`}
  </${Reading}>`;
}

function Condition({ s, pro, onCalibrate }) {
  const msg = useMsg();
  const { probe } = s.meter, { calibration } = probe, { slope, k } = s.details;
  const { state, failure } = s.cal, running = state !== 'idle';
  // a calibration has just ended: until the device has asked the EZO again, it still has what was before
  const known = !running && probe.state !== 'calibrating', rated = rating(probe);
  const rows = known && calibration.points ? calibrationDates(calibration) : [];
  if (pro && known) rows.push(...slopeRows(slope), ...(k ? [[t('pb.k'), digits(k, 0, 2)]] : []));
  const working = ['restoring', 'clearing'].includes(state);  // of itself, there is nothing to do
  const clear = async () => {
    if (await ask(t('pb.clear.q'), { ok: t('pb.clear'), danger: true })) calibrate('clear').catch(msg.err);
  };
  return html`<section class="card">
    <${Head} title=${t('pb.condition')} chip=${known ? rated : stateChip(running ? 'calibrating' : 'starting')}/>
    ${known && rated.key !== 'uncalibrated' && html`<p>${t('pb.' + rated.key)}</p>`}
    ${running && html`<p role="status">${t(working ? 'cs.' + state : 'pb.running')}</p>`}
    ${working && html`<div class="bar indet"><i></i></div>`}
    ${rows.length > 0 && html`<${Facts} rows=${rows}/>`}
    ${pro && known && slope && html`<p class="small mut">${t('pr.ideal')}</p>`}
    ${failure && !running && html`<p class="msg err">${t('cf.' + failure)}</p>`}
    ${(running ? !working : !['no_ezo', 'off'].includes(probe.state)) && html`<div class="row">
      <button type="button" onClick=${onCalibrate}>${t(running ? 'pb.go_on' : 'cb.title')}</button>
      ${pro && known && calibration.points > 0 && html`<button type="button" class="sec" onClick=${clear}>${t('pb.clear')}</button>`}
    </div>`}
    ${msg.node}
  </section>`;
}

// "7, 10 · 97.3 %" or "dry, 53 mS/cm"
const inShort = ({ kind, steps, slope }) => [steps.map(s => solution(kind, s.value)).join(', '),
  slopes(slope).map(([, v]) => v).join(' / ')].filter(Boolean).join(' · ');

export function Probe() {
  const s = useStore();
  const pro = usePrefs().mode === 'pro';
  const probe = s.meter?.probe;
  const [open, setOpen] = useState('');  // the dialog that is open: 'calibrate' or 'adjust'
  const running = !!s.cal && s.cal.state !== 'idle', ran = useRef(running);
  useEffect(() => {
    if (ran.current && !running) setOpen('');  // the calibration is over
    ran.current = running;
  }, [running]);
  // the details are not among the live values: they change with these
  const changes = JSON.stringify([probe?.state, probe?.kind, probe?.condition, probe?.calibration]);
  useEffect(() => { loadDetails(); }, [changes]);
  // the limits as well: somebody may have changed them elsewhere
  useEffect(() => { loadConfig(); }, [probe?.limit, s.meter?.temperature.limit]);
  if (!s.info || !probe || !s.config || !s.details || !s.cal || !s.adjusted) return html`<div class="empty">…</div>`;
  const { compensation: comp, calibration } = probe, { calibrations } = s.details;
  const temp = kindOf(s) === 'temp';
  return html`<div class="page-head"><h1>${t('nav.home')}</h1></div>
    <div class="grid meter pair">
      ${!temp && html`<${Reading} cls="water" state=${probe.state} ...${probeValue(s)} hint=${probeHint(s)}
        limits=${limitsOf(s, 'probe')} value=${limitOfProbe(s)}
        facts=${pro && comp ? [[t('pb.with'), t('pb.' + comp.source, { v: digits(comp.celsius, 1) })], [t('pb.ezo'), probe.firmware]] : []}/>`}
      ${(temp || s.config.temperature_source === 'sensor') && html`<${Temperature} s=${s} pro=${pro} onAdjust=${() => setOpen('adjust')}/>`}
      ${temp && html`<${Limits} s=${s}/>`}
    </div>
    ${!temp && html`<div class="detail meter">
      <div class="col">
        ${calibration && html`<${Condition} s=${s} pro=${pro} onCalibrate=${() => setOpen('calibrate')}/>`}
        <${Settings} s=${s}/>
      </div>
      <div class="col">
        <${Limits} s=${s}/>
        ${pro && calibration && calibrations.length > 0 && html`<section class="card">
          <h2>${t('pb.earlier')}</h2>
          <${Facts} rows=${calibrations.map(c => [date(c.calibrated_at), inShort(c)])}/>
        </section>`}
      </div>
    </div>`}
    ${open === 'calibrate' && html`<${Calibration} s=${s} pro=${pro} onClose=${() => setOpen('')}/>`}
    ${open === 'adjust' && html`<${Adjusting} s=${s} pro=${pro} onClose=${() => setOpen('')}/>`}`;
}
