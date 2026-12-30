// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The pages of the meter are accessible, in the light and the dark theme (checks.js of the core)
import { accessibility } from '../../../components/lgal_core/tests/e2e/checks.js';
import { chip, expect, open, proMode, test } from './fixtures.js';

for (const theme of ['light', 'dark']) {
  test.describe(theme, () => {
    test.use({ state: { TEMPERATURE: 'no_sensor' } });  // a fault as well

    test(`@axe the pages of the meter (${theme})`, async ({ page }) => {
      await page.emulateMedia({ colorScheme: theme });
      await open(page);
      await proMode(page);
      await expect(chip(page, 'Condition')).toBeVisible();
      expect((await accessibility(page, 'probe')).join('\n')).toBe('');
    });
  });
}
