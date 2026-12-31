// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/state_json.h"

#include "meter/cal_json.h"

namespace meter {

namespace {
void write_condition_name(lgal::Json& j, bool has_slope, const ezo::Slope& s) {
    const char* name = has_slope ? condition::rating_name(condition::rate(s)) : nullptr;
    if (name) j.kv("condition", name);
    else j.null("condition");
}

void write_limit(lgal::Json& j, limits::Side s) {
    if (const char* name = limits::side_name(s)) j.kv("limit", name);
    else j.null("limit");
}

void write_utc(lgal::Json& j, const char* key, int64_t utc) {
    if (utc) j.kv(key, utc);
    else j.null(key);
}

void write_slope(lgal::Json& j, bool has_slope, const ezo::Slope& s) {
    if (!has_slope) {
        j.null("slope");
        return;
    }
    const auto value = [&](const char* key, bool known, float v) {
        if (known) j.kv(key, static_cast<double>(v), 1);
        else j.null(key);
    };
    j.obj("slope");
    value("acid", s.acid != 100, s.acid);  // a side that was not calibrated has exactly 100 %
    value("base", s.base != 100, s.base);
    value("offset_mv", s.has_offset, s.offset);
    j.end();
}
}  // namespace

void write_temperature(lgal::Json& j, const temperature::Status& s, limits::Side limit) {
    j.obj("temperature").kv("state", temperature::state_name(s.state));
    if (s.state == temperature::State::Ok) j.kv("celsius", static_cast<double>(s.celsius), 2).kv("measured", static_cast<double>(s.measured), 2);
    else j.null("celsius").null("measured");
    write_limit(j, limit);
    if (s.ohm >= 0) j.kv("ohms", static_cast<double>(s.ohm), 1);
    else j.null("ohms");
    j.end();
}

void write_values(lgal::Json& j, const probe::Status& s, ezo::Kind kind) {
    const auto value = [&](const char* key, float v, int decimals) {
        if (probe::has_value(s.state)) j.kv(key, static_cast<double>(v), decimals);
        else j.null(key);
    };
    if (kind == ezo::Kind::Ph) value("ph", s.value.value, 3);
    if (kind == ezo::Kind::Ec) {
        value("us_cm", s.value.value, ezo::decimals(s.value.value));
        value("psu", s.value.salinity, 2);
    }
    write_condition_name(j, s.has_slope, s.slope);
}

void write_probe(lgal::Json& j, const probe::Status& s, const Calibration& c, limits::Side limit) {
    j.obj("probe").kv("state", probe::state_name(s.state));
    const char* kind = ezo::kind_name(s.ezo.kind);
    if (!kind) {
        j.null("kind").end();
        return;
    }
    j.kv("kind", kind);
    if (s.state != probe::State::WrongEzo) {
        write_values(j, s, s.ezo.kind);
        write_limit(j, limit);
        j.obj("calibration").kv("points", s.points);
        write_utc(j, "calibrated_at", c.at);
        write_utc(j, "due_at", c.due_at);
        j.kv("due", c.due).end();
        j.obj("compensation").kv("celsius", static_cast<double>(s.compensation), 2).kv("source", source_name(s.source)).end();
    }
    j.kv("firmware", s.ezo.firmware).end();
}

void write_alarms(lgal::Json& j, const alarms::Output& o) {
    j.obj("alarms").kv("critical", o.critical).kv("warning", o.warning).arr("conditions");
    for (const std::string& c : o.conditions) j.v(c.c_str());
    j.end().end();
}

void write_condition(lgal::Json& j, const probe::Status& s, const condition::Records& r) {
    write_slope(j, s.has_slope, s.slope);
    if (s.k > 0) j.kv("k", static_cast<double>(s.k), 2);
    else j.null("k");
    j.arr("calibrations");
    for (int i = 0; i < r.count; ++i) {
        const condition::Record& c = r.record[i];
        j.obj();
        write_utc(j, "calibrated_at", c.utc);
        j.kv("kind", ezo::kind_name(c.kind));
        j.arr("steps");
        for (int k = 0; k < c.count; ++k) {
            j.obj();
            cal::write_step(j, c.kind, c.steps[k]);
            j.end();
        }
        j.end();
        write_slope(j, c.has_slope, c.slope);
        write_condition_name(j, c.has_slope, c.slope);
        j.end();
    }
    j.end();
}

}  // namespace meter
