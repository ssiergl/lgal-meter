// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Adjusting the temperature to a reference thermometer, with one point and in the pro view with two
import { card, change, expect, fact, get, open, proMode, test } from './fixtures.js';

const dialog = page => page.getByRole('dialog');
const button = (page, name) => dialog(page).getByRole('button', { name, exact: true });
const shows = page => card(page, 'Temperature').locator('.big');
const typed = page => dialog(page).getByLabel('The reference thermometer shows');
const error = page => dialog(page).locator('.msg.err');
const opener = page => card(page, 'Temperature').getByRole('button', { name: 'Adjust' });
const begin = page => opener(page).click();
const points = async page => (await get(page, 'meter/temp/cal')).points;

test.use({ state: { DEMO: '1' } });  // the water stands still at 25.4 °C

test('one point', async ({ page }) => {
  await open(page);
  await expect(shows(page)).toHaveText('25.4 °C');
  await begin(page);
  await expect(dialog(page).getByRole('heading', { name: 'Adjust the temperature' })).toBeFocused();
  await expect(dialog(page).locator('.big')).toHaveText('25.40 °C');
  await expect(dialog(page).getByRole('radio')).toHaveCount(0);
  await expect(button(page, 'Adjust')).toBeDisabled();
  await typed(page).fill('24,75');
  await typed(page).press('Enter');
  await expect(dialog(page)).toHaveCount(0);
  await expect(shows(page)).toHaveText('24.8 °C');
  expect(await points(page)).toEqual([{ measured: 25.4, actual: 24.75 }]);
  // all that uses the temperature has the new one
  const { probe } = await get(page, 'meter/state');
  expect(probe.compensation).toEqual({ celsius: 24.75, source: 'sensor' });
  expect((await get(page, 'meter/events')).events[0]).toMatchObject({ kind: 'calibration', code: 'adjusted', by: 'browser' });
  // once more: it begins with what the sensor measures, not with what is shown
  await begin(page);
  await expect(dialog(page).locator('.big')).toHaveText('24.75 °C');
  await expect(fact(dialog(page), 'Adjusted')).toHaveText(`−0.65 °C on ${new Date().toLocaleDateString('en')}`);
  await typed(page).fill('25.5');
  await button(page, 'Adjust').click();
  await expect(shows(page)).toHaveText('25.5 °C');
  expect(await points(page)).toEqual([{ measured: 25.4, actual: 25.5 }]);
  await begin(page);
  await button(page, 'Delete adjustment').click();
  await expect(dialog(page)).toHaveCount(0);
  await expect(shows(page)).toHaveText('25.4 °C');
  expect(await get(page, 'meter/temp/cal')).toEqual({ adjusted_at: null, points: [] });
});

test.describe('something is refused', () => {
  test.use({ allowErrors: /status of 409/ });

  test('what cannot be right is not taken over', async ({ page }) => {
    await open(page);
    await begin(page);
    for (const [value, says] of [['abc', 'Temperature: 0 to 50 °C'], ['50.1', 'Temperature: 0 to 50 °C'],
      ['30.5', 'More than 5 °C off: something is wrong with the sensor or the thermometer']]) {
      await typed(page).fill(value);
      await button(page, 'Adjust').click();
      await expect(error(page)).toHaveText(says);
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
    expect(await points(page)).toEqual([]);
    await change(page, { temperature: 'ok' });
    await opener(page).press('Enter');  // by keyboard: Safari does not focus a clicked button
    await expect(dialog(page)).toBeVisible();
    await page.mouse.click(5, 5);
    await expect(dialog(page)).toHaveCount(0);
    await expect(opener(page)).toBeFocused();
  });

  test('two points in the pro view', async ({ page }) => {
    await open(page);
    await proMode(page);
    await begin(page);
    await expect(dialog(page)).toContainText('A second one can be added later');
    await typed(page).fill('25.6');
    await button(page, 'Adjust').click();
    await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveText('+0.20 °C');
    // at the same temperature a second point makes no sense, so it starts again with one
    await begin(page);
    await expect(dialog(page).getByRole('radio', { name: 'Start again' })).toBeChecked();
    await dialog(page).getByRole('radio', { name: 'Second point' }).click();
    await expect(dialog(page)).toContainText('The first point is at 25.6 °C, the second one has to be at least 10 °C away from it.');
    await typed(page).fill('25.5');
    await button(page, 'Adjust').click();
    await expect(error(page)).toHaveText('The two points have to be at least 10 °C apart');
    await page.keyboard.press('Escape');
    await change(page, { bath: 12.5 });
    await expect(shows(page)).toHaveText('12.7 °C');
    await begin(page);
    await expect(dialog(page).getByRole('radio', { name: 'Second point' })).toBeChecked();
    await typed(page).fill('14.5');
    await button(page, 'Adjust').click();
    await expect(error(page)).toHaveText('The two points do not fit together, please measure again');
    await typed(page).fill('12.4');
    await button(page, 'Adjust').click();
    await expect(shows(page)).toHaveText('12.4 °C');
    await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveText('+0.20 °C at 26 °C, −0.10 °C at 12 °C');
    expect(await points(page)).toEqual([{ measured: 25.4, actual: 25.6 }, { measured: 12.5, actual: 12.4 }]);
    // with two there it can only start again
    await begin(page);
    await expect(dialog(page).getByRole('radio')).toHaveCount(0);
    await typed(page).fill('12.6');
    await button(page, 'Adjust').click();
    await expect(fact(card(page, 'Temperature'), 'Adjusted')).toHaveText('+0.10 °C');
  });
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
