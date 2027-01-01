// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/condition_core.h"

#include <algorithm>
#include <cmath>

#include "lgal/civil_time.h"

namespace meter::condition {

const char* rating_name(Rating r) {
    switch (r) {
        case Rating::Unknown: return nullptr;
        case Rating::Good: return "good";
        case Rating::Aging: return "aging";
        case Rating::Worn: return "worn";
        case Rating::Doubtful: return "doubtful";
    }
    return nullptr;
}

// Good: what the data sheet of the EZO pH says about a new probe. Worn: the limits of
// manufacturers of probes. A side that was not calibrated has 100 % and does not count.
Rating rate(const Slope& s) {
    if (s.acid == 100 && s.base == 100 && !s.has_offset) return Rating::Unknown;
    const float low = std::fmin(s.acid, s.base), high = std::fmax(s.acid, s.base);
    const float offset = std::fabs(s.offset);
    if (high > 105) return Rating::Doubtful;
    if (low < 85 || offset > 30) return Rating::Worn;
    return low < 90 || offset > 15 ? Rating::Aging : Rating::Good;
}

void Records::add(const Record& r) {
    if (count < kMax) ++count;
    for (int i = count - 1; i > 0; --i) record[i] = record[i - 1];
    record[0] = r;
}

void Records::drop_newest() {
    if (count) --count;
    for (int i = 0; i < count; ++i) record[i] = record[i + 1];
}

int64_t Records::calibrated_at(Kind kind, int points) const {
    for (int i = 0; i < count && points > 0; ++i)
        if (record[i].kind == kind) return record[i].utc;
    return 0;
}

uint8_t Records::bottle(Kind kind) const {
    for (int i = 0; i < count; ++i)
        if (record[i].kind == kind && record[i].count) return record[i].steps[record[i].count - 1].bottle;
    return cal::kBottle;
}

bool valid(const Records& r) {
    if (r.count < 0 || r.count > Records::kMax) return false;
    for (int i = 0; i < r.count; ++i)
        if (r.record[i].count > cal::Run::kSteps) return false;
    return true;
}

int64_t due_at(Kind kind, int64_t calibrated_at, int months, const lgal::tz::Zone& zone) {
    if (kind != Kind::Ph || months <= 0 || calibrated_at <= 0) return 0;
    const int64_t local = lgal::tz::to_local(zone, calibrated_at);
    const auto t = lgal::civil::from_unix(local);
    const auto first_of = [&t](int month) {  // 0 = January of the year of the calibration
        return lgal::civil::days_from_civil(t.year + month / 12, static_cast<unsigned>(month % 12 + 1), 1);
    };
    const int month = t.month - 1 + months;
    const int64_t day = std::min(first_of(month) + t.day, first_of(month + 1)) - 1;  // a short month: its last day
    return lgal::tz::to_utc(zone, day * 86400 + local % 86400);
}

}  // namespace meter::condition
