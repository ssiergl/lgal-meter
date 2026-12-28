// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/condition_core.h"

#include <cmath>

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

bool valid(const Records& r) {
    if (r.count < 0 || r.count > Records::kMax) return false;
    for (int i = 0; i < r.count; ++i)
        if (r.record[i].count > cal::Run::kSteps) return false;
    return true;
}

bool due(Kind kind, int64_t calibrated_at, int months, int64_t now) {
    if (kind != Kind::Ph || months <= 0 || calibrated_at <= 0 || now < calibrated_at) return false;
    return now - calibrated_at >= int64_t(months) * 2629746;  // 30.44 days
}

}  // namespace meter::condition
