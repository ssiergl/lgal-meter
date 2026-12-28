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

}  // namespace meter
