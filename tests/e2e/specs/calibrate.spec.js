// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Calibrating in the dialog: the choices, every point, what goes wrong, giving up and deleting.
// The mock follows the rules of the firmware, only faster (STEADY: seconds until a reading stands still).
import { calibrate, card, change, chip, expect, fact, get, open, proMode, test } from './fixtures.js';

const button = (page, name) => page.getByRole('button', { name, exact: true });
const dialog = page => page.getByRole('dialog');
const radio = (page, name) => dialog(page).getByRole('radio', { name, exact: true });
const says = page => dialog(page).locator('.steady [role=status]');
const error = page => page.locator('main .msg.err');
const need = page => fact(card(page, 'Calibrate'), 'You need');
const history = page => card(page, 'Last calibrations').locator('dd');

// Opens the dialog with the choices before a calibration
async function choices(page, { pro = false } = {}) {
  await open(page);
  if (pro) await proMode(page);
  await button(page, 'Calibrate').click();
  await expect(button(page, 'Start')).toBeVisible();
}
// Stores the point with this title when its reading stands still
async function store(page, title) {
  await expect(chip(page, title)).toHaveText(/^Step \d of \d$/);
  await button(page, 'Store').click();
}

test.use({ state: { STEADY: '0.2' } });

test('a pH probe in two solutions', async ({ page }) => {
  await change(page, { days: 400 });
  await choices(page);
  // the keyboard goes on from the title of the dialog, not somewhere on the page behind it
  await expect(dialog(page).getByRole('heading', { name: 'Calibrate' })).toBeFocused();
  await expect(radio(page, 'Sea water')).toBeChecked();
  await expect(radio(page, 'only 7')).toHaveCount(0);
  await expect(card(page, 'Calibrate')).toContainText('Put the temperature sensor into the solution as well. Until it is finished there are no values of the tank.');
  await expect(need(page)).toHaveText('Solution pH 7, Solution pH 10');
  await button(page, 'Start').click();
  await expect(chip(page, 'Solution pH 7')).toHaveText('Step 1 of 2');
  await expect(dialog(page).locator('p').first()).toHaveText('Rinse the probe and put it into the solution. The temperature sensor belongs there as well.');
  await expect(says(page)).toHaveText('The value stands still.');
  await expect(dialog(page).locator('.big')).toHaveText('7.05 pH · 22.0 °C');
  await expect(page.getByLabel('Value on the bottle')).toHaveValue('7.00');
  await expect(radio(page, '25 °C')).toBeChecked();
  await expect(page.getByLabel('Temperature of the solution')).toHaveCount(0);
  await store(page, 'Solution pH 7');
  await expect(says(page)).toHaveText('The EZO takes over the value …');
  await expect(button(page, 'Cancel')).toBeDisabled();
  await store(page, 'Solution pH 10');
  await expect(chip(page, 'Calibrated')).toHaveText('good');
  await expect(card(page, 'Calibrated').locator('p')).toHaveText(['It measures like a new probe.',
    'Rinse the probe and put it back into the tank. The temperature sensor belongs there as well.']);
  await expect(button(page, 'Back to the old calibration')).toHaveCount(0);
  await button(page, 'Finish').click();
  await expect(fact(card(page, 'Condition'), 'Calibrated on')).toHaveText(new Date().toLocaleDateString('en'));
  await expect(fact(card(page, 'Condition'), 'Due again on')).not.toHaveText(/due now/);
});

test('the value on a bottle is for 25 or for 20 °C', async ({ page }) => {
  const sent = [];
  page.on('request', r => { if (r.method() === 'POST' && r.url().endsWith('/meter/cal')) sent.push(r.postDataJSON()); });
  await choices(page);
  await button(page, 'Start').click();
  await expect(radio(page, '25 °C')).toBeChecked();
  expect((await get(page, 'meter/cal')).expected).toBe(7.01);  // the solution has 22 °C
  await page.getByLabel('Value on the bottle').fill('7.02');
  await radio(page, '20 °C').click();
  await expect(chip(page, 'Solution pH 7.02')).toHaveText('Step 1 of 2');
  await expect(radio(page, '20 °C')).toBeChecked();
  expect(sent.slice(1)).toEqual([{ action: 'set', value: 7.02, bottle_celsius: 20 }]);  // the button takes the value along
  expect((await get(page, 'meter/cal')).expected).toBe(7.01);
  await store(page, 'Solution pH 7.02');
  // the next bottle is mostly from the same maker, and the ones of the next calibration as well
  await expect(chip(page, 'Solution pH 10')).toBeVisible();
  await expect(radio(page, '20 °C')).toBeChecked();
  await store(page, 'Solution pH 10');
  await button(page, 'Finish').click();
  expect((await get(page, 'meter/probe')).calibrations[0].steps.map(s => s.bottle_celsius)).toEqual([20, 20]);
  await button(page, 'Calibrate').click();
  await button(page, 'Start').click();
  await expect(chip(page, 'Solution pH 7')).toBeVisible();
  await expect(radio(page, '20 °C')).toBeChecked();
});

test.describe('a new probe', () => {
  test.use({ state: { PROBE: 'uncalibrated', STEADY: '0.2' } });

  test('the first calibration', async ({ page }) => {
    await choices(page);
    await button(page, 'Start').click();
    await store(page, 'Solution pH 7');
    await store(page, 'Solution pH 10');
    await expect(chip(page, 'Calibrated')).toHaveText('good');
    // the device needs a moment to see what the EZO has now, and until then nothing says "not calibrated"
    await page.evaluate(() => {
      window.seen = [];
      const look = () => window.seen.push(...[...document.querySelectorAll('main .chip')].map(c => c.textContent));
      new MutationObserver(look).observe(document.querySelector('main'), { subtree: true, childList: true, characterData: true });
    });
    await button(page, 'Finish').click();
    await expect(chip(page, 'Condition')).toHaveText('good');
    const seen = await page.evaluate(() => window.seen);
    expect(seen).toContain('good');
    expect(seen).not.toContain('not calibrated');
  });
});

test('before it begins the dialog closes like every other', async ({ page }) => {
  await open(page);
  for (const close of [() => button(page, 'Cancel').click(), () => page.keyboard.press('Escape'), () => page.mouse.click(5, 5)]) {
    await button(page, 'Calibrate').press('Enter');  // by keyboard: Safari does not focus a clicked button
    await expect(button(page, 'Start')).toBeVisible();
    await close();
    await expect(dialog(page)).toHaveCount(0);
    await expect(button(page, 'Calibrate')).toBeFocused();
  }
  expect((await get(page, 'meter/cal')).state).toBe('idle');
});

test('the water is a setting', async ({ page }) => {
  await choices(page);
  await radio(page, 'Fresh water').click();
  await expect(need(page)).toHaveText('Solution pH 7, Solution pH 4');
  await button(page, 'Cancel').click();
  expect((await get(page, 'meter/config')).water).toBe('sea');
  await button(page, 'Calibrate').click();
  await radio(page, 'Fresh water').click();
  await button(page, 'Start').click();
  await expect(chip(page, 'Solution pH 7')).toHaveText('Step 1 of 2');
  expect((await get(page, 'meter/config')).water).toBe('fresh');
  await button(page, 'Cancel').click();
  await button(page, 'Calibrate').click();
  await expect(radio(page, 'Fresh water')).toBeChecked();
});

// The page names the solutions before the device has said which ones it wants
for (const [kind, all] of [['ph', ['only 7', '7 and 10|7 and 4', '7, 4 and 10']], ['ec', ['dry + 1 solution', 'dry + 2 solutions']]]) {
  test.describe(kind, () => {
    test.use({ state: { KIND: kind, STEADY: '0.2' } });

    test(`the solutions are those of the device (${kind})`, async ({ page }) => {
      await open(page);
      await proMode(page);
      for (const [i, water] of ['Sea water', 'Fresh water'].entries()) {
        for (const names of all) {
          const points = names.split('|').at(names.includes('|') ? i : 0);
          await button(page, 'Calibrate').click();
          await radio(page, water).click();
          await radio(page, points).click();
          const named = (await need(page).textContent()).split(', ');
          await button(page, 'Start').click();
          await expect(button(page, 'Start')).toHaveCount(0);
          const { steps } = await get(page, 'meter/cal');
          const wanted = steps.filter(s => s.value !== null)
            .map(({ value: v }) => 'Solution ' + (kind === 'ph' ? `pH ${v}` : v < 10000 ? `${v} µS/cm` : `${v / 1000} mS/cm`));
          expect(named, `${water}, ${points}`).toEqual(wanted);
          await button(page, 'Cancel').click();
          await expect(dialog(page)).toHaveCount(0);
        }
      }
    });
  });
}

test.describe('LGAL Meter EC', () => {
  test.use({ state: { KIND: 'ec', STEADY: '0.2' }, allowErrors: /status of 400/ });

  test('the dry probe, then a solution', async ({ page }) => {
    await choices(page, { pro: true });
    await page.getByLabel('Cell constant K of the probe').fill('12');
    await button(page, 'Start').click();
    await expect(error(page)).toHaveText('Cell constant: 0.1 to 10');
    await page.getByLabel('Cell constant K of the probe').fill('1,2');
    await button(page, 'Start').click();
    // in the air there is nothing to type in
    await expect(dialog(page).locator('p').first()).toHaveText('Dry the probe and leave it in the air.');
    await expect(dialog(page).locator('.big')).toHaveText('0.0 µS/cm');
    await expect(dialog(page).locator('input')).toHaveCount(0);
    await store(page, 'Dry in the air');
    // the bottle has the value for 25 °C, the solution has 22 °C: the device converts it
    const bottle = page.getByLabel('Value on the bottle at 25 °C');
    await expect(bottle).toHaveValue('53.0');
    await expect(page.getByLabel('Temperature of the solution')).toHaveCount(0);  // it is that of the sensor
    await expect(dialog(page).getByRole('radio')).toHaveCount(0);
    await bottle.fill('50');
    await bottle.blur();
    await store(page, 'Solution 50 mS/cm');
    await expect(chip(page, 'Calibrated')).toHaveText('calibrated');
    await button(page, 'Finish').click();
    await expect(history(page).first()).toHaveText('dry, 50 mS/cm');
    await expect(fact(card(page, 'Condition'), 'Cell constant K')).toHaveText('1.2');
  });
});

test.describe('refused', () => {
  test.use({ allowErrors: /status of 4(00|09)/ });

  test('the probe is in the wrong solution', async ({ page }) => {
    await choices(page);
    await button(page, 'Start').click();
    await store(page, 'Solution pH 7');
    await change(page, { solution: 7 });  // still in the first one
    await expect(chip(page, 'Solution pH 10')).toBeVisible();
    await expect(says(page)).toHaveText('This value does not fit the solution. Is the probe in the right one?');
    await button(page, 'Store').click();
    await expect(error(page)).toHaveText('Not stored: the value does not fit the solution');
    // with pH 9 there is another value on the bottle, and Enter stores it together with that value
    await change(page, { solution: 9 });
    const bottle = page.getByLabel('Value on the bottle');
    await bottle.fill('5');
    await bottle.press('Enter');
    await expect(error(page)).toHaveText('This solution cannot have such a value');
    await expect(button(page, 'Store')).toBeEnabled();  // Enter sent the value and stored it: both are answered
    await bottle.fill('9,0');
    await bottle.press('Enter');
    await expect(chip(page, 'Calibrated')).toBeVisible();
    expect((await get(page, 'meter/probe')).calibrations[0].steps[1].value).toBe(9);
  });

  test('the EZO does not take the value over', async ({ page }) => {
    await change(page, { refuse: true });
    await choices(page);
    await button(page, 'Start').click();
    await store(page, 'Solution pH 7');
    await expect(error(page)).toHaveText('The EZO did not take over the value. Try again.');
    await change(page, { refuse: false });
    await store(page, 'Solution pH 7');
    await expect(chip(page, 'Solution pH 10')).toBeVisible();
    await expect(error(page)).toHaveCount(0);
  });

  test.describe('without a temperature sensor', () => {
    test.use({ state: { STEADY: '0.2', TEMPERATURE: 'no_sensor' } });

    test('the temperature has to be typed in', async ({ page }) => {
      await choices(page);
      await expect(card(page, 'Calibrate')).toContainText('Without a temperature sensor you need a thermometer for the solution.');
      await button(page, 'Start').click();
      await expect(dialog(page).locator('p').first()).toHaveText('Rinse the probe and put it into the solution.');
      await expect(page.getByLabel('Value on the bottle')).toHaveValue('7.00');
      await store(page, 'Solution pH 7');
      await expect(error(page)).toHaveText('Type in the temperature of the solution');
      const celsius = page.getByLabel('Temperature of the solution');
      for (const wrong of ['51', 'warm']) {
        await celsius.fill(wrong);
        await store(page, 'Solution pH 7');
        await expect(error(page)).toHaveText('Temperature: 0 to 50 °C');
      }
      await celsius.fill('20,5');
      await store(page, 'Solution pH 7');
      // it stays for the next solution
      await expect(chip(page, 'Solution pH 10')).toBeVisible();
      await expect(celsius).toHaveValue('20.5');
      await expect(dialog(page).locator('.big')).toHaveText(/ pH · 20\.5 °C$/);
      await store(page, 'Solution pH 10');
      await expect(card(page, 'Calibrated').locator('p').last()).toHaveText('Rinse the probe and put it back into the tank.');
    });

    test('as soon as there is a sensor it counts', async ({ page }) => {
      await choices(page, { pro: true });
      await button(page, 'Start').click();
      const celsius = page.getByLabel('Temperature of the solution');
      await celsius.fill('19');
      await celsius.blur();
      await expect(dialog(page).locator('.big')).toHaveText(/ pH · 19\.0 °C$/);
      // an empty field is no temperature any more
      await celsius.fill('');
      await celsius.blur();
      await expect(dialog(page).locator('.big')).toHaveText(/ pH$/);
      await change(page, { temperature: 'ok' });
      await expect(dialog(page).locator('.big')).toHaveText(/ pH · 22\.0 °C$/);
      await expect(celsius).toHaveCount(0);
    });
  });
});

test('a button takes along what was typed in', async ({ page }) => {
  const sent = [];
  page.on('request', r => { if (r.method() === 'POST' && r.url().endsWith('/meter/cal')) sent.push(r.postDataJSON()); });
  await choices(page);
  await button(page, 'Start').click();
  await expect(says(page)).toHaveText('The value stands still.');
  await page.getByLabel('Value on the bottle').fill('7.02');
  await button(page, 'Store').click();
  await expect(chip(page, 'Solution pH 10')).toBeVisible();
  // nothing before that: the answer could move the button away while the mouse is down
  expect(sent).toEqual([{ action: 'start', points: ['mid', 'high'] }, { action: 'store', value: 7.02 }]);
});

test('Enter stores a value only after it has arrived', async ({ page }) => {
  await page.route('**/api/v1/meter/cal', async route => {  // the way to the device is slow
    if (route.request().postDataJSON()?.action === 'set') await new Promise(resolve => setTimeout(resolve, 300));
    await route.continue();
  });
  await choices(page);
  await button(page, 'Start').click();
  await expect(says(page)).toHaveText('The value stands still.');
  const bottle = page.getByLabel('Value on the bottle');
  await bottle.fill('7.02');
  await bottle.press('Enter');
  await expect(chip(page, 'Solution pH 10')).toBeVisible();
  await expect(error(page)).toHaveCount(0);
});

test.describe('while the value is still moving', () => {
  test.use({ state: { STEADY: '60' } });

  test('it cannot be stored, not in the pro view either', async ({ page }) => {
    await choices(page, { pro: true });
    await button(page, 'Start').click();
    await expect(chip(page, 'Solution pH 7')).toBeVisible();
    await expect(says(page)).toHaveText('Waiting until the value stands still …');
    await expect(button(page, 'Store')).toBeDisabled();
    await expect(dialog(page).getByRole('button')).toHaveText(['Cancel', 'Store']);
  });

  test('it goes on after a reload', async ({ page }) => {
    await choices(page);
    await button(page, 'Start').click();
    const bottle = page.getByLabel('Value on the bottle');
    await bottle.fill('7.02');
    await bottle.blur();
    await expect(chip(page, 'Solution pH 7.02')).toBeVisible();
    await page.reload();
    // the page says why there are no values, and leads back
    for (const title of ['pH', 'Temperature', 'Condition']) await expect(chip(page, title)).toHaveText('Calibrating');
    for (const title of ['pH', 'Temperature']) {
      await expect(card(page, title).locator('.big')).toHaveText('–');
      await expect(card(page, title)).toContainText('Until it is finished there are no values of the tank.');
    }
    await expect(button(page, 'Calibrate')).toHaveCount(0);
    await button(page, 'Continue').press('Enter');  // by keyboard: Safari does not focus a clicked button
    await expect(chip(page, 'Solution pH 7.02')).toHaveText('Step 1 of 2');
    await expect(bottle).toHaveValue('7.02');
    // a click beside the dialog does nothing now, Escape only closes it
    await page.mouse.click(5, 5);
    await expect(dialog(page)).toBeVisible();
    await page.keyboard.press('Escape');
    await expect(dialog(page)).toHaveCount(0);
    await expect(button(page, 'Continue')).toBeFocused();
    expect((await get(page, 'meter/cal')).state).toBe('waiting');
  });
});

test('giving up brings the old calibration back', async ({ page }) => {
  await choices(page, { pro: true });
  await button(page, 'Start').click();
  await store(page, 'Solution pH 7');
  await expect(chip(page, 'Solution pH 10')).toBeVisible();
  await button(page, 'Cancel').click();
  await expect(card(page, 'Calibrate')).toContainText('The EZO gets its old calibration back …');
  await expect(chip(page, 'Condition')).toHaveText('good');
  await expect(history(page)).toHaveText(['7, 10 · 97.3 %', '7, 10 · 98.9 %']);
});

test('a doubtful result can be discarded', async ({ page }) => {
  await change(page, { result: 'doubtful' });
  await choices(page, { pro: true });
  await button(page, 'Start').click();
  await store(page, 'Solution pH 7');
  await store(page, 'Solution pH 10');
  await expect(chip(page, 'Calibrated')).toHaveText('doubtful');
  await expect(fact(card(page, 'Calibrated'), 'Slope above pH 7')).toHaveText('106.8 %');
  await button(page, 'Back to the old calibration').click();
  await expect(chip(page, 'Condition')).toHaveText('good');
  await expect(history(page)).toHaveCount(2);
});

test('an EZO that keeps its old calibration to itself', async ({ page }) => {
  await change(page, { restorable: false, result: 'worn' });
  await choices(page);
  const warning = page.getByText('This EZO does not give its old calibration out.');
  await expect(warning).toHaveCount(0);
  await button(page, 'Start').click();
  await expect(warning).toBeVisible();
  await store(page, 'Solution pH 7');
  await store(page, 'Solution pH 10');
  await expect(chip(page, 'Calibrated')).toHaveText('worn');
  await expect(button(page, 'Back to the old calibration')).toHaveCount(0);
  await button(page, 'Finish').click();
  await button(page, 'Calibrate').click();
  await button(page, 'Start').click();
  await store(page, 'Solution pH 7');
  await expect(chip(page, 'Solution pH 10')).toBeVisible();
  await button(page, 'Cancel').click();
  await expect(error(page)).toHaveText('The old calibration is lost. The probe has to be calibrated again.');
});

test('why the last calibration came to nothing', async ({ page }) => {
  await open(page);
  for (const [failure, text] of [
    ['forgotten', 'The last calibration was given up because nobody went on for 30 minutes. The old one still counts.'],
    ['interrupted', 'The device was restarted during the last calibration. The old one still counts.'],
    ['not_cleared', 'The calibration could not be deleted.'],
  ]) {
    await change(page, { failure });
    await expect(error(page)).toHaveText(text);
  }
  await button(page, 'Calibrate').click();
  await button(page, 'Start').click();
  await expect(chip(page, 'Solution pH 7')).toBeVisible();
  await expect(error(page)).toHaveCount(0);
});

test('the EZO is gone in the middle', async ({ page }) => {
  const gone = dialog(page).getByText('The EZO circuit does not answer.');
  await choices(page);
  await button(page, 'Start').click();
  await store(page, 'Solution pH 7');
  await expect(chip(page, 'Solution pH 10')).toBeVisible();
  await change(page, { probe: 'no_ezo' });
  await expect(gone).toBeVisible();
  await expect(dialog(page).locator('.big')).toHaveText('– pH · 22.0 °C');
  await expect(button(page, 'Store')).toBeDisabled();
  await button(page, 'Cancel').click();
  await expect(card(page, 'Calibrate')).toContainText('The EZO gets its old calibration back …');
  await expect(gone).toBeVisible();
  await change(page, { probe: 'ok' });
  await expect(chip(page, 'Condition')).toHaveText('good');
});

test('a calibration that somebody else begins shows here', async ({ page }) => {
  await choices(page);
  const other = calibrate(page, { points: ['mid', 'low'] });
  await expect(dialog(page).locator('.chip')).toHaveText(/^Step/);
  await other;
  // and at its end the dialog closes
  await expect(dialog(page)).toHaveCount(0);
});

test('deleting the calibration', async ({ page }) => {
  await open(page);
  await expect(button(page, 'Delete calibration')).toHaveCount(0);
  await proMode(page);
  await button(page, 'Delete calibration').click();
  const question = page.getByRole('alertdialog');
  await expect(question).toContainText('Its values cannot be relied on until it is calibrated again.');
  await question.getByRole('button', { name: 'Cancel' }).click();
  await expect(chip(page, 'Condition')).toHaveText('good');
  await button(page, 'Delete calibration').click();
  await question.getByRole('button', { name: 'Delete calibration' }).click();
  await expect(card(page, 'Condition')).toContainText('Deleting the calibration …');
  await expect(chip(page, 'Condition')).toHaveText('not calibrated');
  await expect(button(page, 'Delete calibration')).toHaveCount(0);
  await expect(button(page, 'Calibrate')).toBeVisible();
});
