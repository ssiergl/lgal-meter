// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/ha.h"

#include "esp_timer.h"
#include "meter/config.h"
#include "meter/ha_core.h"

namespace meter::ha {

namespace {
// Both run in the task of the core, one after the other

void entities(lgal::ha::Entities& e) { write_entities(e, parts(variant(), config::get(), probe::status().ezo.kind)); }

bool topics(lgal::ha::Topics& t) {
    static Pace pace;
    const Readings& r = pace.update(readings(), esp_timer_get_time() / 1000);
    const Parts p = parts(variant(), config::get(), r.probe.ezo.kind);
    if (p.probe != ezo::Kind::None) t.put("probe/state", probe_topic(r, p.probe));
    t.put("temperature/state", temperature_topic(r));
    return false;
}
}  // namespace

lgal::ha::Device device() { return {.product = "LGAL Meter", .entities = entities, .topics = topics}; }

}  // namespace meter::ha
