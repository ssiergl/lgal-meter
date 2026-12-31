// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The pages of the meter at phone size (projects "phone" and "iphone"), in every language, because German,
// French or Polish texts are much longer than English ones
import { overflow } from '../../../components/lgal_core/tests/e2e/checks.js';
import { change, expect, open, proMode, test } from './fixtures.js';

// so far the texts of the meter are only there in English
test.use({ allowErrors: /status of 404 .*\/ui\/lang\// });

// Opens another page and waits for what only that one has: for a moment the old one is still there
async function turn(page, hash, own) {
  await open(page, hash);
  await expect(page.locator(own).first()).toBeVisible();
}

for (const lang of ['en', 'de', 'fr', 'es', 'it', 'nl', 'pl', 'tr', 'zh']) {
  for (const kind of ['ph', 'ec', 'temp']) {
    test.describe(`${kind} ${lang}`, () => {
      test.use({ state: { LANGUAGE: lang, KIND: kind, TEMPERATURE: 'no_converter', STEADY: '0.2' } });

      test(`@phone layout fits (${kind}, ${lang})`, async ({ page }) => {
        await open(page);
        await expect(page.locator('html')).toHaveAttribute('lang', lang);
        await proMode(page);
        const found = [];
        await expect(page.locator('main .limits')).toBeVisible();
        if (kind !== 'temp') await page.locator('.probe-settings [role=radio]').nth(3).click();  // fixed temperature
        found.push(...(await overflow(page)).map(o => `probe: ${o}`));
        await turn(page, '#/history', '.hc');
        await page.getByRole('radio').nth(3).click();  // a period, with its dates
        await page.locator('main summary').click();
        await expect(page.locator('main .hc svg').first()).toBeVisible();
        found.push(...(await overflow(page)).map(o => `#/history: ${o}`));
        if (kind !== 'temp') {
          // calibrating: before it starts, both points, the end
          const go = page.getByRole('dialog').locator('button[type=submit]'), celsius = page.locator('#cal-celsius');
          await turn(page, '#/', '.reading');
          await page.locator('main .card button').first().click();
          await expect(page.getByRole('dialog')).toBeVisible();
          for (const card of ['start', 'point 1', 'point 2', 'end']) {
            await expect(go).toBeEnabled();
            found.push(...(await overflow(page)).map(o => `${card}: ${o}`));
            if (await celsius.count()) await celsius.fill('21');
            await go.click();
          }
          await expect(page.getByRole('dialog')).toHaveCount(0);
        }
        // adjusting the temperature: a second point
        await change(page, { temperature: 'ok', bath: 12 });
        expect((await page.request.post('api/v1/meter/temp/cal', { data: { points: [{ measured: 25.4, actual: 25 }] } })).ok()).toBe(true);
        await open(page);
        await page.reload();
        await page.locator('main .warmth button').click();
        await page.locator('#ad-actual').fill('99');  // more than there can be
        await page.getByRole('dialog').locator('button[type=submit]').click();
        await expect(page.getByRole('dialog').locator('.msg.err')).toBeVisible();
        found.push(...(await overflow(page)).map(o => `adjusting: ${o}`));
        expect(found.join('\n')).toBe('');
      });
    });
  }
}
