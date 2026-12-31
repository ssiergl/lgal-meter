// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Web UI of the meter: its pages in the frame of the core (lgal/app.js).
import { startApp } from 'lgal/app.js';
import { html } from 'lgal/lib/html.js';
import { calibrating } from './lib/data.js';
import './lib/texts.js';
import { History } from './views/history.js';
import { Probe } from './views/probe.js';

startApp({
  name: 'LGAL Meter',
  pages: {
    home: { icon: 'M10 3h4v11a2 2 0 0 1-4 0zM10 7h4M5 17.5c1.2-1 2.3-1 3.5 0M15.5 17.5c1.2-1 2.3-1 3.5 0M5 21c2.3-1.6 4.7 1.6 7 0s4.7 1.6 7 0', view: () => html`<${Probe}/>` },
    history: { icon: 'M4 20h16M7 20v-6M12 20V6M17 20v-9', view: () => html`<${History}/>` },
  },
  topics: { state: ['probe/state', 'temperature/state'], control: [] },
  busy: calibrating,
});
