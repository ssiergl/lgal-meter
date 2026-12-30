// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Small parts of the cards that several views show.
import { html } from 'lgal/lib/html.js';
import { add, t } from 'lgal/lib/i18n.js';
import { date } from './readings.js';

add({ en: { 'pr.at': 'Calibrated on', 'pr.due_at': 'Due again on', 'pr.due': '{d} – due now' } });

// Title of a card with a state or a rating in its corner
export function Head({ title, chip }) {
  return html`<div class="row between"><h2>${title}</h2><span class=${'chip ' + chip.cls}>${chip.text}</span></div>`;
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
