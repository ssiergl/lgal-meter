// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The history (docs/technical.md 7.4): the readings as charts and as a table, and in the pro view what has
// happened and the export.
import { useEffect, useRef, useState } from 'preact/hooks';
import { api, qs } from 'lgal/lib/api.js';
import { html } from 'lgal/lib/html.js';
import { add, errText, getLang, t } from 'lgal/lib/i18n.js';
import { hourCycle, usePrefs } from 'lgal/lib/prefs.js';
import { useStore } from 'lgal/lib/store.js';
import { Seg } from 'lgal/lib/ui.js';
import { Chart } from '../lib/chart.js';
import { addDays, dayOf, kKeepDays, rangeOf, summary, usePast } from '../lib/past.js';
import { digits, kLimits, limitOfProbe, limitsOf } from '../lib/readings.js';

add({
  en: {
    'nav.history': 'History',
    'hi.values': 'Readings', 'hi.day': '24 h', 'hi.days': '{n} days', 'hi.custom': 'Period', 'hi.from': 'From', 'hi.to': 'To',
    'hi.hover': 'Point at or tap a chart for the values of a moment.', 'hi.band': 'The line is the mean, the area around it goes from the lowest to the highest value.',
    'hi.calibrated': 'Dot under the axis: the probe was calibrated.', 'hi.keep': 'Kept for {n} days.',
    'hi.none': 'Nothing was measured in this period.', 'hi.notime': 'Without a valid time the device does not keep any values.',
    'hi.table': 'Show as table', 'hi.date': 'Day', 'hi.time': 'Time', 'hi.low': 'lowest', 'hi.mean': 'mean', 'hi.high': 'highest',
    'hi.events': 'Events', 'hi.all': 'All', 'hi.more': 'Load more', 'hi.csv': 'CSV export', 'hi.quiet': 'No events in this period.',
    // kinds of events, for the filter
    'hk.alarm': 'Alarms', 'hk.calibration': 'Calibration', 'hk.settings': 'Settings', 'hk.system': 'Device',
    // what has happened
    'ev.alarm': 'Alarm', 'ev.warning': 'Warning', 'ev.over': 'Over', 'ev.calibration': 'Calibrated', 'ev.cleared': 'Calibration deleted',
    'ev.restored': 'Old calibration given back', 'ev.adjusted': 'Temperature adjusted', 'ev.unadjusted': 'Adjustment of the temperature deleted', 'ev.start': 'Started', 'ev.updated': 'Firmware updated', 'ev.settings': 'Settings changed', 'ev.network': 'Network changed',
    'ev.mqtt': 'MQTT changed', 'ev.time_set': 'Time set', 'ev.password': 'Password changed', 'ev.key_added': 'API key added', 'ev.key_removed': 'API key deleted',
    // and more about it
    'ew.supply_low': 'Supply voltage too low', 'ew.supply_missing': 'No supply voltage', 'ew.rtc_fault': 'Clock module does not answer', 'ew.time_invalid': 'No valid time',
    'ew.language': 'Language', 'ew.time': 'Time zone / time server', 'ew.led': 'Status LED', 'ew.display': 'Display', 'ew.name': 'Device name', 'ew.measuring': 'Probe', 'ew.limits': 'Limits',
    'ew.power_on': 'Power on', 'ew.restart': 'Restart', 'ew.crash': 'After a crash', 'ew.power_low': 'After a voltage dip',
    'eb.browser': 'Browser', 'eb.api_key': 'API key',
  },
});

const kPage = 50;

// The last day, some days with today, or a period of whole days that the device still has
function Period({ value, onChange, keep }) {
  const custom = typeof value === 'object', today = dayOf(), first = addDays(today, 1 - keep);
  const within = day => (day < first ? first : day > today ? today : day);
  // it begins with what was shown so far; 24 hours are of two days
  const pick = v => onChange(v !== 'custom' ? v : custom ? value : { from: addDays(today, 1 - Math.max(value, 2)), to: today });
  // a date that is typed in part is empty
  const set = (side, day) => {
    if (!day) return;
    const v = within(day);
    onChange(side === 'from' ? { from: v, to: value.to < v ? v : value.to } : { from: value.from > v ? v : value.from, to: v });
  };
  return html`<div class="period">
    <${Seg} value=${custom ? 'custom' : value} onChange=${pick}
      options=${[[1, t('hi.day')], [7, t('hi.days', { n: 7 })], [30, t('hi.days', { n: 30 })], ['custom', t('hi.custom')]]}/>
    ${custom && html`<div class="period-dates">
      <label>${t('hi.from')}<input type="date" min=${first} max=${value.to} value=${value.from} onChange=${e => set('from', e.target.value)}/></label>
      <label>${t('hi.to')}<input type="date" min=${value.from} max=${today} value=${value.to} onChange=${e => set('to', e.target.value)}/></label>
    </div>`}
  </div>`;
}

// The charts as numbers: a row for each day, the newest first, or for each hour of a single one
function Table({ data, keys }) {
  const hourly = data.count * data.step <= 1500;  // minutes, a day can have 25 hours
  const name = utc => (hourly ? new Date(utc * 1000).toLocaleString(getLang(), { weekday: 'short', hour: '2-digit', minute: '2-digit', ...hourCycle() })
    : new Date(utc * 1000).toLocaleDateString(getLang(), { weekday: 'short', day: '2-digit', month: '2-digit' }));
  return html`<details class="hc-table"><summary class="small">${t('hi.table')}</summary>
    <div class="scroll" tabindex="0"><table class="num small">
      <thead>
        <tr><td></td>${keys.map(k => html`<th colspan="3" scope="colgroup">${t('m.' + kLimits[k].name)}${k === 'ph' ? '' : ` (${kLimits[k].unit})`}</th>`)}</tr>
        <tr><th>${t(hourly ? 'hi.time' : 'hi.date')}</th>${keys.map(() => ['low', 'mean', 'high'].map(c => html`<th>${t('hi.' + c)}</th>`))}</tr>
      </thead>
      <tbody>${summary(data, keys, hourly).reverse().map(([utc, row]) => html`<tr><td>${name(utc)}</td>
        ${keys.map(k => [1, 0, 2].map(i => html`<td>${row[k] ? digits(row[k][i], kLimits[k].shown) : '–'}</td>`))}</tr>`)}</tbody>
    </table></div>
  </details>`;
}

function Values({ s, period, pro }) {
  const { data, error } = usePast(period);
  const [at, setAt] = useState(-1);
  useEffect(() => { setAt(-1); }, [data?.from, data?.step]);
  const own = limitOfProbe(s), keys = data ? [own, 'celsius'].filter(k => data[k]) : [];
  const marks = own && s.details ? s.details.calibrations.map(c => c.calibrated_at).filter(Boolean) : [];
  const { from, to } = rangeOf(period);
  return html`<section class="card">
    <div class="row between"><h2>${t('hi.values')}</h2>
      ${pro && html`<a class="btn sec" href=${'api/v1/meter/history.csv?' + qs({ from, to })} download>${t('hi.csv')}</a>`}</div>
    ${error && html`<p class="msg err">${errText(error)}</p>`}
    ${!data ? !error && html`<p class="mut">…</p>` : !keys.length ? html`<p class="mut">${t('hi.none')}</p>` : html`
      <div class="hc-grid">${keys.map(k => html`<${Chart} key=${k} data=${data} value=${k} limits=${s.config.limits[k]}
        limitText=${limitsOf(s, k === own ? 'probe' : 'temperature').range} marks=${k === own ? marks : []} at=${at < data.count ? at : -1} onPoint=${setAt}/>`)}</div>
      <p class="small mut">${t('hi.hover')} ${t('hi.band')} ${marks.some(m => m >= data.from) ? t('hi.calibrated') + ' ' : ''}${t('hi.keep', { n: data.keep_days })}</p>
      <${Table} data=${data} keys=${keys}/>`}
    ${!s.timeValid && html`<p class="small warn">${t('hi.notime')}</p>`}
  </section>`;
}

// "ph_low" -> "pH: Too low", "probe_no_ezo" -> "Probe: No EZO"
function condition(code) {
  const [, name, state] = /^(ph|salinity|conductivity|temperature|probe)_(.+)$/.exec(code) || [];
  return name ? `${t('m.' + name)}: ${t((['low', 'high'].includes(state) ? 'lm.' : 'st.') + state)}` : t('ew.' + code);
}
function more({ kind, code, what }) {
  if (!what) return '';
  if (code === 'updated') return what.replace('/', ' → ');
  return kind === 'alarm' ? condition(what) : t((kind === 'calibration' ? 'pr.' : 'ew.') + what);
}
const colour = { alarm: 'err', warning: 'warn', over: 'ok' };

function Events({ period }) {
  const [kind, setKind] = useState('');
  const [list, setList] = useState(null);  // { events, more, to }
  const [error, setError] = useState(null);
  const last = useRef(0);  // answers can overtake each other: only the one to the last request counts
  const load = async old => {
    const n = ++last.current, range = rangeOf(period), to = old ? old.to : range.to;  // what is new meanwhile does not move the pages
    try {
      const got = await api('GET', 'api/v1/meter/events?' + qs({ from: range.from, to, kind: kind || null, limit: kPage, offset: old ? old.events.length : 0 }));
      if (n !== last.current) return;
      setList({ events: [...(old ? old.events : []), ...got.events], more: got.more, to });
      setError(null);
    } catch (e) {
      if (n === last.current) setError(e);
    }
  };
  useEffect(() => { setList(null); load(null); }, [kind, JSON.stringify(period)]);
  const time = utc => new Date(utc * 1000).toLocaleString(getLang(), { day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit', ...hourCycle() });
  return html`<section class="card">
    <div class="row between"><h2>${t('hi.events')}</h2>
      <select class="small" value=${kind} onChange=${e => setKind(e.target.value)} aria-label=${t('hi.events')}>
        <option value="">${t('hi.all')}</option>
        ${['alarm', 'calibration', 'settings', 'system'].map(k => html`<option value=${k}>${t('hk.' + k)}</option>`)}
      </select></div>
    ${error && html`<p class="msg err">${errText(error)}</p>`}
    ${!list ? !error && html`<p class="mut">…</p>` : !list.events.length ? html`<p class="mut">${t('hi.quiet')}</p>` : html`
      <ul class="hi-list">${list.events.map(e => html`<li>
        <span class="hi-t num small mut">${time(e.utc)}</span>
        <span class=${'hi-k ' + (colour[e.code] || '')}>${t('ev.' + e.code)}</span>
        <span class="hi-d">${more(e)}</span>
        <span class="hi-c small mut">${e.by === 'device' ? '' : t('eb.' + e.by)}</span>
      </li>`)}</ul>`}
    ${list?.more && html`<button type="button" class="sec" onClick=${() => load(list)}>${t('hi.more')}</button>`}
  </section>`;
}

export function History() {
  const s = useStore();
  const pro = usePrefs().mode === 'pro';
  const [period, setPeriod] = useState(1);
  if (!s.info || !s.meter || !s.config) return html`<div class="empty">…</div>`;
  return html`<div class="page-head hi-head"><h1>${t('nav.history')}</h1><span class="spacer"></span>
      <${Period} value=${period} onChange=${setPeriod} keep=${kKeepDays}/></div>
    <div class="grid meter">
      <${Values} s=${s} period=${period} pro=${pro}/>
      ${pro && html`<${Events} period=${period}/>`}
    </div>`;
}
