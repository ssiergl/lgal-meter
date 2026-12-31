// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Adjusting the temperature to a reference thermometer (docs/technical.md 7.5), in a dialog.
import { useState } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { Amount, parseNum, Seg, useMsg } from 'lgal/lib/ui.js';
import { adjust } from '../lib/data.js';
import { Dialog, Facts, Step } from '../lib/parts.js';
import { date, digits, temperatureHint } from '../lib/readings.js';

add({
  en: {
    'ad.open': 'Adjust', 'ad.title': 'Adjust the temperature',
    'ad.do': 'Hold the sensor and a reference thermometer close together in the same water, and wait until both stand still.',
    'ad.shown': 'The meter shows', 'ad.actual': 'The reference thermometer shows',
    'ad.adjusted': 'Adjusted', 'ad.at': '{d} °C at {v} °C', 'ad.when': '{d} on {date}',
    'ad.new': 'Start again', 'ad.second': 'Second point',
    'ad.one': 'One point is enough, best at the temperature of the tank. A second one can be added later: at least 10 °C warmer or colder than the first.',
    'ad.apart': 'The first point is at {v} °C, the second one has to be at least 10 °C away from it.',
    'ad.delete': 'Delete adjustment',
    'ad.range': 'Temperature: 0 to 50 °C',
    'err.too_far': 'More than 5 °C off: something is wrong with the sensor or the thermometer',
    'err.too_close': 'The two points have to be at least 10 °C apart',
    'err.points_differ': 'The two points do not fit together, please measure again',
  },
});

// By how much it is adjusted: "+0.17 °C", or for two points "+0.10 °C at 10 °C, +0.50 °C at 30 °C"; '' = not at all
export function adjustedBy({ points }) {
  const by = p => (p.actual >= p.measured ? '+' : '') + digits(p.actual - p.measured, 2);
  return points.length === 1 ? by(points[0]) + ' °C' : points.map(p => t('ad.at', { d: by(p), v: digits(p.actual, 0) })).join(', ');
}

export function Adjusting({ s, pro, onClose }) {
  const { temperature } = s.meter, { points, adjusted_at: when } = s.adjusted;
  const alone = pro && points.length === 1;  // a second point can be added
  const [second, setSecond] = useState(alone && Math.abs(temperature.measured - points[0].measured) >= 10);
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
    const v = Math.round(parseNum(actual) * 100) / 100;
    if (!(v >= 0 && v <= 50)) { msg.err(t('ad.range')); return; }
    send([...(alone && second ? points : []), { measured: temperature.measured, actual: v }]);
  };
  const there = temperature.measured !== null;
  return html`<${Dialog} onClose=${onClose} loose=${!actual}><${Step} title=${t('ad.title')} onNext=${next}>
    <p>${t('ad.do')}</p>
    <div class="field"><span class="lbl">${t('ad.shown')}</span>
      <p class="big num">${digits(temperature.celsius, 2)}<span class="unit"> ${there && '°C'}</span></p></div>
    ${!there && html`<p class="small warn">${temperatureHint(temperature)}</p>`}
    ${points.length > 0 && html`<${Facts} rows=${[[t('ad.adjusted'), t('ad.when', { d: adjustedBy(s.adjusted), date: date(when) })]]}/>`}
    ${alone && html`<${Seg} value=${second} onChange=${setSecond} options=${[[false, t('ad.new')], [true, t('ad.second')]]}/>`}
    ${pro && html`<p class="small mut">${alone && second ? t('ad.apart', { v: digits(points[0].actual, 0, 1) }) : t('ad.one')}</p>`}
    <div class="field"><label for="ad-actual">${t('ad.actual')}</label>
      <${Amount} id="ad-actual" value=${actual} unit="°C" onInput=${setActual}/></div>
    ${msg.node}
    <div class="row end">
      <button type="button" class="sec" disabled=${busy} onClick=${onClose}>${t('ui.cancel')}</button>
      ${points.length > 0 && html`<button type="button" class="sec" disabled=${busy} onClick=${() => send([])}>${t('ad.delete')}</button>`}
      <button type="submit" disabled=${busy || !there || !actual.trim()}>${t('ad.open')}</button>
    </div>
  </${Step}></${Dialog}>`;
}
