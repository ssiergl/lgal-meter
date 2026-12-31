// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The history of history_core.h in flash, on the partition "storage". A task of its own writes it, so that nobody
// waits for the flash. Without a valid time nothing is kept.

#include "esp_err.h"
#include "meter/alarms.h"
#include "meter/history_core.h"
#include "meter/readings.h"

namespace meter::history {

esp_err_t init();  // the meter works without it as well
void watch(const Readings& r, const alarms::Output& a);  // regularly, only from the main loop

// Something has happened. Any task
void note(const char* code, const char* what = "", By by = By::Device);

// What a "settings" event of lgal/events.h changed, besides the areas of the core
inline constexpr int32_t kMeasuring = 100, kLimits = 101;

// Any task
std::vector<Entry> values(int64_t day);
std::vector<Event> events(const Query& q);

}  // namespace meter::history
