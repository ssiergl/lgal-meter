// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// A calibration (cal_core.h) from and to JSON, see docs/technical.md section 8. Host-tested
// (tests/host/test_cal.cpp), the requests are fuzzed (tests/fuzz).

#include "lgal/json.h"
#include "lgal/json_reader.h"
#include "meter/cal_core.h"

namespace meter::cal {

// {"action":"start","water":"sea"}, {"action":"store","value":7.02,"bottle_celsius":20}, …
// Without "water" that of *out counts (start with the one of the settings). false: *out stays as it is
// and *field names the member that is wrong
bool parse(const lgal::JsonValue& v, Request* out, const char** field);
// Members into the open object
void write(lgal::Json& j, const Run& r);
void write_step(lgal::Json& j, Kind kind, const Step& s);  // "point":"mid","value":7.02,"bottle_celsius":25

}  // namespace meter::cal
