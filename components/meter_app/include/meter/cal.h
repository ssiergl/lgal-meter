// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// A calibration on the device. The EZO belongs to the task of probe.cpp, so requests only change
// the state of cal_core.h, and the task does what follows from it. What the EZO had before is kept
// in flash until the new calibration is complete: after a power cut it gets it back.

#include "meter/cal_core.h"

namespace meter::cal {

Error request(const Request& r);  // any task
Run status();                     // any task
bool running();                   // any task
bool busy();                      // any task: neither an update nor another restart now (Run::busy)

// For the task of probe.cpp
void init();
// The next step of a running calibration, up to a few seconds. kind: of the EZO, None when it does
// not answer; water: temperature of the tank in °C, for the probe when it is back in it.
// false: the EZO does not answer now.
bool step(Kind kind, float water);

}  // namespace meter::cal
