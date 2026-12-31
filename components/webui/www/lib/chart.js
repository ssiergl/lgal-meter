// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The charts of the history: one value over the time, with its limits.
import { useEffect, useRef, useState } from 'preact/hooks';
import { html } from 'lgal/lib/html.js';
import { add, getLang, t } from 'lgal/lib/i18n.js';
import { hourCycle, hourLabel } from 'lgal/lib/prefs.js';
import { extent, paths, usePast } from './past.js';
import { digits, kLimits } from './readings.js';

add({
  en: {
    'ch.range': '{v} ({low} to {high})', 'ch.none': 'no value',
    'ch.day': '24 h: {low} to {high}',
  },
});

const kFrame = { l: 46, r: 8, t: 10, b: 28 }, kHeight = 132;  // px

const text = (key, v) => digits(v, kLimits[key].shown);

// Width of an element in CSS pixels, also after it has changed
function useWidth() {
  const ref = useRef(null);
  const [width, setWidth] = useState(0);
  useEffect(() => {
    const o = new ResizeObserver(([e]) => setWidth(Math.floor(e.contentRect.width)));
    o.observe(ref.current);
    return () => o.disconnect();
  }, []);
  return [ref, width];
}

// An axis from low to high, or a little more, so that it has clean numbers: { low, high, ticks, digits }. It spans
// at least so much that the noise of a value does not look like a change.
function axis([low, high], span) {
  const more = Math.max(0, span - (high - low)) / 2;
  const lo = Math.max(0, low - more), hi = high + more, raw = (hi - lo) / 3;
  const size = 10 ** Math.floor(Math.log10(raw)), step = [1, 2, 5, 10].map(f => f * size).find(s => s >= raw * 0.999);
  const first = Math.floor(lo / step + 1e-6), last = Math.ceil(hi / step - 1e-6);
  return {
    low: first * step, high: last * step, digits: Math.max(0, -Math.floor(Math.log10(step) + 1e-6)),
    ticks: Array.from({ length: last - first + 1 }, (_, i) => (first + i) * step),
  };
}

// Labels below the chart, each with its time: full hours, or days when it is longer than two
function times(from, to, width) {
  const most = Math.max(2, Math.floor(width / 56)), hours = (to - from) / 3600, out = [];
  const label = (d, options) => out.push([d.getTime() / 1000, d.toLocaleDateString(getLang(), options)]);
  const d = new Date(to * 1000);
  if (hours <= 48) {
    const every = [1, 2, 3, 4, 6, 12, 24].find(h => hours / h <= most) || 24;
    for (d.setHours(d.getHours() - d.getHours() % every, 0, 0, 0); d.getTime() / 1000 >= from; d.setHours(d.getHours() - every)) {
      if (d.getHours()) out.push([d.getTime() / 1000, hourLabel(d.getHours())]);
      else label(d, { weekday: 'short' });
    }
    return out;
  }
  const days = hours / 24, week = days <= 8.1, least = Math.ceil(days / most), every = !week && least > 3 ? Math.ceil(least / 7) * 7 : least;
  for (d.setHours(0, 0, 0, 0); d.getTime() / 1000 >= from; d.setDate(d.getDate() - every)) {
    label(d, week ? { weekday: 'short' } : { day: '2-digit', month: '2-digit' });
  }
  return out;
}

// The time of a step: "Thu, 12/31, 14:35", with its end when it is an hour or longer
export function stepText(data, k) {
  const at = utc => new Date(utc * 1000), start = data.from + k * data.step * 60, clock = { hour: '2-digit', minute: '2-digit', ...hourCycle() };
  const day = at(start).toLocaleString(getLang(), { weekday: 'short', day: '2-digit', month: '2-digit', ...clock });
  return data.step < 60 ? day : `${day} – ${at(start + data.step * 60).toLocaleTimeString(getLang(), clock)}`;
}

// One value. limits: { low, high } and as text; at: the step that is pointed at, -1 = none, all charts of a page have
// the same; marks: times below the axis
export function Chart({ data, value, limits, limitText, marks = [], at, onPoint }) {
  const [ref, width] = useWidth();
  const { name, unit } = kLimits[value], points = data[value], [low, high] = extent(points);
  const y = axis([low, high], kLimits[value].span(high));
  const inner = Math.max(width - kFrame.l - kFrame.r, 1), base = kFrame.t + kHeight, to = data.from + data.count * data.step * 60;
  const xAt = utc => kFrame.l + inner * (utc - data.from) / (to - data.from), xOf = k => kFrame.l + inner * (k + 0.5) / data.count;
  const yOf = v => base - kHeight * (v - y.low) / (y.high - y.low);
  const { line, band } = paths(points, xOf, yOf);
  const lines = ['low', 'high'].map(side => limits[side]).filter(v => v !== null && v > y.low && v < y.high);
  const point = at >= 0 ? points[at] : null;
  const read = at < 0 ? '' : `${stepText(data, at)}: ${point ? t('ch.range', { v: text(value, point[0]) + ' ' + unit, low: text(value, point[1]), high: text(value, point[2]) }) : t('ch.none')}`;
  const move = e => {
    const k = Math.floor((e.clientX - e.currentTarget.getBoundingClientRect().left - kFrame.l) / inner * data.count);
    onPoint(k >= 0 && k < data.count ? k : -1);
  };
  const title = `${t('m.' + name)}${unit === 'pH' ? '' : ` (${unit})`}`;
  return html`<div class=${'hc ' + (value === 'celsius' ? 'warmth' : 'water')}>
    <div class="hc-head"><i class="sw"></i><b>${title}</b>
      ${limitText && html`<span class="hc-limits small mut"><i></i>${t('lm.range')} ${limitText}</span>`}</div>
    <p class="hc-read small num">${read}</p>
    <div class="hc-plot" ref=${ref} style=${{ height: base + kFrame.b + 'px' }}>
      ${width > 0 && html`<svg width=${width} height=${base + kFrame.b} role="img" aria-label=${`${title}: ${t('lm.both', { low: text(value, low), high: text(value, high) })}`}
          onPointerMove=${move} onPointerDown=${move} onPointerLeave=${() => onPoint(-1)}>
        ${y.ticks.map((v, i) => html`<line class=${i ? 'hc-grid-l' : 'hc-base'} x1=${kFrame.l} x2=${width - kFrame.r} y1=${yOf(v)} y2=${yOf(v)}/>
          <text class="hc-y" x=${kFrame.l - 6} y=${yOf(v)}>${digits(v, y.digits)}</text>`)}
        ${lines.map(v => html`<line class="hc-limit" x1=${kFrame.l} x2=${width - kFrame.r} y1=${yOf(v)} y2=${yOf(v)}/>`)}
        <path class="hc-area" d=${band}/><path class="hc-line" d=${line}/>
        ${at >= 0 && html`<line class="hc-cross" x1=${xOf(at)} x2=${xOf(at)} y1=${kFrame.t} y2=${base}/>`}
        ${point && html`<circle class="hc-dot" cx=${xOf(at)} cy=${yOf(point[0])} r="4.5"/>`}
        ${marks.filter(utc => utc >= data.from && utc < to).map(utc => html`<circle class="hc-mark" cx=${xAt(utc)} cy=${base + 6} r="3.5"/>`)}
        ${times(data.from, to, inner).map(([utc, s]) => {
          const x = xAt(utc);
          return html`<line class="hc-tick" x1=${x} x2=${x} y1=${base} y2=${base + 3}/>
            <text x=${x} y=${base + 21} text-anchor=${x + 20 > width ? 'end' : x - 20 < 0 ? 'start' : 'middle'}>${s}</text>`;
        })}
      </svg>`}
    </div>
  </div>`;
}

// The last 24 hours of a value in a few lines, without an axis: it leads to the history
export function LastDay({ value }) {
  const { data } = usePast(1, 15);
  const points = data?.[value], both = points && extent(points);
  if (!both) return null;
  const y = axis(both, kLimits[value].span(both[1])), { line, band } = paths(points, k => k + 0.5, v => 40 - 38 * (v - y.low) / (y.high - y.low));
  return html`<a class="day" href="#/history">
    <svg viewBox=${`0 0 ${data.count} 42`} preserveAspectRatio="none" aria-hidden="true"><path class="hc-area" d=${band}/><path class="hc-line" d=${line}/></svg>
    <span class="small">${t('ch.day', { low: text(value, both[0]), high: text(value, both[1]) })}</span>
  </a>`;
}
