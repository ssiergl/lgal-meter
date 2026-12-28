// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Condition of the probe (docs/technical.md 7.3): what the slope of a pH probe says, the last
// calibrations, and when it is time for the next one. Pure logic, host-tested
// (tests/host/test_condition.cpp); condition.h keeps the calibrations in flash.

#include <cstdint>

#include "meter/cal_core.h"

namespace meter::condition {

using ezo::Kind;
using ezo::Slope;

enum class Rating : uint8_t {
    Unknown,   // the slope is not known
    Good,      // like a new probe
    Aging,
    Worn,      // it has to be cleaned, or replaced
    Doubtful,  // steeper than any probe: a solution was not what its bottle says
};
const char* rating_name(Rating r);  // "good", "aging", "worn", "doubtful" or nullptr
Rating rate(const Slope& s);

// A calibration that was completed with this device
struct Record {
    int64_t utc = 0;  // 0: it did not know the time
    Kind kind = Kind::None;
    uint8_t count = 0;
    cal::Step steps[cal::Run::kSteps];
    bool has_slope = false;
    Slope slope;
};

// The last ones, the newest first
struct Records {
    static constexpr int kMax = 8;
    int32_t count = 0;
    Record record[kMax];

    void add(const Record& r);
    void drop_newest();
    // When was the calibration done that an EZO with so many points has now? 0: not known
    int64_t calibrated_at(Kind kind, int points) const;
};
bool valid(const Records& r);

// Is it time to calibrate again? Never for a conductivity probe, nothing in it wears out.
// months: 0 = no reminder; now: UTC, 0 = not known
bool due(Kind kind, int64_t calibrated_at, int months, int64_t now);

}  // namespace meter::condition
