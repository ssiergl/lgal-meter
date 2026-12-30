// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Data of the meter for all views, in the store of the core (lgal/lib/store.js):
//   meter   GET /api/v1/meter/state   readings and state of the probe and the temperature
//   cal     GET /api/v1/meter/cal     how far a calibration is
//   config  GET /api/v1/meter/config  settings, every 60 s
//   details GET /api/v1/meter/probe   what is behind the rating of the probe, its last calibrations, every 60 s
// Every status message of the WebSocket has the first two as well. Without it they are asked for every 2 s.
import { liveOpen, onLive } from 'lgal/lib/api.js';
import { addData, emit, state } from 'lgal/lib/store.js';

const often = () => (liveOpen() ? 60000 : 2000);
addData('meter', 'api/v1/meter/state', often);
addData('cal', 'api/v1/meter/cal', often);
addData('config', 'api/v1/meter/config', 60000);
export const loadDetails = addData('details', 'api/v1/meter/probe', 60000);

onLive('status', m => {
  state.meter = { probe: m.probe, temperature: m.temperature };
  state.cal = m.cal;
  emit();
});

// Somebody is calibrating. When the EZO gets its old calibration back that is over already.
export const calibrating = s => !!s.cal && !['idle', 'restoring'].includes(s.cal.state);
