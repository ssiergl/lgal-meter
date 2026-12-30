// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The meter in Home Assistant: its entities and its topics. Pure logic, host-tested
// (tests/host/test_ha.cpp); ha.h hands it to the core, which sends it (lgal/ha.h).
//
//   <base>/probe/state        {"state","ph","condition","calibrated_at","due_at"}, with an EZO EC "us_cm" and "psu"
//                             instead of "ph"; what is not known is null
//   <base>/temperature/state  {"state","celsius"}

#include <cstdint>
#include <string>

#include "lgal/ha_core.h"
#include "meter/readings.h"

namespace meter::ha {

// What the device has to show
struct Parts {
    ezo::Kind probe = ezo::Kind::None;  // Ph or Ec, None = no EZO, or not known yet which one
    bool reminder = false;              // of the next calibration
    bool temperature = false;           // with a sensor of its own
};
// By the variant; a device that does not know its own shows what the EZO is made for that was found
Parts parts(Variant v, const config::Config& c, ezo::Kind found);

void write_entities(lgal::ha::Entities& e, const Parts& p);

std::string probe_topic(const Readings& r, ezo::Kind kind);
std::string temperature_topic(const Readings& r);

// A value moves a little all the time. It goes out every 30 s, everything else at once
class Pace {
public:
    static constexpr int64_t kEveryMs = 30 * 1000;
    // now_ms: any clock that only goes forward
    const Readings& update(const Readings& now, int64_t now_ms);

private:
    Readings sent_;
    int64_t since_ms_ = 0;
};

}  // namespace meter::ha
