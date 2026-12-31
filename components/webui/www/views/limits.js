// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The limits of the values (docs/technical.md 7.4), on the page of the probe
import { useState } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { Amount, parseNum, SaveBar, useDraft, useMsg } from 'lgal/lib/ui.js';
import { saveConfig } from '../lib/data.js';
import { digits, kLimits, limited } from '../lib/readings.js';

add({
  en: {
    'li.title': 'Limits',
    'li.hint': 'When a value is beyond its limit for a minute, the light blinks red, the display shows it and Home Assistant gets an alarm. An empty field is no limit.',
    'li.low': '{v}, at least', 'li.high': '{v}, at most',
    'li.range': '{v}: 0 to {max}', 'li.order': '{v}: the upper limit has to be above the lower one',
    'li.saved': 'Limits saved.',
  },
});

const textOf = (key, v) => (v === null ? '' : digits(v, 0, kLimits[key].digits));
const draftOf = (keys, limits) => Object.fromEntries(keys.flatMap(k => ['low', 'high'].map(side => [`${k}.${side}`, textOf(k, limits[k][side])])));

function Form({ keys, limits }) {
  const [d, setD] = useDraft(draftOf(keys, limits), [limits, keys.join()]);
  const [busy, setBusy] = useState(false);
  const msg = useMsg();
  const saved = draftOf(keys, limits), dirty = Object.keys(saved).some(k => d[k] !== saved[k]);
  const submit = async e => {
    e.preventDefault();
    const wanted = {};
    for (const k of keys) {
      const v = t('m.' + kLimits[k].name), { max } = kLimits[k];
      const [low, high] = ['low', 'high'].map(side => (d[`${k}.${side}`].trim() ? parseNum(d[`${k}.${side}`]) : null));
      if ([low, high].some(x => x !== null && !(x >= 0 && x <= max))) { msg.err(t('li.range', { v, max })); return; }
      if (low !== null && high !== null && low >= high) { msg.err(t('li.order', { v })); return; }
      wanted[k] = { low, high };
    }
    setBusy(true);
    try {
      await saveConfig({ limits: wanted });
      msg.ok(t('li.saved'));
    } catch (x) {
      msg.err(x);
    }
    setBusy(false);
  };
  const field = (k, side) => html`<div class="field" key=${`${k}-${side}`}><label for=${`li-${k}-${side}`}>${t('li.' + side, { v: t('m.' + kLimits[k].name) })}</label>
    <${Amount} id=${`li-${k}-${side}`} value=${d[`${k}.${side}`]} unit=${kLimits[k].unit} onInput=${v => setD(o => ({ ...o, [`${k}.${side}`]: v }))}/></div>`;
  return html`<form class="card limits" novalidate onSubmit=${submit}>
    <h2>${t('li.title')}</h2>
    <p class="small mut">${t('li.hint')}</p>
    <div class="li-fields">${keys.map(k => [field(k, 'low'), field(k, 'high')])}</div>
    <${SaveBar} busy=${busy} dirty=${dirty} onDiscard=${() => { setD(saved); msg.clear(); }}/>
    ${msg.node}
  </form>`;
}

export function Limits({ s }) {
  const keys = limited(s);
  return keys.length > 0 && html`<${Form} keys=${keys} limits=${s.config.limits}/>`;
}
