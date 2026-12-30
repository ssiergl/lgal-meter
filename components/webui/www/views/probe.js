// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The page of the meter: the readings, and how the probe is. One device has one probe, so everything is here.
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { usePrefs } from 'lgal/lib/prefs.js';
import { useStore } from 'lgal/lib/store.js';
import { calibrationDates, Facts, Head } from '../lib/parts.js';
import { digits, kindOf, probeHint, probeValue, rating, stateChip, temperatureHint } from '../lib/readings.js';

add({
  en: {
    'pb.with': 'Calculated with', 'pb.sensor': '{v} °C from the sensor', 'pb.last': '{v} °C, last value of the sensor', 'pb.fixed': '{v} °C, fixed value',
    'pb.ezo': 'EZO firmware', 'pb.ohms': 'Resistance',
    'pb.condition': 'Condition',
  },
});

function Reading({ cls, title, state, text, unit, more, hint, facts }) {
  return html`<section class=${'card reading ' + cls}>
    <${Head} title=${title} chip=${stateChip(state)}/>
    <p class="big num">${text}${unit && html`<span class="unit"> ${unit}</span>`}</p>
    ${more && html`<p class="small mut">${more}</p>`}
    ${hint && html`<p class="small">${hint}</p>`}
    ${facts && html`<${Facts} rows=${facts}/>`}
  </section>`;
}

export function Probe() {
  const s = useStore();
  const pro = usePrefs().mode === 'pro';
  if (!s.info || !s.meter || !s.config) return html`<div class="empty">…</div>`;
  const { probe, temperature } = s.meter;
  const temp = kindOf(s) === 'temp';
  const { calibration, compensation: comp } = probe;
  return html`<div class="page-head"><h1>${t('nav.home')}</h1></div>
    <div class="grid readings">
      ${!temp && html`<${Reading} cls="water" state=${probe.state} ...${probeValue(s)} hint=${probeHint(s)}
        facts=${pro && comp && [[t('pb.with'), t('pb.' + comp.source, { v: digits(comp.celsius, 1) })], [t('pb.ezo'), probe.firmware]]}/>`}
      ${(temp || s.config.temperature_source === 'sensor') && html`<${Reading} cls="warmth" state=${temperature.state} title=${t('m.temperature')}
        text=${digits(temperature.celsius, 1)} unit=${temperature.celsius === null ? '' : '°C'} hint=${temperatureHint(temperature)}
        facts=${pro && temperature.ohms !== null && [[t('pb.ohms'), digits(temperature.ohms, 1) + ' Ω']]}/>`}
      ${calibration && html`<section class="card wide">
        <${Head} title=${t('pb.condition')} chip=${rating(probe)}/>
        ${calibration.points > 0 && html`<${Facts} rows=${calibrationDates(calibration)}/>`}
      </section>`}
    </div>`;
}
