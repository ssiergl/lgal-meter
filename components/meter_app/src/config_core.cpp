// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/config_core.h"

namespace meter::config {

bool valid(const Config& c) {
    return c.source <= Source::Fixed && c.fixed_celsius >= kMinCelsius && c.fixed_celsius <= kMaxCelsius;
}

bool parse(const lgal::JsonValue& v, Config* out, const char** field) {
    Config c = *out;
    *field = "body";
    if (v.type() != lgal::JsonType::Object) return false;
    const auto only = v["temperature_only"], source = v["temperature_source"], fixed = v["fixed_celsius"];
    *field = "temperature_only";
    if (only.valid() && !only.get(&c.temperature_only)) return false;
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
    }
    if (!valid(c)) return false;
    *field = nullptr;
    *out = c;
    return true;
}

void write(lgal::Json& j, const Config& c) {
    j.kv("temperature_only", c.temperature_only);
    j.kv("temperature_source", c.source == Source::Fixed ? "fixed" : "sensor");
    j.kv("fixed_celsius", static_cast<double>(c.fixed_celsius), 2);
}

}  // namespace meter::config
