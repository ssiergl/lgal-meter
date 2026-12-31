// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// What the device has kept (docs/technical.md 7.4): asking for it, and how a chart shows it.
import { useEffect, useState } from 'preact/hooks';
import { api, every, qs } from 'lgal/lib/api.js';

export const kKeepDays = 90;  // until the device has said how long it keeps them
const kSteps = [1, 2, 5, 10, 15, 30, 60, 120, 240, 360, 720, 1440], kPoints = 370;  // minutes; the device gives up to 400

// Local midnight so many days after a day "2026-12-31", UTC in seconds
const midnight = (day, plus = 0) => {
  const [y, m, d] = day.split('-').map(Number);
  return new Date(y, m - 1, d + plus).getTime() / 1000;
};
export const dayOf = (utc = Date.now() / 1000) => {
  const d = new Date(utc * 1000), two = n => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${two(d.getMonth() + 1)}-${two(d.getDate())}`;
};
export const addDays = (day, n) => dayOf(midnight(day, n) + 7200);

// A period as { from, to, step }, UTC in seconds and minutes. 1 is the last 24 hours, 7 are the last days with
// today, and { from, to } are days as well
export function rangeOf(period) {
  const now = Math.ceil(Date.now() / 300000) * 300, today = dayOf();
  let from = now - 86400, to = now;
  if (period > 1) from = midnight(today, 1 - period);
  if (typeof period === 'object') [from, to] = [midnight(period.from), Math.min(now, midnight(period.to, 1))];
  return { from, to, step: kSteps.find(s => (to - from) / 60 / s <= kPoints) };
}

// The values of a period; null until they are there. They are asked for again when there can be new ones
export function usePast(period, step) {
  const [past, setPast] = useState({ data: null, error: null });
  useEffect(() => {
    let open = true;
    const get = () => api('GET', 'api/v1/meter/history?' + qs({ ...rangeOf(period), ...(step && { step }) }))
      .then(data => open && setPast({ data, error: null }), error => open && setPast(old => ({ ...old, error })));
    const end = every(Math.max(60, rangeOf(period).step * 20) * 1000, get);
    return () => { open = false; end(); };
  }, [JSON.stringify(period), step]);
  return past;
}

// Lowest and highest of all values, null without any
export function extent(points) {
  const there = points.filter(Boolean);
  return there.length ? [Math.min(...there.map(p => p[1])), Math.max(...there.map(p => p[2]))] : null;
}

// Paths of the mean and of the band between the lowest and the highest. A step without a value is a gap.
export function paths(points, x, y) {
  const at = (k, v) => `${x(k).toFixed(1)} ${y(v).toFixed(1)}`;
  let line = '', band = '';
  for (let k = 0; k < points.length; k++) {
    if (!points[k]) continue;
    let end = k;
    while (points[end + 1]) end++;
    const steps = Array.from({ length: end - k + 1 }, (_, i) => k + i);
    line += `M${steps.map(i => at(i, points[i][0])).join('L')}${end === k ? 'h.01' : ''}`;
    band += `M${steps.map(i => at(i, points[i][2])).join('L')}L${steps.reverse().map(i => at(i, points[i][1])).join('L')}Z`;
    k = end;
  }
  return { line, band };
}

// Lowest, mean and highest value of each day, or of each hour: [[UTC of its first step, { ph: [mean, low, high] }], …]
export function summary(data, keys, hourly) {
  const groups = new Map();
  for (let k = 0; k < data.count; k++) {
    const middle = new Date((data.from + (k + 0.5) * data.step * 60) * 1000);  // a step may begin before midnight
    if (hourly) middle.setMinutes(0, 0, 0);
    else middle.setHours(12, 0, 0, 0);
    const id = middle.getTime() / 1000;
    if (!groups.has(id)) groups.set(id, []);
    groups.get(id).push(k);
  }
  return [...groups].map(([utc, steps]) => [utc, Object.fromEntries(keys.map(key => {
    const there = steps.map(k => data[key][k]).filter(Boolean);
    return [key, there.length ? [there.reduce((sum, p) => sum + p[0], 0) / there.length, ...extent(there)] : null];
  }))]);
}
