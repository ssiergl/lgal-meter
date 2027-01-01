// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Adjusting the temperature to a reference thermometer
import { card, change, expect, fact, get, open, proMode, test } from './fixtures.js';

const dialog = page => page.getByRole('dialog');
const button = (page, name) => dialog(page).getByRole('button', { name, exact: true });
const shows = page => card(page, 'Temperature').locator('.big');
const typed = page => dialog(page).getByLabel('The reference thermometer shows');
const opener = page => card(page, 'Temperature').getByRole('button', { name: 'Adjust' });
const begin = page => opener(page).click();
const offset = async page => (await get(page, 'meter/temp/cal')).offset;

test.use({ state: { DEMO: '1' } });  // the water stands still at 25.4 °C

test('to what the reference thermometer shows', async ({ page }) => {
  await open(page);
  await expect(shows(page)).toHaveText('25.4 °C');
  await begin(page);
  await expect(dialog(page).getByRole('heading', { name: 'Adjust the temperature' })).toBeFocused();
  await expect(dialog(page).locator('.big')).toHaveText('25.40 °C');
  await expect(button(page, 'Delete adjustment')).toHaveCount(0);
  await expect(button(page, 'Adjust')).toBeDisabled();
  await typed(page).fill('24,75');
  await typed(page).press('Enter');
  await expect(dialog(page)).toHaveCount(0);
  await expect(shows(page)).toHaveText('24.8 °C');
  expect(await offset(page)).toBe(-0.65);
  // all that uses the temperature has the new one
  const { probe } = await get(page, 'meter/state');
  expect(probe.compensation).toEqual({ celsius: 24.75, source: 'sensor' });
  expect((await get(page, 'meter/events')).events[0]).toMatchObject({ kind: 'calibration', code: 'adjusted', by: 'browser' });
  // once more, now in the pro view: it begins with what the sensor measures, not with what is shown
  await proMode(page);
  await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveText('−0.65 °C');
  await begin(page);
  await expect(dialog(page).locator('.big')).toHaveText('24.75 °C');
  await expect(fact(dialog(page), 'Adjusted')).toHaveText(`−0.65 °C on ${new Date().toLocaleDateString('en')}`);
  await typed(page).fill('25.5');
  await button(page, 'Adjust').click();
  await expect(shows(page)).toHaveText('25.5 °C');
  await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveText('+0.10 °C');
  expect(await offset(page)).toBe(0.1);
  // the sensor is right: that is an adjustment as well
  await begin(page);
  await typed(page).fill('25.4');
  await button(page, 'Adjust').click();
  await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveText('+0.00 °C');
  await begin(page);
  await button(page, 'Delete adjustment').click();
  await expect(dialog(page)).toHaveCount(0);
  await expect(shows(page)).toHaveText('25.4 °C');
  await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveCount(0);
  expect(await get(page, 'meter/temp/cal')).toEqual({ adjusted_at: null, offset: null });
});

test('what cannot be right is not taken over', async ({ page }) => {
  await open(page);
  await begin(page);
  for (const [value, says] of [['abc', 'Temperature: 0 to 50 °C'], ['50.1', 'Temperature: 0 to 50 °C'],
    ['30.5', 'More than 5 °C off: something is wrong with the sensor or the thermometer']]) {
    await typed(page).fill(value);
    await button(page, 'Adjust').click();
    await expect(dialog(page).locator('.msg.err')).toHaveText(says);
  }
  // the sensor is gone
  await change(page, { temperature: 'no_sensor' });
  await expect(dialog(page)).toContainText('No sensor is connected, or its cable is broken.');
  await expect(button(page, 'Adjust')).toBeDisabled();
  // something is typed in: only Escape and the button close the dialog
  await page.mouse.click(5, 5);
  await expect(dialog(page)).toBeVisible();
  await button(page, 'Cancel').click();
  await expect(dialog(page)).toHaveCount(0);
  await expect(card(page, 'Temperature').getByRole('button')).toHaveCount(0);
  expect(await offset(page)).toBe(null);
  await change(page, { temperature: 'ok' });
  await opener(page).press('Enter');  // by keyboard: Safari does not focus a clicked button
  await expect(dialog(page)).toBeVisible();
  await page.mouse.click(5, 5);
  await expect(dialog(page)).toHaveCount(0);
  await expect(opener(page)).toBeFocused();
});

test.describe('LGAL Meter Temp', () => {
  test.use({ state: { KIND: 'temp', DEMO: '1' } });

  test('has it as well', async ({ page }) => {
    await open(page);
    await begin(page);
    await typed(page).fill('25');
    await button(page, 'Adjust').click();
    await expect(shows(page)).toHaveText('25.0 °C');
  });
});
