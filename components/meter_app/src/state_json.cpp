// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/state_json.h"

namespace meter {

void write_temperature(lgal::Json& j, const temperature::Status& s) {
    j.obj("temperature").kv("state", temperature::state_name(s.state));
    if (s.state == temperature::State::Ok) j.kv("celsius", static_cast<double>(s.celsius), 2);
    else j.null("celsius");
    if (s.ohm >= 0) j.kv("ohms", static_cast<double>(s.ohm), 1);
    else j.null("ohms");
    j.end();
}

void write_probe(lgal::Json& j, const probe::Status& s) {
    j.obj("probe").kv("state", probe::state_name(s.state));
    const char* kind = ezo::kind_name(s.ezo.kind);
    if (!kind) {
        j.null("kind").end();
        return;
    }
    j.kv("kind", kind);
    const bool known = probe::has_value(s.state);
    const auto value = [&](const char* key, float v, int decimals) {
        if (known) j.kv(key, static_cast<double>(v), decimals);
        else j.null(key);
    };
    if (s.ezo.kind == ezo::Kind::Ph) value("ph", s.value.value, 3);
    if (s.ezo.kind == ezo::Kind::Ec) {
        // the EZO gives at most four digits that count
        const float v = s.value.value;
        value("us_cm", v, v < 100 ? 2 : v < 1000 ? 1 : 0);
        value("psu", s.value.salinity, 2);
    }
    if (s.ezo.kind != ezo::Kind::Other) {
        j.kv("calibrated_points", s.points);
        j.obj("compensation").kv("celsius", static_cast<double>(s.compensation), 2).kv("source", source_name(s.source)).end();
    }
    j.kv("firmware", s.ezo.firmware).end();
}

}  // namespace meter
