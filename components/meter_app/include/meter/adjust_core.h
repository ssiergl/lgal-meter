// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Adjusting the temperature to a reference thermometer (docs/technical.md 7.5). Pure logic, host-tested
// (tests/host/test_adjust.cpp) and fuzzed (tests/fuzz); adjust.h keeps it.

#include <cstdint>

#include "lgal/json.h"
#include "lgal/json_reader.h"

namespace meter::adjust {

struct Adjustment {
    int64_t utc = 0;  // when it was made, 0 = not known
    bool made = false;
    float offset = 0;  // K, so much more than the sensor the reference thermometer shows

    float apply(float measured) const { return measured + offset; }
};

inline constexpr float kMaxOffset = 5;  // K, a sensor with its cable is never that far off

bool valid(const Adjustment& a);
// {"offset":0.17}, null for none. On failure *out stays as it is
bool parse(const lgal::JsonValue& v, Adjustment* out);
// Members into the open object: "adjusted_at":1798470000,"offset":0.17
void write(lgal::Json& j, const Adjustment& a);

}  // namespace meter::adjust
