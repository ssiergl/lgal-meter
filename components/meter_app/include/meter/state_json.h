// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Current readings and the condition of the probe as JSON, host-tested (tests/host/
// test_temperature.cpp, test_probe.cpp, test_condition.cpp). A value that is not known is null.

#include "lgal/json.h"
#include "meter/condition_core.h"
#include "meter/readings.h"

namespace meter {

// "temperature":{"state":"ok","celsius":25.43,"measured":25.26,"limit":null,"ohms":1098.4}; measured is without the
// adjustment, limit is "low" or "high" when the value is beyond it
void write_temperature(lgal::Json& j, const temperature::Status& s, limits::Side limit = {});

// Members into the open object, by what the EZO is made for: "ph":8.213 or "us_cm":53100,"psu":35.02,
// then "condition":"good"
void write_values(lgal::Json& j, const probe::Status& s, ezo::Kind kind);

// "probe":{"state":"ok","kind":"ph","ph":8.213,"condition":"good","limit":null,"calibration":{…},…}, for
// conductivity "us_cm" and "psu" instead of "ph"; until an EZO is found only state and kind (null)
void write_probe(lgal::Json& j, const probe::Status& s, const Calibration& c, limits::Side limit = {});

// "alarms":{"critical":true,"warning":false,"conditions":["ph_low"]}
void write_alarms(lgal::Json& j, const alarms::Output& o);

// Members into the open object: "slope":{"acid":null,"base":92.1,"offset_mv":-9.4},"k":null,
// "calibrations":[…], the newest first
void write_condition(lgal::Json& j, const probe::Status& s, const condition::Records& r);

}  // namespace meter
