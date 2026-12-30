// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/config_core.h"

namespace meter::config {

bool valid(const Config& c) {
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
    *field = nullptr;
    *out = c;
    return true;
}

void write(lgal::Json& j, const Config& c) {
    j.kv("temperature_source", c.source == Source::Fixed ? "fixed" : "sensor");
    j.kv("fixed_celsius", static_cast<double>(c.fixed_celsius), 2);
    j.kv("remind_months", static_cast<int>(c.remind_months));
    j.kv("water", c.water == Water::Sea ? "sea" : "fresh");
}

}  // namespace meter::config
