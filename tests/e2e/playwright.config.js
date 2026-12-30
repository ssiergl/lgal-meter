// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Browser tests of the pages of the meter (specs/), with the set-up of the core: every test starts a mock
// of its own (tools/mock/meter.py). The pages of the core are tested there. How to install and run
// Playwright: components/lgal_core/tests/e2e/config.js.
import { e2e } from '../../components/lgal_core/tests/e2e/config.js';

export default e2e(new URL('../../tools/mock/meter.py', import.meta.url));
