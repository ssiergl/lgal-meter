// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The calibrations of condition_core.h, kept in flash (NVS).

#include "meter/condition_core.h"

namespace meter::condition {

Records records();                              // any task
int64_t calibrated_at(Kind kind, int points);  // any task, as in Records
uint8_t bottle(Kind kind);                     // any task, as in Records

// For the task of probe.cpp
void init();
void add(const Record& r);
void drop_newest();  // the EZO has the calibration from before again

}  // namespace meter::condition
