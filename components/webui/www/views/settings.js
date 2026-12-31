// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Settings of the probe, on its page: the water of the tank, where its temperature comes from, and when it
// has to be calibrated again. A device that measures only the temperature has none.
import { useState } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { Amount, parseNum, SaveBar, Seg, useDraft, useMsg } from 'lgal/lib/ui.js';
import { saveConfig } from '../lib/data.js';
import { Water } from '../lib/parts.js';
import { digits, kindOf } from '../lib/readings.js';

add({
  en: {
    'me.title': 'Settings',
    'me.water.ph': 'It decides which solutions are needed for calibrating.',
    'me.water.ec': 'It decides which solution is needed for calibrating, and whether the salinity or only the conductivity is shown.',
    'me.source': 'Temperature of the water', 'me.sensor': 'from the sensor', 'me.fixed': 'fixed value', 'me.celsius': 'Fixed temperature',
    'me.source.h': 'The reading of the probe depends on it. A fixed value is meant for a device without a temperature sensor.',
    'me.remind': 'Reminder to calibrate', 'me.never': 'never', 'me.months': '{n} months',
    'me.remind.h': 'This page, the display and Home Assistant show when the next calibration is due.',
    'me.saved': 'Settings saved.',
  },
});

const kMonths = [0, 6, 12, 24];

const draftOf = c => ({ water: c.water, source: c.temperature_source, celsius: digits(c.fixed_celsius, 0, 2), months: c.remind_months });

export function Settings({ s }) {
  const { config } = s, ec = kindOf(s) === 'ec';
  const [d, setD] = useDraft(draftOf(config), [config]);
  const [busy, setBusy] = useState(false);
  const msg = useMsg();
  const set = patch => setD(o => ({ ...o, ...patch }));
  const saved = draftOf(config), dirty = Object.keys(d).some(k => d[k] !== saved[k]);
  const fixed = d.source === 'fixed';
  const months = [...new Set([...kMonths, saved.months])].sort((a, b) => a - b);  // the API takes others as well
  const submit = async e => {
    e.preventDefault();
    const celsius = parseNum(d.celsius);
    if (fixed && !(celsius <= 50)) { msg.err(t('ce.celsius')); return; }
    setBusy(true);
    try {
      await saveConfig({ water: d.water, temperature_source: d.source, ...(fixed && { fixed_celsius: celsius }), remind_months: d.months });
      msg.ok(t('me.saved'));
    } catch (x) {
      msg.err(x);
    }
    setBusy(false);
  };
  return html`<form class="card probe-settings" novalidate onSubmit=${submit}>
    <h2>${t('me.title')}</h2>
    <${Water} value=${d.water} onChange=${water => set({ water })} hint=${t(ec ? 'me.water.ec' : 'me.water.ph')}/>
    <div class="field"><span class="lbl">${t('me.source')}</span>
      <${Seg} value=${d.source} onChange=${source => set({ source })} options=${[['sensor', t('me.sensor')], ['fixed', t('me.fixed')]]}/>
      <p class="small mut">${t('me.source.h')}</p></div>
    ${fixed && html`<div class="field"><label for="me-celsius">${t('me.celsius')}</label>
      <${Amount} id="me-celsius" value=${d.celsius} unit="°C" onInput=${celsius => set({ celsius })}/></div>`}
    ${!ec && html`<div class="field"><span class="lbl">${t('me.remind')}</span>
      <${Seg} value=${d.months} onChange=${v => set({ months: v })}
        options=${months.map((n, i) => [n, n === 0 ? t('me.never') : i < months.length - 1 ? n : t('me.months', { n })])}/>
      <p class="small mut">${t('me.remind.h')}</p></div>`}
    <${SaveBar} busy=${busy} dirty=${dirty} onDiscard=${() => { setD(saved); msg.clear(); }}/>
    ${msg.node}
  </form>`;
}
