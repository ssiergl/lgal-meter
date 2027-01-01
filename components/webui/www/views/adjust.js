// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Adjusting the temperature to a reference thermometer (docs/technical.md 7.5), in a dialog.
import { useState } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { Amount, parseNum, useMsg } from 'lgal/lib/ui.js';
import { adjust } from '../lib/data.js';
import { Dialog, Facts, Step } from '../lib/parts.js';
import { date, digits, temperatureHint } from '../lib/readings.js';

add({
  en: {
    'ad.open': 'Adjust', 'ad.title': 'Adjust the temperature',
    'ad.do': 'Hold the sensor and a reference thermometer close together in the same water, and wait until both stand still.',
    'ad.shown': 'The meter shows', 'ad.actual': 'The reference thermometer shows',
    'ad.adjusted': 'Adjusted', 'ad.when': '{d} on {date}',
    'ad.delete': 'Delete adjustment',
    'ad.range': 'Temperature: 0 to 50 °C',
    'ad.far': 'More than 5 °C off: something is wrong with the sensor or the thermometer',
  },
});

// By how much it is adjusted: "+0.17 °C"
export const adjustedBy = ({ offset }) => `${offset < 0 ? '' : '+'}${digits(offset, 2)} °C`;

export function Adjusting({ s, onClose }) {
  const { temperature } = s.meter, { offset, adjusted_at: when } = s.adjusted;
  const [actual, setActual] = useState('');
  const [busy, setBusy] = useState(false);
  const msg = useMsg();
  const send = async wanted => {
    setBusy(true);
    try {
      await adjust(wanted);
      onClose();
    } catch (e) {
      msg.err(e);
      setBusy(false);
    }
  };
  const next = () => {
    const v = parseNum(actual), by = Math.round((v - temperature.measured) * 100) / 100;
    if (!(v >= 0 && v <= 50)) msg.err(t('ad.range'));
    else if (Math.abs(by) > 5) msg.err(t('ad.far'));
    else send(by);
  };
  const there = temperature.measured !== null;
  return html`<${Dialog} onClose=${onClose} loose=${!actual}><${Step} title=${t('ad.title')} onNext=${next}>
    <p>${t('ad.do')}</p>
    <div class="field"><span class="lbl">${t('ad.shown')}</span>
      <p class="big num">${digits(temperature.celsius, 2)}<span class="unit"> ${there && '°C'}</span></p></div>
    ${!there && html`<p class="small warn">${temperatureHint(temperature)}</p>`}
    ${offset !== null && html`<${Facts} rows=${[[t('ad.adjusted'), t('ad.when', { d: adjustedBy(s.adjusted), date: date(when) })]]}/>`}
    <div class="field"><label for="ad-actual">${t('ad.actual')}</label>
      <${Amount} id="ad-actual" value=${actual} unit="°C" onInput=${setActual}/></div>
    ${msg.node}
    <div class="row end">
      <button type="button" class="sec" disabled=${busy} onClick=${onClose}>${t('ui.cancel')}</button>
      ${offset !== null && html`<button type="button" class="sec" disabled=${busy} onClick=${() => send(null)}>${t('ad.delete')}</button>`}
      <button type="submit" disabled=${busy || !there || !actual.trim()}>${t('ad.open')}</button>
    </div>
  </${Step}></${Dialog}>`;
}
