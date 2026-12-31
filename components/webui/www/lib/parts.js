// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Small parts of the cards that several views show, and the frame of their dialogs.
import { useLayoutEffect, useRef, useState } from 'preact/hooks';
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

// A dialog over the page, like those of the doser. Escape closes it at any time, a click beside it only while nothing
// would be lost (loose). Afterwards the focus is back on the button that opened it.
export function Dialog({ onClose, loose, children }) {
  const [opener] = useState(() => document.activeElement);
  useLayoutEffect(() => {
    const esc = e => { if (e.key === 'Escape') onClose(); };
    addEventListener('keydown', esc);
    return () => { removeEventListener('keydown', esc); opener?.focus(); };
  }, []);
  return html`<div class="overlay meter" onClick=${e => { if (e.target === e.currentTarget && loose) onClose(); }}>${children}</div>`;
}

// What a dialog shows at one step. The button that led to it is gone, so its title gets the focus: at once, a moment
// later it could take it away from a field in which somebody types already
export function Step({ title, chip, onNext, children }) {
  const form = useRef(null);
  useLayoutEffect(() => form.current.querySelector('h2').focus(), []);
  return html`<form class="card dialog" role="dialog" aria-modal="true" aria-labelledby="step-title" novalidate ref=${form}
    onSubmit=${e => { e.preventDefault(); onNext(); }}>
    <${Head} id="step-title" title=${title} chip=${chip}/>${children}</form>`;
}

// Choice of the water of the tank
export function Water({ value, onChange, hint }) {
  return html`<div class="field"><span class="lbl">${t('wa.water')}</span>
    <${Seg} value=${value} onChange=${onChange} options=${[['sea', t('wa.sea')], ['fresh', t('wa.fresh')]]}/>
    ${hint && html`<p class="small mut">${hint}</p>`}</div>`;
}
