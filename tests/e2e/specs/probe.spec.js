// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The page of the three devices: the readings, their states, the condition of the probe, and what the pro view adds
import { calibrate, card, change, chip, expect, fact, open, proMode, test } from './fixtures.js';

const value = (page, title) => card(page, title).locator('.big');
const names = (page, title) => card(page, title).locator('dt');

test('LGAL Meter pH', async ({ page }) => {
  await open(page);
  await expect(page.locator('header .dev-name')).toHaveText('LGAL Meter pH');
  await expect(page.locator('main h1')).toHaveText('Probe');
  await expect(value(page, 'pH')).toHaveText(/^8\.2\d$/);
  await expect(chip(page, 'pH')).toHaveText('Ready');
  await expect(value(page, 'Temperature')).toHaveText(/^25\.[34] °C$/);
  await expect(chip(page, 'Temperature')).toHaveText('Ready');
  const probe = card(page, 'Condition');
  await expect(chip(page, 'Condition')).toHaveText('good');
  await expect(fact(probe, 'Calibrated on')).toHaveText(/^\d+\/\d+\/\d+$/);
  await expect(fact(probe, 'Due again on')).toHaveText(/^\d+\/\d+\/\d+$/);
});

test.describe('LGAL Meter EC', () => {
  test.use({ state: { KIND: 'ec' } });

  test('shows the salinity', async ({ page }) => {
    await open(page);
    await expect(page.locator('header .dev-name')).toHaveText('LGAL Meter EC');
    await expect(value(page, 'Salinity')).toHaveText(/^35\.0 PSU$/);
    await expect(card(page, 'Salinity')).toContainText(/5[23]\.\d mS\/cm at 25 °C/);
    // this probe does not wear out: no rating and no next time
    await expect(chip(page, 'Condition')).toHaveText('calibrated');
    await expect(names(page, 'Condition')).toHaveText(['Calibrated on']);
  });
});

test.describe('LGAL Meter EC in fresh water', () => {
  test.use({ state: { KIND: 'ec', WATER: 'fresh' } });

  test('shows the conductivity', async ({ page }) => {
    await open(page);
    await expect(value(page, 'Conductivity')).toHaveText(/^41[12] µS\/cm$/);
    await expect(card(page, 'Salinity')).toHaveCount(0);
  });
});

test.describe('LGAL Meter Temp', () => {
  test.use({ state: { KIND: 'temp' } });

  test('shows the temperature only', async ({ page }) => {
    await open(page);
    await expect(page.locator('header .dev-name')).toHaveText('LGAL Meter Temp');
    await expect(value(page, 'Temperature')).toHaveText(/^25\.[34] °C$/);
    await expect(page.locator('main h2')).toHaveText(['Temperature', 'Limits']);
  });
});

test('with a fixed temperature there is no sensor to show', async ({ page }) => {
  await page.request.put('api/v1/meter/config', { data: { temperature_source: 'fixed', fixed_celsius: 24.5 } });
  await open(page);
  await proMode(page);
  await expect(fact(card(page, 'pH'), 'Calculated with')).toHaveText('24.5 °C, fixed value');
  await expect(card(page, 'Temperature')).toHaveCount(0);
  // the reading then takes the whole row
  const [reading, row] = [await card(page, 'pH').boundingBox(), await page.locator('.meter').first().boundingBox()];
  expect(reading.width).toBeCloseTo(row.width, 1);
});

test.describe('a device without a stored kind', () => {
  test.use({ state: { KIND: '' } });

  test('shows what its EZO measures', async ({ page }) => {
    await open(page);
    await expect(value(page, 'pH')).toHaveText(/^8\.2\d$/);
  });
});

test('the pro view says how the values come about', async ({ page }) => {
  await open(page);
  const names = card(page, 'pH').locator('dt');
  await expect(value(page, 'pH')).toBeVisible();
  await expect(names).toHaveCount(0);
  await proMode(page);
  await expect(fact(card(page, 'pH'), 'Calculated with')).toHaveText(/^25\.[34] °C from the sensor$/);
  await expect(fact(card(page, 'pH'), 'EZO firmware')).toHaveText('2.17');
  await expect(fact(card(page, 'Temperature'), 'Resistance')).toHaveText(/^109\d\.\d Ω$/);
  await change(page, { temperature: 'no_sensor' });
  await expect(fact(card(page, 'pH'), 'Calculated with')).toHaveText(/^25\.[34] °C, last value of the sensor$/);
});

const probe = [
  ['starting', 'Starting …', ''],
  ['uncalibrated', 'Not calibrated', 'Do not rely on the value before the probe has been calibrated.'],
  ['implausible', 'No usable value', 'Is the probe connected and in the water?'],
  ['wrong_ezo', 'Wrong EZO', 'The EZO circuit in the device is the wrong one, it needs an EZO pH.'],
  ['no_ezo', 'No EZO', 'The EZO circuit does not answer. Switch the device off and check whether it is plugged in correctly.'],
];
const temperature = [
  ['starting', 'Starting …', ''],
  ['no_sensor', 'No sensor', 'No sensor is connected, or its cable is broken.'],
  ['implausible', 'No usable value', 'The sensor is not a PT-1000, has a short circuit, or two are connected at once.'],
  ['no_converter', 'No converter', 'The module for the temperature (ADS1115) does not answer. Switch the device off and check whether it is plugged in correctly.'],
];

test('every state has a name and says what to do', async ({ page }) => {
  await open(page);
  for (const [title, name, states] of [['pH', 'probe', probe], ['Temperature', 'temperature', temperature]]) {
    for (const [state, text, hint] of states) {
      await change(page, { [name]: state });
      await expect(chip(page, title)).toHaveText(text);
      await expect(chip(page, title)).toHaveClass(state === 'starting' ? 'chip ' : 'chip warn');
      if (hint) await expect(card(page, title)).toContainText(hint);
      // a value that is not calibrated is there, all others are not
      if (state !== 'uncalibrated') await expect(value(page, title)).toHaveText('–');
    }
  }
});

test('the condition of a pH probe and when it is due', async ({ page }) => {
  await open(page);
  for (const [condition, cls, text] of [
    ['good', 'ok', 'It measures like a new probe.'],
    ['aging', 'warn', 'It still measures, but it will have to be replaced before long.'],
    ['worn', 'warn', 'Clean the probe and calibrate it again with fresh solutions. If that does not help, replace it.'],
    ['doubtful', 'warn', 'The result is better than a probe can be: a solution was too old or the wrong one. Calibrate again with fresh solutions.'],
  ]) {
    await change(page, { condition });
    await expect(chip(page, 'Condition')).toHaveText(condition);
    await expect(chip(page, 'Condition')).toHaveClass(`chip ${cls}`);
    await expect(card(page, 'Condition').locator('p')).toHaveText([text]);
  }
  // the simple view leaves the details out
  await expect(names(page, 'Condition')).toHaveText(['Calibrated on', 'Due again on']);
  await expect(card(page, 'Last calibrations')).toHaveCount(0);
  const due = fact(card(page, 'Condition'), 'Due again on');
  await change(page, { days: 400 });
  await expect(due).toHaveText(/ – due now$/);
  await expect(due).toHaveClass('warn');
  await change(page, { days: null });
  await expect(fact(card(page, 'Condition'), 'Calibrated on')).toHaveText('not known');
  await expect(due).toHaveCount(0);
  await change(page, { probe: 'uncalibrated' });
  await expect(chip(page, 'Condition')).toHaveText('not calibrated');
  await expect(card(page, 'Condition').locator('p, dt')).toHaveCount(0);
});

test('the pro view has the slope and the last calibrations', async ({ page }) => {
  await open(page);
  await proMode(page);
  await expect(names(page, 'Condition')).toHaveText(['Calibrated on', 'Due again on', 'Slope above pH 7', 'Offset at pH 7']);
  await expect(fact(card(page, 'Condition'), 'Slope above pH 7')).toHaveText('97.3 %');
  await expect(fact(card(page, 'Condition'), 'Offset at pH 7')).toHaveText('−4.2 mV');
  await expect(card(page, 'Condition')).toContainText('An ideal probe has 100 % and 0 mV.');
  await expect(card(page, 'Last calibrations').locator('dd')).toHaveText(['7, 10 · 97.3 %', '7, 10 · 98.9 %']);
});

test.describe('a calibration somewhere else', () => {
  test.use({ state: { STEADY: '0.2' } });

  test('shows without loading the page again', async ({ page }) => {
    await open(page);
    await proMode(page);
    await change(page, { days: 400 });
    await expect(fact(card(page, 'Condition'), 'Due again on')).toHaveText(/due now$/);
    await calibrate(page, { points: ['mid', 'low', 'high'] });
    await expect(card(page, 'Last calibrations').locator('dd')).toHaveText(['7, 4, 10 · 97.3 % / 97.3 %', '7, 10 · 97.3 %', '7, 10 · 98.9 %']);
    await expect(names(page, 'Condition')).toHaveText(['Calibrated on', 'Due again on', 'Slope below pH 7', 'Slope above pH 7', 'Offset at pH 7']);
    await expect(fact(card(page, 'Condition'), 'Due again on')).toHaveText(/^\d+\/\d+\/\d+$/);
  });
});

test.describe('the probe of an LGAL Meter EC', () => {
  test.use({ state: { KIND: 'ec', STEADY: '0.2' } });

  test('has no rating, but a cell constant', async ({ page }) => {
    await open(page);
    await proMode(page);
    await expect(chip(page, 'Condition')).toHaveText('calibrated');
    await expect(card(page, 'Condition').locator('p')).toHaveText([
      'This probe does not wear out. Calibrate it again only when the probe, its cable or the device has changed.']);
    await expect(names(page, 'Condition')).toHaveText(['Calibrated on', 'Cell constant K']);
    await expect(fact(card(page, 'Condition'), 'Cell constant K')).toHaveText('1');
    await calibrate(page, { points: ['dry', 'low', 'high'], k: 1.25 });
    await expect(fact(card(page, 'Condition'), 'Cell constant K')).toHaveText('1.25');
    await calibrate(page, { water: 'fresh' });
    await expect(card(page, 'Last calibrations').locator('dd')).toHaveText(
      ['dry, 1413 µS/cm', 'dry, 12.88 mS/cm, 80 mS/cm', 'dry, 53 mS/cm', 'dry, 53 mS/cm']);
  });
});

test('without an EZO that can be used there is no condition', async ({ page }) => {
  await open(page);
  await change(page, { probe: 'wrong_ezo' });
  await expect(chip(page, 'pH')).toHaveText('Wrong EZO');
  await expect(page.locator('main h2')).toHaveText(['pH', 'Temperature', 'Settings', 'Limits']);
});

test.describe('without the 12–24 V supply', () => {
  test.use({ state: { SUPPLY: '5' } });

  test('nothing is measured', async ({ page }) => {
    await open(page);
    await expect(page.locator('.banner')).toHaveText(/^No 12–24 V supply – nothing is measured/);
    for (const title of ['pH', 'Temperature']) {
      await expect(chip(page, title)).toHaveText('Off');
      await expect(value(page, title)).toHaveText('–');
    }
  });
});

test('without the live connection the values go on', async ({ page }) => {
  // the page cannot connect: it asks for the values instead
  await page.addInitScript(() => { window.WebSocket = class { constructor() { this.readyState = 3; } }; });
  await page.goto('./');
  await expect(chip(page, 'pH')).toHaveText('Ready');
  await change(page, { probe: 'no_ezo' });
  await expect(chip(page, 'pH')).toHaveText('No EZO');
});
