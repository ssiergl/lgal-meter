// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Adjusting the temperature to a reference thermometer (docs/technical.md 7.5). Pure logic, host-tested
// (tests/host/test_adjust.cpp) and fuzzed (tests/fuzz); adjust.h keeps it.

#include <cstdint>

#include "lgal/json.h"
#include "lgal/json_reader.h"

namespace meter::adjust {

struct Point {
    float measured = 0;  // °C from the sensor, without an adjustment
    float actual = 0;    // °C on the reference thermometer
};

struct Adjustment {
    int64_t utc = 0;  // when it was made, 0 = not known
    uint8_t count = 0;
    Point points[2] = {};

    // One point moves all values by as much, two are a line. Without any the value stays
    float apply(float measured) const;
};

inline constexpr float kMaxOffset = 5;     // K, a sensor with its cable is never that far off
inline constexpr float kMinDistance = 10;  // K between two points: closer together, a small error of one is a large one elsewhere
inline constexpr float kMaxTurn = 0.1f;    // so much the slope of the line may differ from 1

// Why the points of an adjustment are refused, for the API; nullptr = they are not
struct ErrorText {
    const char* code;
    const char* message;
};
const ErrorText* refused(const Adjustment& a);

bool valid(const Adjustment& a);
// {"points":[{"measured":25.26,"actual":25.43}]}, an empty list for none. On failure *out stays as it is and *field
// names the member that is wrong
bool parse(const lgal::JsonValue& v, Adjustment* out, const char** field);
// Members into the open object: "adjusted_at":1798470000,"points":[…]
void write(lgal::Json& j, const Adjustment& a);

}  // namespace meter::adjust
