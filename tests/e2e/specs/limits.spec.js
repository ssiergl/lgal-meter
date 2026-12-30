// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The limits of the values: setting them, and what the page of the probe says when a value is beyond one
import { card, chip, expect, fact, get, message, open, test } from './fixtures.js';

const limits = page => card(page, 'Limits');
const field = (page, name) => limits(page).getByLabel(name, { exact: true });
const save = page => limits(page).getByRole('button', { name: 'Save' });
const put = (page, data) => page.request.put('api/v1/meter/config', { data: { limits: data } });
const none = { low: null, high: null };

test('limits of a pH meter', async ({ page }) => {
  await open(page);
  await expect(limits(page).locator('label')).toHaveText(['pH, at least', 'pH, at most', 'Temperature, at least', 'Temperature, at most']);
  for (const input of await limits(page).locator('input').all()) await expect(input).toHaveValue('');
  await expect(save(page)).toBeDisabled();
  await field(page, 'pH, at least').fill('7,8');
  await field(page, 'pH, at most').fill('8.55');
  await field(page, 'Temperature, at most').fill('27');
  await save(page).click();
  await expect(message(limits(page))).toHaveText('Limits saved.');
  expect((await get(page, 'meter/config')).limits).toEqual(
    { ph: { low: 7.8, high: 8.55 }, psu: none, us_cm: none, celsius: { low: null, high: 27 } });
  await expect(field(page, 'pH, at most')).toHaveValue('8.55');
  // an empty field takes the limit away
  await field(page, 'pH, at least').fill('');
  await save(page).click();
  await expect(message(limits(page))).toHaveText('Limits saved.');
  await expect.poll(async () => (await get(page, 'meter/config')).limits.ph).toEqual({ low: null, high: 8.55 });
});

test('wrong limits are not stored', async ({ page }) => {
  await open(page);
  const low = field(page, 'pH, at least'), high = field(page, 'pH, at most');
  for (const wrong of ['14.1', 'low', '-1']) {
    await low.fill(wrong);
    await save(page).click();
    await expect(message(limits(page))).toHaveText('pH: 0 to 14');
  }
  await low.fill('8.6');
  for (const wrong of ['8.6', '7.8']) {
    await high.fill(wrong);
    await save(page).click();
    await expect(message(limits(page))).toHaveText('pH: the upper limit has to be above the lower one');
  }
  expect((await get(page, 'meter/config')).limits.ph).toEqual(none);
  await limits(page).getByRole('button', { name: 'Discard' }).click();
  await expect(low).toHaveValue('');
  await expect(message(limits(page))).toHaveCount(0);
});

test('a value beyond its limit', async ({ page }) => {
  await put(page, { ph: { low: 8.5, high: 8.8 }, celsius: { high: 24 } });
  await open(page);
  await expect(chip(page, 'pH')).toHaveText('Too low');
  await expect(chip(page, 'pH')).toHaveClass('chip err');
  await expect(card(page, 'pH')).toContainText('Below the limit of 8.50.');
  await expect(fact(card(page, 'pH'), 'Limits')).toHaveText('8.50 to 8.80');
  await expect(card(page, 'pH').locator('.big')).toHaveText(/^8\.2\d$/);  // the value itself is still there
  await expect(chip(page, 'Temperature')).toHaveText('Too high');
  await expect(card(page, 'Temperature')).toContainText('Above the limit of 24.0 °C.');
  await expect(fact(card(page, 'Temperature'), 'Limits')).toHaveText('≤ 24.0 °C');
  // the light is red
  await page.goto('./#/settings');
  await expect(card(page, 'Status LED').locator('.led-now')).toContainText('Red');
  await put(page, { ph: none, celsius: none });
  await page.goto('./#/');
  await expect(chip(page, 'pH')).toHaveText('Ready');
  await expect(card(page, 'pH').locator('dt', { hasText: 'Limits' })).toHaveCount(0);
});

test('without a sensor there is no limit of the temperature', async ({ page }) => {
  await page.request.put('api/v1/meter/config', { data: { temperature_source: 'fixed' } });
  await open(page);
  await expect(limits(page).locator('label')).toHaveText(['pH, at least', 'pH, at most']);
});

test.describe('LGAL Meter EC', () => {
  test.use({ state: { KIND: 'ec' } });

  test('salinity in sea water, conductivity in fresh water', async ({ page }) => {
    await put(page, { psu: { low: 36 }, us_cm: { high: 400 } });
    await open(page);
    await expect(chip(page, 'Salinity')).toHaveText('Too low');
    await expect(card(page, 'Salinity')).toContainText('Below the limit of 36.0 PSU.');
    await expect(field(page, 'Salinity, at least')).toHaveValue('36');
    await page.request.put('api/v1/meter/config', { data: { water: 'fresh' } });
    await page.reload();
    await expect(field(page, 'Conductivity, at most')).toHaveValue('400');
    await expect(limits(page).getByLabel(/^Salinity/)).toHaveCount(0);
    await expect(chip(page, 'Conductivity')).toHaveText('Too high');
    await expect(card(page, 'Conductivity')).toContainText('Above the limit of 400 µS/cm.');
  });
});

test.describe('LGAL Meter Temp', () => {
  test.use({ state: { KIND: 'temp' } });

  test('only the temperature', async ({ page }) => {
    await put(page, { celsius: { low: 26, high: 28 } });
    await open(page);
    await expect(chip(page, 'Temperature')).toHaveText('Too low');
    await expect(limits(page).locator('label')).toHaveText(['Temperature, at least', 'Temperature, at most']);
  });
});
