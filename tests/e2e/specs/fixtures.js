// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The set-up of the core (a mock per test, signed in, in English) and what the tests of the meter share.
import { card, expect } from '../../../components/lgal_core/tests/e2e/fixtures.js';

export * from '../../../components/lgal_core/tests/e2e/fixtures.js';

// Changes something in the mock: { probe: 'implausible' }, see tools/mock/meter.py
export async function change(page, what) {
  expect((await page.request.post('mock/meter', { data: what })).ok()).toBe(true);
}

// Calibrates over the API, as another browser or a tool does it; start: { points: ['mid', 'low'] }.
// The test needs a mock in which a reading stands still fast (STEADY)
export async function calibrate(page, start = {}) {
  const url = 'api/v1/meter/cal';
  const post = async data => expect((await page.request.post(url, { data })).ok(), JSON.stringify(data)).toBe(true);
  const until = done => expect(async () => expect(done(await (await page.request.get(url)).json())).toBe(true)).toPass({ intervals: [50] });
  await post({ action: 'start', ...start });
  for (let end = false; !end;) {
    await until(c => c.state === 'done' || c.steady === 100);
    end = (await (await page.request.get(url)).json()).state === 'done';
    await post({ action: end ? 'finish' : 'store' });
  }
}

// The state in the corner of a card
export const chip = (page, title) => card(page, title).locator('.chip');
