// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Current readings and the condition of the probe as JSON, host-tested (tests/host/
// test_temperature.cpp, test_probe.cpp, test_condition.cpp). A value that is not known is null.

#include "lgal/json.h"
#include "meter/condition_core.h"
#include "meter/probe.h"
#include "meter/temperature.h"

namespace meter {

// "temperature":{"state":"ok","celsius":25.43,"ohms":1099.0}
void write_temperature(lgal::Json& j, const temperature::Status& s);

struct Calibration {
    int64_t at = 0;    // UTC, 0 = not known
    bool due = false;  // it is time for the next one
};
// "probe":{"state":"ok","kind":"ph","ph":8.213,"condition":"good","calibration":{…},…}, for
// conductivity "us_cm" and "psu" instead of "ph"; until an EZO is found only state and kind (null)
void write_probe(lgal::Json& j, const probe::Status& s, const Calibration& c);

// Members into the open object: "slope":{"acid":null,"base":92.1,"offset_mv":-9.4},"k":null,
// "calibrations":[…], the newest first
void write_condition(lgal::Json& j, const probe::Status& s, const condition::Records& r);

}  // namespace meter
