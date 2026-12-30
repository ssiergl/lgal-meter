// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Small parts of the cards that several views show.
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { Seg } from 'lgal/lib/ui.js';
import { date, digits } from './readings.js';

add({
  en: {
    'pr.at': 'Calibrated on', 'pr.due_at': 'Due again on', 'pr.due': '{d} – due now',
    'pr.acid': 'Slope below pH 7', 'pr.base': 'Slope above pH 7', 'pr.offset': 'Offset at pH 7', 'pr.ideal': 'An ideal probe has 100 % and 0 mV.',
    'wa.water': 'Water', 'wa.sea': 'Sea water', 'wa.fresh': 'Fresh water',
  },
});

// Title of a card with a state or a rating in its corner, if there is one
export function Head({ title, chip, id }) {
  return html`<div class="row between"><h2 tabindex="-1" id=${id}>${title}</h2>${chip && html`<span class=${'chip ' + chip.cls}>${chip.text}</span>`}</div>`;
}

// Names with their values, one below the other: [[name, value, class], …]
export function Facts({ rows }) {
  return html`<dl class="stats">${rows.map(([name, value, cls]) => html`<dt>${name}</dt><dd class=${cls || ''}>${value}</dd>`)}</dl>`;
}

// Rows of Facts: when the probe was calibrated and when it is due again
export function calibrationDates({ calibrated_at, due_at, due }) {
  const rows = [[t('pr.at'), date(calibrated_at)]];
  if (due_at) rows.push([t('pr.due_at'), due ? t('pr.due', { d: date(due_at) }) : date(due_at), due && 'warn']);
  return rows;
}

// Rows of Facts: slopes of a pH probe in %, only the sides of pH 7 that were calibrated, and its offset
export const slopes = slope => [['pr.acid', slope?.acid], ['pr.base', slope?.base]].filter(([, v]) => v)
  .map(([key, v]) => [t(key), digits(v, 1) + ' %']);
export const slopeRows = slope => [...slopes(slope),
  ...((slope?.offset_mv ?? null) === null ? [] : [[t('pr.offset'), digits(slope.offset_mv, 1) + ' mV']])];

// Choice of the water of the tank
export function Water({ value, onChange, hint }) {
  return html`<div class="field"><span class="lbl">${t('wa.water')}</span>
    <${Seg} value=${value} onChange=${onChange} options=${[['sea', t('wa.sea')], ['fresh', t('wa.fresh')]]}/>
    ${hint && html`<p class="small mut">${hint}</p>`}</div>`;
}
