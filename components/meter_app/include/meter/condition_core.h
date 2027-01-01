// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Condition of the probe (docs/technical.md 7.3): what the slope of a pH probe says, the last
// calibrations, and when it is time for the next one. Pure logic, host-tested
// (tests/host/test_condition.cpp); condition.h keeps the calibrations in flash.

#include <cstdint>

#include "lgal/posix_tz.h"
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
    uint8_t bottle(Kind kind) const;  // °C that the last solution of the last calibration was for (cal::Step)
};
bool valid(const Records& r);

// When is it time to calibrate again? On the same day so many months later (0 = no reminder), as the
// calendar in this time zone has it. UTC, 0 = never, or it is not known when that was done. Never for a
// conductivity probe, nothing in it wears out
int64_t due_at(Kind kind, int64_t calibrated_at, int months, const lgal::tz::Zone& zone);

}  // namespace meter::condition
