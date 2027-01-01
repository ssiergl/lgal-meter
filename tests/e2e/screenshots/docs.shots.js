// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Takes the screenshots of the docs, see screenshots.config.js. Every picture exists per language
// (docs/images/en/, docs/images/de/); the guides use the dark theme, the README shows the page of the
// probe in the theme of the reader (light and dark).
import { randomBytes } from 'node:crypto';
import { mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { expect, fillLogin, labelPassword, test } from '../../../components/lgal_core/tests/e2e/fixtures.js';
import { desktop as chrome, phone as pixel } from '../screenshots.config.js';

const root = new URL('../../../', import.meta.url);
const read = (file, dir) => readFileSync(new URL(file, dir), 'utf8');

// Texts of the web UI, those of the core with its display and then those of the meter, which replace them:
// English from the code (add({...}) of each file), every other language from lang/<code>.json; the shots
// find cards and buttons by their texts in the language of the picture
const english = {};
const wwws = ['components/lgal_core/www/ui/', 'components/lgal_core/optional/lgal_display/www/', 'components/webui/www/']
  .map(dir => new URL(dir, root));
for (const www of wwws) {
  for (const f of readdirSync(www, { recursive: true }).filter(name => name.endsWith('.js'))) {
    for (const m of read(f, www).matchAll(/'([a-z0-9_.]+)': '((?:[^'\\]|\\.)*)'/g)) english[m[1]] = m[2];
  }
}
// those of the display, the ones of the meter come first
const onDisplay = lang => Object.assign({}, ...['components/lgal_core/optional/lgal_display', 'components/meter_display']
  .map(dir => JSON.parse(read(`${dir}/lang/${lang}.json`, root))));
const textsOf = lang => (lang === 'en' ? english : Object.assign({}, ...wwws.map(www => JSON.parse(read(`lang/${lang}.json`, www)))));
const exact = s => new RegExp('^\\s*' + s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&') + '\\s*$');

const languageName = { en: 'English', de: 'Deutsch' };
const locales = { en: 'en-GB', de: 'de-DE' };
const desktop = { ...chrome, viewport: { width: 1280, height: 700 }, deviceScaleFactor: 1.5 };
// cards are taken from a tall window, so that no card has to scroll under the sticky header
const tall = { ...desktop, viewport: { width: 1280, height: 2400 } };
// here a card of the page of the probe is as wide as one of the settings page
const narrow = { ...desktop, viewport: { width: 412, height: 2400 } };
const phone = { ...pixel, deviceScaleFactor: 2 };

const out = lang => {
  const dir = new URL(`docs/images/${lang}/`, root).pathname;
  mkdirSync(dir, { recursive: true });
  return name => dir + name + '.png';
};

// A page in a fresh browser with language, theme and view fixed before the first paint
async function start(browser, baseURL, lang, { theme = 'dark', mode = 'beginner', screen = desktop } = {}) {
  const ctx = await browser.newContext({ ...screen, baseURL, locale: locales[lang], colorScheme: theme, reducedMotion: 'reduce' });
  await ctx.addInitScript(([l, th, m]) => {
    localStorage.setItem('lgal.lang', l);
    localStorage.setItem('lgal.theme', th);
    localStorage.setItem('lgal.mode', m);
  }, [lang, theme, mode]);
  return ctx.newPage();
}

async function settle(page, ms = 600) {
  await page.evaluate(() => document.fonts.ready);
  await page.waitForTimeout(ms);
}

// Opens a page of the app and waits until the live data is there and the page stands still
async function open(page, hash) {
  await page.goto('./' + hash);
  await expect(page.locator('header .live.on')).toHaveCount(1);
  await expect(page.locator('main h1').first()).toBeVisible();
  await settle(page);
}

// The whole page with the window as tall as the page: a full-page shot would leave the reef (fixed
// to the bottom of the window) in the middle of the picture
async function whole(page, path) {
  const height = await page.evaluate(() => document.documentElement.scrollHeight);
  await page.setViewportSize({ width: page.viewportSize().width, height });
  await settle(page, 400);
  await page.screenshot({ path });
}

for (const lang of ['en', 'de']) {
  const file = out(lang);
  const t = key => {
    const v = textsOf(lang)[key];
    if (!v) throw new Error(`no ${lang} text for ${key}`);
    return v;
  };
  const card = (page, key) => page.locator('main :is(section, form).card').filter({ has: page.locator('h2', { hasText: exact(t(key)) }) }).first();
  const button = (page, key) => page.getByRole('button', { name: exact(t(key)) });

  test.describe('signed out', () => {
    test.use({ signedIn: false, state: { DEMO: '1', LANGUAGE: lang } });

    test(`sign-in page ${lang}`, async ({ browser, device }) => {
      const page = await start(browser, device, lang, { screen: phone });
      await page.goto('login');
      await expect(page.locator('input[type=password]').first()).toBeVisible();
      await settle(page, 800);
      await page.screenshot({ path: file('sign-in') });
    });
  });

  // The setup from the factory state, step by step on a phone: the window of its browser, as the other
  // pictures of the phone; the admin password is a random one (only dots in the picture)
  test.describe('before the setup', () => {
    test.use({ signedIn: false, state: { DEMO: '1', FACTORY: '1', LANGUAGE: lang } });

    test(`setup ${lang}`, async ({ browser, device }) => {
      const page = await start(browser, device, lang, { screen: phone });
      const step = async (n, name) => {
        await expect(page.locator('#stepno')).toContainText(String(n));
        await settle(page);
        await page.screenshot({ path: file(name) });
      };
      await page.goto('setup');
      await step(1, 'setup-1-language');
      await page.locator('#langs').getByRole('button', { name: languageName[lang] }).click();
      const pw = 'demo-' + randomBytes(8).toString('hex');
      await page.locator('#pw1').fill(pw);
      await page.locator('#pw2').fill(pw);
      await step(2, 'setup-2-password');  // the device password field is plain text: empty here
      await page.locator('#pw0').fill(labelPassword);
      await page.locator('#f_pw button').click();
      await expect(page).toHaveURL(/\/login/);
      await fillLogin(page, pw);
      await expect(page).toHaveURL(/\/setup/);
      await expect(page.locator('#next')).toBeEnabled();
      await step(3, 'setup-3-network');
      await page.locator('input[name=via][value=wlan]').check();
      await page.locator('#scan').click();
      await expect(page.locator('#nets button').first()).toBeVisible({ timeout: 10_000 });
      await step(3, 'setup-3-wifi');
      await page.locator('input[name=via][value=lan]').check();
      await page.locator('#next').click();
      await expect(page.locator('#timest')).not.toBeEmpty();
      await step(4, 'setup-4-time');
      await page.locator('#next').click();
      await step(5, 'setup-5-finish');
    });
  });

  // It takes every browser as signed in
  test.describe('set up', () => {
    test.use({ state: { DEMO: '1', LANGUAGE: lang, STRICT_AUTH: '0', STEADY: '6' } });

    // with limits, so that the pages show them; nothing is beyond one
    const limits = { ph: { low: 7.8, high: 8.5 }, celsius: { low: 24, high: 27 } };
    test.beforeEach(async ({ request, device }) => {
      expect((await request.put(device + 'api/v1/meter/config', { data: { limits } })).ok()).toBe(true);
    });

    test(`probe ${lang}`, async ({ browser, device }) => {
      for (const theme of ['dark', 'light']) {
        const page = await start(browser, device, lang, { theme });
        await open(page, '#/');
        await whole(page, file('probe-' + theme));
      }
      const page = await start(browser, device, lang, { screen: phone });
      await open(page, '#/');
      await page.screenshot({ path: file('probe-phone') });
      const pro = await start(browser, device, lang, { mode: 'pro' });
      await open(pro, '#/');
      await whole(pro, file('probe-pro'));
    });

    test(`history ${lang}`, async ({ browser, device }) => {
      const page = await start(browser, device, lang);
      await open(page, '#/history');
      await page.getByRole('radio', { name: t('hi.days').replace('{n}', 7) }).click();
      await expect(page.locator('main .hc-line').first()).toBeVisible();
      await whole(page, file('history'));
    });

    test(`dialogs ${lang}`, async ({ browser, device }) => {
      const page = await start(browser, device, lang);
      const dialog = page.getByRole('dialog');  // in German "Store" and the "Save" of the page below are the same word
      const shot = async name => {
        await settle(page, 300);
        await dialog.screenshot({ path: file(name) });
      };
      await open(page, '#/');
      await button(page, 'ad.open').click();
      await dialog.locator('input').fill(lang === 'de' ? '25,2' : '25.2');
      await shot('adjust');
      await page.keyboard.press('Escape');
      await button(page, 'cb.title').click();
      await shot('calibrate-start');
      await button(dialog, 'cb.start').click();
      // on the way: the value has nearly arrived
      await expect.poll(() => dialog.locator('.steady .bar i').evaluate(i => parseInt(i.style.width, 10)), { timeout: 15_000 }).toBeGreaterThan(55);
      await shot('calibrate-point');
      for (let point = 0; point < 2; ++point) {
        await expect(button(dialog, 'cb.store')).toBeEnabled({ timeout: 15_000 });
        await button(dialog, 'cb.store').click();
        await expect(button(dialog, 'cb.store')).not.toBeEnabled();
      }
      await expect(button(dialog, 'cb.finish')).toBeEnabled();
      await shot('calibrate-done');
    });

    test(`settings ${lang}`, async ({ browser, device }) => {
      const cards = async (page, hash, names) => {
        await open(page, hash);
        for (const [key, name] of names) await card(page, key).screenshot({ path: file(name) });
      };
      const page = await start(browser, device, lang, { screen: tall });
      await cards(page, '#/settings', [['dp.title', 'display-settings'], ['ac.title', 'account'], ['led.title', 'led']]);
      await cards(page, '#/maintenance', [['mt.rel', 'updates']]);
      await cards(await start(browser, device, lang, { mode: 'pro', screen: tall }), '#/settings', [['mq.title', 'mqtt']]);
      await cards(await start(browser, device, lang, { screen: narrow }), '#/', [['me.title', 'probe-settings'], ['li.title', 'limits']]);
    });
  });
}

// The display, with the pictures of the firmware (tools/mock/display.py): one after the other, the first one builds
// the program that draws them
test.describe('at the device', () => {
  test.describe.configure({ mode: 'serial' });
  for (const lang of ['en', 'de']) {
    test.describe(lang, () => {
      test.use({ state: { DEMO: '1', LANGUAGE: lang, STRICT_AUTH: '0', STEADY: '4' } });

      test(`display ${lang}`, async ({ browser, device, request }) => {
        const file = out(lang), texts = onDisplay(lang);
        const context = await browser.newContext({ baseURL: device, viewport: { width: 1200, height: 860 }, deviceScaleFactor: 1.5, reducedMotion: 'reduce' });
        const page = await context.newPage();
        const shows = (name, timeout = 10_000) =>
          expect.poll(() => page.locator('#picture').getAttribute('alt'), { timeout }).toContain(texts[name]);
        const press = async (key, ms = 150) => {
          await page.keyboard.down(key);
          await page.waitForTimeout(ms);
          await page.keyboard.up(key);
          await page.waitForTimeout(400);
        };
        const save = async name => {
          await page.waitForTimeout(400);
          writeFileSync(file(name), await (await request.get(device + 'mock/display.png')).body());
        };
        const left = 'ArrowLeft', right = 'ArrowRight';

        await page.goto('mock/display');
        await shows('all_ok', 100_000);
        await page.addStyleTag({ content: 'body { background: transparent !important; } .front { box-shadow: none !important; }' });
        await page.locator('.front').screenshot({ path: file('display-front'), omitBackground: true });
        await press(left);
        await press(left);
        await shows('slope');
        await save('display-probe');
        await press(right);
        await shows('menu');
        await save('display-menu');
        await press(right, 3300);
        await shows('do_ph');
        await shows('steady', 20_000);
        await save('display-calibrate');
        await press(left);
        await press(right);
        await shows('all_ok');
        const limits = { celsius: { low: 24, high: 25 } };
        expect((await request.put(device + 'api/v1/meter/config', { data: { limits } })).ok()).toBe(true);
        await shows('temperature_high');
        await save('display-alarm');
      });
    });
  }
});
