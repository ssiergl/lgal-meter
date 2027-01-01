// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The settings of the probe, on its page
import { card, chip, expect, fact, get, message, open, test } from './fixtures.js';

const settings = page => card(page, 'Settings');
const radio = (page, name) => settings(page).getByRole('radio', { name, exact: true });
const save = page => settings(page).getByRole('button', { name: 'Save' });
const config = page => get(page, 'meter/config');

test('water, temperature and reminder of a pH meter', async ({ page }) => {
  await open(page);
  const c = settings(page);
  await expect(c.getByRole('radio', { checked: true })).toHaveText(['Sea water', 'from the sensor', '12']);
  await expect(c.getByRole('radio')).toHaveText(['Sea water', 'Fresh water', 'from the sensor', 'fixed value', 'never', '6', '12', '24 months']);
  await expect(save(page)).toBeDisabled();
  await radio(page, 'Fresh water').click();
  await radio(page, 'fixed value').click();
  await expect(c.getByLabel('Fixed temperature')).toHaveValue('25');
  await c.getByLabel('Fixed temperature').fill('24,5');
  await radio(page, 'never').click();
  await save(page).click();
  await expect(message(c)).toHaveText('Settings saved.');
  await expect(save(page)).toBeDisabled();
  expect(await config(page)).toMatchObject({ temperature_source: 'fixed', fixed_celsius: 24.5, remind_months: 0, water: 'fresh' });
  // the other cards know it at once
  await expect(fact(card(page, 'Condition'), 'Calibrated on')).toBeVisible();
  await expect(fact(card(page, 'Condition'), 'Due again on')).toHaveCount(0);
  await expect(card(page, 'Temperature')).toHaveCount(0);
  await page.getByRole('button', { name: 'Calibrate', exact: true }).click();
  await expect(page.getByRole('dialog').getByRole('radio', { name: 'Fresh water' })).toBeChecked();
});

test('a wrong temperature is not stored, and discarding brings the old settings back', async ({ page }) => {
  await open(page);
  const c = settings(page);
  await radio(page, 'Fresh water').click();
  await radio(page, 'fixed value').click();
  for (const wrong of ['51', '', 'warm']) {
    await c.getByLabel('Fixed temperature').fill(wrong);
    await save(page).click();
    await expect(message(c)).toHaveText('Temperature: 0 to 50 °C');
  }
  expect((await config(page)).water).toBe('sea');
  await c.getByRole('button', { name: 'Discard' }).click();
  await expect(message(c)).toHaveCount(0);
  await expect(c.getByRole('radio', { checked: true })).toHaveText(['Sea water', 'from the sensor', '12']);
  // with the sensor the text that is left over does not matter
  await radio(page, 'fixed value').click();
  await c.getByLabel('Fixed temperature').fill('51');
  await radio(page, 'from the sensor').click();
  await radio(page, '6').click();
  await save(page).click();
  await expect(message(c)).toHaveText('Settings saved.');
  expect(await config(page)).toMatchObject({ temperature_source: 'sensor', fixed_celsius: 25, remind_months: 6, water: 'sea' });
});

test('a reminder that was set over the API is one of the choices', async ({ page }) => {
  await page.request.put('api/v1/meter/config', { data: { remind_months: 9 } });
  await open(page);
  await expect(radio(page, '9')).toBeChecked();
  await expect(settings(page).getByRole('radio')).toHaveText([/water/, /water/, /sensor/, /value/, 'never', '6', '9', '12', '24 months']);
});

test.describe('LGAL Meter EC', () => {
  test.use({ state: { KIND: 'ec' } });

  test('the water decides which value is shown, and there is no reminder', async ({ page }) => {
    await open(page);
    await expect(chip(page, 'Salinity')).toBeVisible();
    await expect(settings(page)).toContainText('whether the salinity or only the conductivity is shown');
    await expect(radio(page, 'never')).toHaveCount(0);
    await radio(page, 'Fresh water').click();
    await save(page).click();
    await expect(message(settings(page))).toHaveText('Settings saved.');
    await expect(chip(page, 'Conductivity')).toBeVisible();
  });
});

test.describe('LGAL Meter Temp', () => {
  test.use({ state: { KIND: 'temp' } });

  test('has nothing to set but its limits', async ({ page }) => {
    await open(page);
    await expect(page.locator('main h2')).toHaveText(['Temperature', 'Limits']);
  });
});

test.describe('a device without a stored kind and without an EZO', () => {
  test.use({ state: { KIND: '', PROBE: 'no_ezo' } });

  test('has its settings nevertheless', async ({ page }) => {
    await open(page);
    await expect(page.locator('main h2')).toHaveText(['Probe', 'Temperature', 'Settings', 'Limits']);
    await expect(settings(page)).toContainText('It decides which solutions are needed for calibrating.');
    await radio(page, 'Fresh water').click();
    await save(page).click();
    await expect(message(settings(page))).toHaveText('Settings saved.');
  });
});

test('what is typed in one card stays when another one is saved', async ({ page }) => {
  await open(page);
  const limit = card(page, 'Limits').getByLabel('pH, at most');
  await limit.fill('8.6');
  await radio(page, 'Fresh water').click();
  await save(page).click();
  await expect(message(settings(page))).toHaveText('Settings saved.');
  await expect(limit).toHaveValue('8.6');
  await radio(page, 'never').click();
  await card(page, 'Limits').getByRole('button', { name: 'Save' }).click();
  await expect(message(card(page, 'Limits'))).toHaveText('Limits saved.');
  await expect(radio(page, 'never')).toBeChecked();
  expect(await config(page)).toMatchObject({ water: 'fresh', remind_months: 12, limits: { ph: { low: null, high: 8.6 } } });
});

test('the settings page has only what belongs to the device', async ({ page }) => {
  await open(page, '#/settings');
  await expect(card(page, 'Status LED')).toBeVisible();
  await expect(card(page, 'Limits')).toHaveCount(0);
  await expect(page.locator('main').getByText('Reminder to calibrate')).toHaveCount(0);
});

test('the colours of the light are those a meter shows', async ({ page }) => {
  await open(page, '#/settings');
  const c = card(page, 'Status LED');
  await c.getByText('What the colours mean').click();
  await expect(c.locator('.led-legend')).toContainText('Magenta pulsing – a calibration is running');
  await expect(c.locator('.led-legend')).not.toContainText('Blue');
});
