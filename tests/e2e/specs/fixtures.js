// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The set-up of the core (a mock per test, signed in, in English) and what the tests of the meter share.
import { card, expect } from '../../../components/lgal_core/tests/e2e/fixtures.js';

export * from '../../../components/lgal_core/tests/e2e/fixtures.js';

// Changes something in the mock: { probe: 'implausible' }, see tools/mock/meter.py
export async function change(page, what) {
  expect((await page.request.post('mock/meter', { data: what })).ok()).toBe(true);
}

// The state in the corner of a card
export const chip = (page, title) => card(page, title).locator('.chip');
