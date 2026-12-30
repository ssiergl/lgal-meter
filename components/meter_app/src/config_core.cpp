// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/config_core.h"

#include <utility>

namespace meter::config {

namespace {
// The limits by their name in the API, which is that of the value (state_json.h)
struct Limit {
    const char* name;
    Range Limits::* range;
    float max;  // the smallest is 0
    int decimals;
};
constexpr Limit kLimits[] = {
    {"ph", &Limits::ph, 14, 2},
    {"psu", &Limits::salinity, 50, 2},
    {"us_cm", &Limits::conductivity, 500000, 0},
    {"celsius", &Limits::celsius, kMaxCelsius, 2},
};

bool valid(const Range& r, float max) {
    const auto possible = [max](float v) { return std::isnan(v) || (v >= 0 && v <= max); };
    return possible(r.low) && possible(r.high) && !(r.low >= r.high);  // with NAN this is never true
}

// null = no limit; one that is not given stays
bool parse_limit(const lgal::JsonValue& v, int decimals, float* out) {
    if (!v.valid()) return true;
    if (v.is_null()) {
        *out = NAN;
        return true;
    }
    const int scale = decimals ? 100 : 1;
    int64_t n = 0;
    if (!v.get_decimal(scale, &n)) return false;
    *out = static_cast<float>(n) / static_cast<float>(scale);
    return true;
}

bool parse(const lgal::JsonValue& v, Limits* out, const char** field) {
    *field = "limits";
    if (v.type() != lgal::JsonType::Object) return false;
    for (const Limit& l : kLimits) {
        const auto given = v[l.name];
        if (!given.valid()) continue;
        *field = l.name;
        Range& r = out->*l.range;
        if (given.type() != lgal::JsonType::Object || !parse_limit(given["low"], l.decimals, &r.low) ||
            !parse_limit(given["high"], l.decimals, &r.high) || !valid(r, l.max))
            return false;
    }
    return true;
}
}  // namespace

bool valid(const Config& c) {
    for (const Limit& l : kLimits)
        if (!valid(c.limits.*l.range, l.max)) return false;
    return c.source <= Source::Fixed && c.fixed_celsius >= kMinCelsius && c.fixed_celsius <= kMaxCelsius &&
           c.remind_months <= kMaxMonths && c.water <= Water::Fresh;
}

bool parse_water(const lgal::JsonValue& v, Water* out) {
    if (v.equals("sea")) *out = Water::Sea;
    else if (v.equals("fresh")) *out = Water::Fresh;
    else return false;
    return true;
}

bool parse(const lgal::JsonValue& v, Config* out, const char** field) {
    Config c = *out;
    *field = "body";
    if (v.type() != lgal::JsonType::Object) return false;
    const auto source = v["temperature_source"], fixed = v["fixed_celsius"], months = v["remind_months"], water = v["water"];
    *field = "temperature_source";
    if (source.valid()) {
        if (source.equals("sensor")) c.source = Source::Sensor;
        else if (source.equals("fixed")) c.source = Source::Fixed;
        else return false;
    }
    *field = "fixed_celsius";
    if (fixed.valid()) {
        int64_t hundredths = 0;
        if (!fixed.get_decimal(100, &hundredths)) return false;
        c.fixed_celsius = static_cast<float>(hundredths) / 100;
        if (!valid(c)) return false;
    }
    *field = "remind_months";
    if (months.valid()) {
        int64_t n = 0;
        if (!months.get(&n) || n < 0 || n > kMaxMonths) return false;
        c.remind_months = static_cast<uint8_t>(n);
    }
    *field = "water";
    if (water.valid() && !parse_water(water, &c.water)) return false;
    if (const auto limits = v["limits"]; limits.valid() && !parse(limits, &c.limits, field)) return false;
    *field = nullptr;
    *out = c;
    return true;
}

void write(lgal::Json& j, const Config& c) {
    j.kv("temperature_source", c.source == Source::Fixed ? "fixed" : "sensor");
    j.kv("fixed_celsius", static_cast<double>(c.fixed_celsius), 2);
    j.kv("remind_months", static_cast<int>(c.remind_months));
    j.kv("water", c.water == Water::Sea ? "sea" : "fresh");
    j.obj("limits");
    for (const Limit& l : kLimits) {
        const Range& r = c.limits.*l.range;
        j.obj(l.name);
        for (const auto& [side, value] : {std::pair{"low", r.low}, std::pair{"high", r.high}}) {
            if (std::isnan(value)) j.null(side);
            else j.kv(side, static_cast<double>(value), l.decimals);
        }
        j.end();
    }
    j.end();
}

}  // namespace meter::config
