// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The pages of the meter are accessible, in the light and the dark theme (checks.js of the core)
import { accessibility } from '../../../components/lgal_core/tests/e2e/checks.js';
import { card, change, chip, expect, open, proMode, test } from './fixtures.js';

for (const theme of ['light', 'dark']) {
  test.describe(theme, () => {
    test.use({ state: { TEMPERATURE: 'implausible', STEADY: '0.2' } });  // a fault as well

    test(`@axe the pages of the meter (${theme})`, async ({ page }) => {
      await page.emulateMedia({ colorScheme: theme });
      await open(page);
      await proMode(page);
      await expect(chip(page, 'Condition')).toBeVisible();
      await card(page, 'Settings').getByRole('radio', { name: 'fixed value' }).click();
      const found = await accessibility(page, 'probe');
      await page.goto('./#/history');
      await page.getByRole('radio', { name: 'Period' }).click();
      await page.getByLabel('From').fill(new Date(Date.now() - 6 * 86400000).toISOString().slice(0, 10));
      await page.getByText('Show as table').click();
      await expect(card(page, 'Events').locator('li').first()).toBeVisible();
      found.push(...await accessibility(page, '#/history'));
      await page.goto('./#/');
      // calibrating: before it starts, a point that does not fit its solution, the end
      const go = page.getByRole('dialog').locator('button[type=submit]');
      await page.locator('main .card button').first().click();
      found.push(...await accessibility(page, 'start'));
      await change(page, { solution: 4 });
      await go.click();
      await expect(page.locator('main .steady .warn')).toBeVisible();
      found.push(...await accessibility(page, 'wrong solution'));
      await change(page, { solution: null, result: 'worn' });
      await page.getByLabel('Temperature of the solution').fill('21');  // the sensor has none
      for (const title of ['Solution pH 7', 'Solution pH 10']) {
        await expect(chip(page, title)).toBeVisible();
        await expect(page.locator('main .steady')).toContainText('The value stands still.');
        await go.click();
      }
      await expect(chip(page, 'Calibrated')).toBeVisible();
      found.push(...await accessibility(page, 'done'));
      await go.click();
      await expect(page.getByRole('dialog')).toHaveCount(0);  // loading the page anew would cut the request off
      // adjusting the temperature, when it already is
      await change(page, { temperature: 'ok' });
      expect((await page.request.post('api/v1/meter/temp/cal', { data: { offset: -0.4 } })).ok()).toBe(true);
      await page.reload();
      await card(page, 'Temperature').getByRole('button', { name: 'Adjust' }).click();
      await page.locator('#ad-actual').fill('25');
      found.push(...await accessibility(page, 'adjusting'));
      expect(found.join('\n')).toBe('');
    });
  });
}
