// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Texts of the core that say more on the meter, and the error codes of its API.
import { add } from 'lgal/lib/i18n.js';

add({
  en: {
    // Header
    'nav.home': 'Probe',
    'nosupply': 'No 12–24 V supply – nothing is measured, LAN and clock module are off. Connect the power supply; the device then restarts by itself.',
    // Settings
    'set.mode.hint': 'Simple shows what daily use needs. Pro adds details of the probe, more choices when calibrating, the events and the export of the history, and the options of the network and MQTT. Settings made in Pro stay active in Simple. Stored in this browser.',
    'led.s.critical': 'Red, fast blinking – alarm: a value beyond its limit, no 12–24 V supply, or emergency mode (measuring without the network)',
    'led.s.service': 'Magenta pulsing – a calibration is running',
    'led.s.warning': 'Yellow, slow blinking – warning: no usable value of the probe or the temperature, probe not calibrated, no network, no valid time, clock module faulty or supply too low',
    'led.n.service': 'Magenta – calibration',
    'led.why': 'The page of the probe shows what it is about.',
    'mq.control.h': 'Home Assistant – and anyone with access to the broker – can then install updates of the firmware.',
    // Maintenance
    'mt.busy': 'A calibration is running – the update is possible once it has finished.',
    'mt.restart.hint': 'Settings and calibration are kept. A calibration that is running is given up.',
    'mt.fac.h': 'Deletes everything: settings, history, dates of the calibrations, passwords and API keys. The probe stays calibrated. Afterwards the device starts the first-time setup again (setup Wi-Fi and the password on the label).',
  },
});

add({
  en: {
    'err.calibration_running': 'A calibration is running – try again when it has finished',
  },
});
