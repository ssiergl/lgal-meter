// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The pages of the meter at phone size (projects "phone" and "iphone"), in every language, because German,
// French or Polish texts are much longer than English ones
import { overflow } from '../../../components/lgal_core/tests/e2e/checks.js';
import { expect, open, proMode, test } from './fixtures.js';

// so far the texts of the meter are only there in English
test.use({ allowErrors: /status of 404 .*\/ui\/lang\// });

for (const lang of ['en', 'de', 'fr', 'es', 'it', 'nl', 'pl', 'tr', 'zh']) {
  for (const kind of ['ph', 'ec', 'temp']) {
    test.describe(`${kind} ${lang}`, () => {
      test.use({ state: { LANGUAGE: lang, KIND: kind, TEMPERATURE: 'no_converter' } });

      test(`@phone layout fits (${kind}, ${lang})`, async ({ page }) => {
        await open(page);
        await expect(page.locator('html')).toHaveAttribute('lang', lang);
        await proMode(page);
        const found = [];
        for (const hash of ['#/']) {
          await open(page, hash);
          await expect(page.locator('main .card').first()).toBeVisible();
          found.push(...(await overflow(page)).map(o => `${hash}: ${o}`));
        }
        expect(found.join('\n')).toBe('');
      });
    });
  }
}
