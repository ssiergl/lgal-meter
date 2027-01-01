// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/cal_json.h"

#include "meter/config_core.h"

namespace meter::cal {

namespace {
constexpr struct {
    const char* name;
    Request::Action action;
} kActions[] = {
    {"start", Request::Action::Start},   {"set", Request::Action::Set},       {"store", Request::Action::Store},
    {"cancel", Request::Action::Cancel}, {"finish", Request::Action::Finish}, {"clear", Request::Action::Clear},
};

bool parse_action(const lgal::JsonValue& v, Request::Action* out) {
    for (const auto& a : kActions) {
        if (!v.equals(a.name)) continue;
        *out = a.action;
        return true;
    }
    return false;
}

bool parse_points(const lgal::JsonValue& v, uint8_t* out) {
    *out = 0;
    for (int i = 0; i < v.size(); ++i) {
        uint8_t found = 0;
        for (Point p : {Point::Mid, Point::Low, Point::High, Point::Dry, Point::Single})
            if (v[i].equals(ezo::point_name(p))) found = bit(p);
        if (!found) return false;
        *out |= found;
    }
    return *out != 0;
}

bool parse_number(const lgal::JsonValue& v, float* out) {
    int64_t hundredths = 0;
    if (!v.get_decimal(100, &hundredths)) return false;
    *out = static_cast<float>(hundredths) / 100;
    return true;
}
}  // namespace

bool parse(const lgal::JsonValue& v, Request* out, const char** field) {
    Request r;
    r.water = out->water;
    *field = "action";
    if (!parse_action(v["action"], &r.action)) return false;
    *field = "points";
    if (const auto points = v["points"]; points.valid() && !parse_points(points, &r.points)) return false;
    *field = "water";
    if (const auto water = v["water"]; water.valid() && !config::parse_water(water, &r.water)) return false;
    *field = "k";
    if (const auto k = v["k"]; k.valid() && (!parse_number(k, &r.k) || r.k < 0.1f || r.k > 10)) return false;
    *field = "value";
    if (const auto value = v["value"]; value.valid()) {
        if (!parse_number(value, &r.value)) return false;
        r.has_value = true;
    }
    *field = "bottle_celsius";
    if (const auto bottle = v["bottle_celsius"]; bottle.valid()) {
        int64_t celsius = 0;
        if (!bottle.get(&celsius) || !is_bottle(celsius)) return false;
        r.bottle = static_cast<uint8_t>(celsius);
    }
    *field = "celsius";
    if (const auto celsius = v["celsius"]; celsius.is_null()) {
        r.source = Request::Celsius::None;
    } else if (celsius.valid()) {
        if (!parse_number(celsius, &r.celsius) || r.celsius < config::kMinCelsius || r.celsius > config::kMaxCelsius)
            return false;
        r.source = Request::Celsius::Typed;
    }
    *field = nullptr;
    *out = r;
    return true;
}

void write_step(lgal::Json& j, Kind kind, const Step& s) {
    j.kv("point", ezo::point_name(s.point));
    if (s.point == Point::Dry) j.null("value").null("bottle_celsius");
    else j.kv("value", static_cast<double>(s.value), kind == Kind::Ec ? ezo::decimals(s.value) : 2).kv("bottle_celsius", int{s.bottle});
}

void write(lgal::Json& j, const Run& r) {
    const bool ec = r.kind() == Kind::Ec;
    const auto text = [&](const char* key, const char* v) { v ? j.kv(key, v) : j.null(key); };
    const auto number = [&](const char* key, bool known, float v, int decimals) {
        if (known) j.kv(key, static_cast<double>(v), decimals);
        else j.null(key);
    };
    j.kv("state", state_name(r.state()));
    text("failure", failure_name(r.failure()));
    if (r.state() == State::Idle) return;
    text("kind", ezo::kind_name(r.kind()));
    j.kv("can_restore", r.can_restore());
    j.arr("steps");
    for (int i = 0; i < r.count(); ++i) {
        j.obj();
        write_step(j, r.kind(), r.step(i));
        j.kv("stored", r.step(i).stored).end();
    }
    j.end();
    const bool waiting = r.state() == State::Waiting;
    if (waiting) j.kv("step", r.at());
    else j.null("step");
    number("expected", waiting && r.current().point != Point::Dry, r.expected(), ec ? ezo::decimals(r.expected()) : 2);
    number("reading", r.has_reading(), r.reading(), ec ? ezo::decimals(r.reading()) : 3);
    if (waiting) j.kv("steady", r.steady_percent());
    else j.null("steady");
    if (waiting && r.has_reading()) j.kv("fits", r.fits());
    else j.null("fits");
    j.obj("solution");
    number("celsius", r.has_celsius(), r.celsius(), 2);
    text("source", !r.has_celsius() ? nullptr : r.typed() ? "typed" : "sensor");
    j.end();
}

}  // namespace meter::cal
