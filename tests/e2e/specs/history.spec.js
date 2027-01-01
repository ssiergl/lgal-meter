// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The history: the readings as charts and as a table, what has happened, the export
import { readFileSync } from 'node:fs';
import { card, expect, get, open, proMode, test } from './fixtures.js';

const readings = page => card(page, 'Readings');
const chart = (page, name) => readings(page).locator('.hc', { has: page.locator('b', { hasText: name }) });
const said = c => c.locator('.hc-read');
const period = (page, name) => page.getByRole('radio', { name, exact: true }).click();
const celsius = '2[456]\\.\\d';  // made up in the mock, it depends on the time of the day
const put = (page, data) => page.request.put('api/v1/meter/config', { data });

// Points at a chart, x from 0 on the left to 1 on the right
async function point(c, x) {
  const { width } = await c.locator('svg').boundingBox();
  await c.locator('svg').hover({ position: { x: width * x, y: 60 } });
}

test('the readings of the last day', async ({ page }) => {
  await open(page, '#/history');
  const ph = chart(page, 'pH'), temperature = chart(page, 'Temperature (°C)');
  await expect(readings(page).locator('.hc')).toHaveCount(2);
  await expect(ph.locator('svg')).toHaveAttribute('aria-label', /^pH: 8\.\d\d to 8\.\d\d$/);
  await expect(readings(page)).toContainText('Kept for 90 days.');
  // one moment, in both charts
  await point(ph, 0.5);
  await expect(said(ph)).toHaveText(/^\w{3}, \d\d\/\d\d, \d\d:\d\d: 8\.\d\d pH \(8\.\d\d to 8\.\d\d\)$/);
  await expect(said(temperature)).toHaveText(new RegExp(`^\\w{3}, \\d\\d/\\d\\d, \\d\\d:\\d\\d: ${celsius} °C \\(${celsius} to ${celsius}\\)$`));
  expect((await said(ph).textContent()).slice(0, 17)).toBe((await said(temperature).textContent()).slice(0, 17));
  await page.getByRole('heading', { level: 1 }).hover();
  await expect(said(ph)).toHaveText('');
  // the events and the export are in the pro view
  await expect(card(page, 'Events')).toHaveCount(0);
  await expect(page.getByText('CSV export')).toHaveCount(0);
});

test('the same as a table', async ({ page }) => {
  await open(page, '#/history');
  const rows = readings(page).locator('tbody tr');
  await readings(page).getByText('Show as table').click();
  expect([24, 25]).toContain(await rows.count());  // an hour that has begun
  await expect(rows.first().locator('td').first()).toHaveText(/^\w{3} \d\d:00$/);
  await period(page, '7 days');
  await expect(rows).toHaveCount(7);
  await expect(rows.first().locator('td').first()).toHaveText(/^\w{3}, \d\d\/\d\d$/);
  for (const row of await rows.all()) {
    const [low, mean, high] = (await row.locator('td').allTextContents()).slice(1, 4).map(Number);
    expect(low).toBeLessThanOrEqual(mean);
    expect(mean).toBeLessThanOrEqual(high);
  }
});

test('a period of whole days', async ({ page }) => {
  await open(page, '#/history');
  await period(page, 'Period');
  const from = page.getByLabel('From', { exact: true }), to = page.getByLabel('To', { exact: true }), rows = readings(page).locator('tbody tr');
  const ago = days => { const d = new Date(); d.setDate(d.getDate() - days); return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`; };
  await expect(from).toHaveValue(ago(1));
  await expect(to).toHaveValue(ago(0));
  await from.fill(ago(20));
  await to.fill(ago(16));
  await expect(rows).toHaveCount(5);
  await point(chart(page, 'pH'), 0.5);
  await expect(said(chart(page, 'pH'))).toHaveText(/[78]\.\d\d pH/);
  // only what the device still has, and never the end before the beginning
  await from.fill('2020-01-01');
  await expect(from).toHaveValue(ago(89));
  await to.fill(ago(30));
  await from.fill(ago(10));
  await expect(to).toHaveValue(ago(10));
  await expect(rows.first().locator('td').first()).toHaveText(/:00$/);  // a single day has hours
});

test('limits and calibrations', async ({ page }) => {
  await open(page, '#/history');
  await period(page, '7 days');
  await expect(chart(page, 'pH').locator('.hc-mark')).toHaveCount(1);
  await expect(chart(page, 'Temperature').locator('.hc-mark')).toHaveCount(0);
  await expect(readings(page)).toContainText('Dot under the axis: the probe was calibrated.');
  await expect(readings(page).locator('.hc-limit')).toHaveCount(0);
  await put(page, { limits: { ph: { low: 8.15, high: 9 }, celsius: { high: 26.5 } } });
  await page.reload();
  await period(page, '7 days');
  await expect(chart(page, 'pH').locator('.hc-limits')).toHaveText('Limits 8.15 to 9.00');
  await expect(chart(page, 'pH').locator('.hc-limit')).toHaveCount(1);  // the other one is far away
  await expect(chart(page, 'Temperature').locator('.hc-limits')).toHaveText('Limits ≤ 26.5 °C');
});

test('what has happened', async ({ page }) => {
  await open(page, '#/history');
  await proMode(page);
  const events = card(page, 'Events'), list = events.locator('li');
  await expect(events).toContainText('No events in this period.');
  await period(page, '7 days');
  await expect(list.first()).toContainText('Calibrated');
  await expect(list.first()).toContainText('good');
  await expect(list.filter({ hasText: 'Alarm' })).toContainText('Temperature: Too high');
  await expect(list.filter({ hasText: 'Warning' })).toContainText('Temperature: No sensor');
  await expect(list.filter({ hasText: 'Firmware updated' })).toContainText(/0\.0\.9 → \d+\.\d+\.\d+/);
  const all = await list.count();
  await events.getByRole('combobox').selectOption('Calibration');
  await expect(list).toHaveCount(1);
  await events.getByRole('combobox').selectOption('All');
  await expect(list).toHaveCount(all);
  // something new, and more than one page
  for (let i = 0; i < 60; i++) await put(page, i % 2 ? { remind_months: 6 } : { limits: { ph: { high: 9 } } });
  await period(page, '24 h');
  await expect(list).toHaveCount(50);
  await expect(list.first()).toContainText('Settings changed');
  await expect(list.first()).toContainText('Probe');
  await expect(list.first()).toContainText('Browser');
  await expect(list.nth(1)).toContainText('Limits');
  await events.getByRole('button', { name: 'Load more' }).click();
  await expect(list).toHaveCount(60);
  await expect(events.getByRole('button', { name: 'Load more' })).toHaveCount(0);
});

test('the export', async ({ page }) => {
  await open(page, '#/history');
  await proMode(page);
  const [file] = await Promise.all([page.waitForEvent('download'), page.getByRole('link', { name: 'CSV export' }).click()]);
  expect(file.suggestedFilename()).toBe('lgal-meter.csv');
  const rows = readFileSync(await file.path(), 'utf8').split('\r\n');
  expect(rows[0]).toBe('utc,time,ph,us_cm,psu,celsius');
  expect(rows[1]).toMatch(/^\d{10},\d{4}-\d\d-\d\d \d\d:\d\d,8\.\d{3},,,2[456]\.\d\d$/);
  expect(rows.length).toBeGreaterThan(1430);
});

test('the last day on the page of the probe leads to it', async ({ page }) => {
  await open(page);
  await expect(card(page, 'Temperature').locator('.day')).toHaveText(new RegExp(`^24 h: ${celsius} to ${celsius}$`));
  await card(page, 'pH').getByRole('link', { name: /^24 h: 8\.\d\d to 8\.\d\d$/ }).click();
  await expect(page.getByRole('heading', { level: 1 })).toHaveText('History');
});

test.describe('a new device', () => {
  test.use({ state: { PAST: 'none', PROBE: 'no_ezo', TEMPERATURE: 'no_sensor' } });

  test('there is nothing yet', async ({ page }) => {
    await open(page, '#/history');
    await expect(readings(page)).toContainText('Nothing was measured in this period.');
    await expect(readings(page).locator('.hc')).toHaveCount(0);
    // only the faults it started with
    await expect(async () => expect((await get(page, 'meter/events')).events).toHaveLength(2)).toPass();
    await proMode(page);
    await expect(card(page, 'Events').locator('li')).toHaveText([/Warning.*Temperature: No sensor/, /Warning.*Probe: No EZO/]);
    await page.goto('./#/');
    await expect(card(page, 'pH').locator('.big')).toHaveText('–');
    await expect(page.locator('.day')).toHaveCount(0);
  });
});

test.describe('LGAL Meter EC', () => {
  test.use({ state: { KIND: 'ec' } });

  test('salinity in sea water, conductivity in fresh water', async ({ page }) => {
    await open(page, '#/history');
    await point(chart(page, 'Salinity (PSU)'), 0.5);
    await expect(said(chart(page, 'Salinity (PSU)'))).toHaveText(/: 3[45]\.\d PSU \(/);
    await expect(readings(page).locator('.hc')).toHaveCount(2);
    await put(page, { water: 'fresh' });
    await page.reload();
    await point(chart(page, 'Conductivity (µS/cm)'), 0.5);
    await expect(said(chart(page, 'Conductivity (µS/cm)'))).toHaveText(/: 4\d\d µS\/cm \(/);
    await expect(chart(page, 'Salinity')).toHaveCount(0);
  });
});

test.describe('LGAL Meter Temp', () => {
  test.use({ state: { KIND: 'temp' } });

  test('only the temperature', async ({ page }) => {
    await open(page, '#/history');
    await expect(chart(page, 'Temperature')).toBeVisible();
    await expect(readings(page).locator('.hc')).toHaveCount(1);
    expect(Object.keys(await get(page, 'meter/history?from=1&to=60'))).toEqual(['keep_days', 'from', 'step', 'count']);
  });
});
