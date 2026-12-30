// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The page of the meter: the readings, how good the probe is, when it was calibrated and with what
// (docs/technical.md 7.3). One device has one probe, so everything is here.
import { useEffect } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { usePrefs } from 'lgal/lib/prefs.js';
import { useStore } from 'lgal/lib/store.js';
import { loadDetails } from '../lib/data.js';
import { calibrationDates, Facts, Head } from '../lib/parts.js';
import { date, digits, kindOf, probeHint, probeValue, rating, solution, stateChip, temperatureHint } from '../lib/readings.js';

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
    // details
    'pb.acid': 'Slope below pH 7', 'pb.base': 'Slope above pH 7', 'pb.offset': 'Offset at pH 7', 'pb.ideal': 'An ideal probe has 100 % and 0 mV.',
    'pb.k': 'Cell constant K',
    'pb.earlier': 'Last calibrations',
  },
});

// Slope of the pH probe in %, only the sides of pH 7 that were calibrated
const slopes = slope => [['pb.acid', slope?.acid], ['pb.base', slope?.base]].filter(([, v]) => v)
  .map(([key, v]) => [t(key), digits(v, 1) + ' %']);

function Reading({ cls, title, state, text, unit, more, hint, facts }) {
  return html`<section class=${'card reading ' + cls}>
    <${Head} title=${title} chip=${stateChip(state)}/>
    <p class="big num">${text}${unit && html`<span class="unit"> ${unit}</span>`}</p>
    ${more && html`<p class="small mut">${more}</p>`}
    ${hint && html`<p class="small">${hint}</p>`}
    ${facts && html`<${Facts} rows=${facts}/>`}
  </section>`;
}

function Condition({ s, pro }) {
  const { probe } = s.meter, { calibration } = probe, { slope, k } = s.details;
  const rated = rating(probe);
  const rows = calibration.points ? calibrationDates(calibration) : [];
  if (pro) rows.push(...slopes(slope));
  if (pro && slope && slope.offset_mv !== null) rows.push([t('pb.offset'), digits(slope.offset_mv, 1) + ' mV']);
  if (pro && k) rows.push([t('pb.k'), digits(k, 0, 2)]);
  return html`<section class="card">
    <${Head} title=${t('pb.condition')} chip=${rated}/>
    ${rated.key !== 'uncalibrated' && html`<p>${t('pb.' + rated.key)}</p>`}
    ${rows.length > 0 && html`<${Facts} rows=${rows}/>`}
    ${pro && slope && html`<p class="small mut">${t('pb.ideal')}</p>`}
  </section>`;
}

// "7, 10 · 97.3 %" or "dry, 53 mS/cm"
const inShort = ({ kind, steps, slope }) => [steps.map(s => solution(kind, s.value)).join(', '),
  slopes(slope).map(([, v]) => v).join(' / ')].filter(Boolean).join(' · ');

export function Probe() {
  const s = useStore();
  const pro = usePrefs().mode === 'pro';
  const probe = s.meter?.probe;
  // the details are not among the live values: they change with these
  const changes = JSON.stringify([probe?.kind, probe?.condition, probe?.calibration]);
  useEffect(() => { loadDetails(); }, [changes]);
  if (!s.info || !probe || !s.config || !s.details) return html`<div class="empty">…</div>`;
  const { temperature } = s.meter, { compensation: comp, calibration } = probe, { calibrations } = s.details;
  const temp = kindOf(s) === 'temp';
  return html`<div class="page-head"><h1>${t('nav.home')}</h1></div>
    <div class="grid meter pair">
      ${!temp && html`<${Reading} cls="water" state=${probe.state} ...${probeValue(s)} hint=${probeHint(s)}
        facts=${pro && comp && [[t('pb.with'), t('pb.' + comp.source, { v: digits(comp.celsius, 1) })], [t('pb.ezo'), probe.firmware]]}/>`}
      ${(temp || s.config.temperature_source === 'sensor') && html`<${Reading} cls="warmth" state=${temperature.state} title=${t('m.temperature')}
        text=${digits(temperature.celsius, 1)} unit=${temperature.celsius === null ? '' : '°C'} hint=${temperatureHint(temperature)}
        facts=${pro && temperature.ohms !== null && [[t('pb.ohms'), digits(temperature.ohms, 1) + ' Ω']]}/>`}
    </div>
    ${calibration && html`<div class="grid meter pair">
      <${Condition} s=${s} pro=${pro}/>
      ${pro && calibrations.length > 0 && html`<section class="card">
        <h2>${t('pb.earlier')}</h2>
        <${Facts} rows=${calibrations.map(c => [date(c.calibrated_at), inShort(c)])}/>
      </section>`}
    </div>`}`;
}
