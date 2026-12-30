// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/limits_core.h"

#include <cmath>

namespace meter::limits {

namespace {
bool same(float a, float b) { return a == b || (std::isnan(a) && std::isnan(b)); }

// A limit that is not there is NAN, and nothing is smaller or larger than that
Side side(float value, const config::Range& r) {
    if (value < r.low) return Side::Low;
    return value > r.high ? Side::High : Side::Within;
}
}  // namespace

const char* side_name(Side s) {
    switch (s) {
        case Side::Within: return nullptr;
        case Side::Low: return "low";
        case Side::High: return "high";
    }
    return nullptr;
}

Side Watch::update(bool known, float value, const config::Range& r, float back, uint32_t now_ms) {
    const Side now = known ? side(value, r) : Side::Within;
    // without a value there is nothing to report, and with other limits only what is so with these as well
    if (!known || !same(r.low, range_.low) || !same(r.high, range_.high)) {
        if (now != side_) side_ = Side::Within;
        range_ = r;
    }
    if ((side_ == Side::Low && value >= r.low + back) || (side_ == Side::High && value <= r.high - back)) side_ = Side::Within;
    if (now != beyond_) {
        beyond_ = now;
        since_ms_ = now_ms;
    }
    if (now != Side::Within && now_ms - since_ms_ >= kDelayMs) side_ = now;
    return side_;
}

Status Watches::update(const config::Config& c, ezo::Kind kind, probe::State probe, const ezo::Reading& value,
                       temperature::State temperature, float celsius, uint32_t now_ms) {
    // An EZO that is not calibrated has a value as well, but not one to rely on
    const bool known = probe == probe::State::Ok;
    Status s;
    if (kind != ezo::Kind::Ec) {
        s.probe = probe_.update(known, value.value, c.limits.ph, 0.05f, now_ms);
    } else if (c.water == config::Water::Sea) {
        s.value = "salinity";
        s.probe = probe_.update(known, value.salinity, c.limits.salinity, 0.3f, now_ms);
    } else {
        s.value = "conductivity";
        s.probe = probe_.update(known, value.value, c.limits.conductivity, value.value * 0.01f, now_ms);
    }
    const temperature::State water = temperature::of_water(temperature, probe == probe::State::Calibrating);
    s.temperature = temperature_.update(water == temperature::State::Ok, celsius, c.limits.celsius, 0.2f, now_ms);
    return s;
}

}  // namespace meter::limits
