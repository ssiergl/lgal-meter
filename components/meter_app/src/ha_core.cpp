// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/ha_core.h"

#include "meter/condition_core.h"
#include "meter/state_json.h"

namespace meter::ha {

using ezo::Kind;
using lgal::Json;

namespace {
struct Names {
    const char *ph, *conductivity, *salinity, *temperature, *condition, *calibrated, *due;
};
constexpr Names kEn = {"pH", "Conductivity", "Salinity", "Temperature", "Probe condition", "Last calibration", "Next calibration"};
constexpr Names kDe = {"pH", "Leitfähigkeit", "Salinität", "Temperatur", "Zustand der Sonde", "Letzte Kalibrierung", "Nächste Kalibrierung"};

void write_utc(Json& j, const char* key, int64_t utc) {
    if (utc) j.kv(key, lgal::ha::iso_utc(utc));
    else j.null(key);
}
}  // namespace

Parts parts(Variant v, const config::Config& c, Kind found) {
    Parts p;
    if (v == Variant::Ph) p.probe = Kind::Ph;
    else if (v == Variant::Ec) p.probe = Kind::Ec;
    else if (fits(v, found)) p.probe = found;
    p.reminder = p.probe == Kind::Ph && c.remind_months > 0;
    p.temperature = config::uses_sensor(c, v);
    return p;
}

void write_entities(lgal::ha::Entities& e, const Parts& p) {
    const Names& n = e.info().german ? kDe : kEn;
    const auto sensor = [&e](const char* key, const char* name, const char* topic, const char* member, bool exists) {
        Json* j = e.add(key, "sensor", exists);
        if (j) j->kv("name", name).kv("state_topic", e.topic(topic)).kv("value_template", std::string("{{ value_json.") + member + " }}");
        return j;
    };
    if (p.probe != Kind::None) {  // else nothing is taken away either: maybe it is only not known yet
        const char* topic = "probe/state";
        const bool ph = p.probe == Kind::Ph;
        if (Json* j = sensor("ph", n.ph, topic, "ph", ph))
            j->kv("device_class", "ph").kv("state_class", "measurement").kv("suggested_display_precision", 2).end();
        if (Json* j = sensor("conductivity", n.conductivity, topic, "us_cm", !ph))
            j->kv("device_class", "conductivity").kv("state_class", "measurement").kv("unit_of_measurement", "µS/cm").kv("icon", "mdi:flash").end();
        if (Json* j = sensor("salinity", n.salinity, topic, "psu", !ph))
            j->kv("state_class", "measurement").kv("unit_of_measurement", "PSU").kv("suggested_display_precision", 1).kv("icon", "mdi:shaker-outline").end();
        if (Json* j = sensor("condition", n.condition, topic, "condition", ph)) {
            using condition::Rating;
            j->kv("device_class", "enum").arr("options");
            for (const Rating r : {Rating::Good, Rating::Aging, Rating::Worn, Rating::Doubtful}) j->v(condition::rating_name(r));
            j->end().kv("entity_category", "diagnostic").kv("icon", "mdi:heart-pulse").end();
        }
        if (Json* j = sensor("calibrated", n.calibrated, topic, "calibrated_at", true))
            j->kv("device_class", "timestamp").kv("entity_category", "diagnostic").end();
        if (Json* j = sensor("calibration_due", n.due, topic, "due_at", p.reminder))
            j->kv("device_class", "timestamp").kv("entity_category", "diagnostic").end();
    }
    if (Json* j = sensor("temperature", n.temperature, "temperature/state", "celsius", p.temperature))
        j->kv("device_class", "temperature").kv("state_class", "measurement").kv("unit_of_measurement", "°C").kv("suggested_display_precision", 1).end();
}

std::string probe_topic(const Readings& r, Kind kind) {
    Json j;
    j.obj().kv("state", probe::state_name(r.probe.state));
    write_values(j, r.probe, kind);
    write_utc(j, "calibrated_at", r.calibration.at);
    write_utc(j, "due_at", r.calibration.due_at);
    j.end();
    return j.str();
}

std::string temperature_topic(const Readings& r) {
    Json j;
    j.obj().kv("state", temperature::state_name(r.temperature.state));
    if (r.temperature.state == temperature::State::Ok) j.kv("celsius", static_cast<double>(r.temperature.celsius), 2);
    else j.null("celsius");
    j.end();
    return j.str();
}

const Readings& Pace::update(const Readings& now, int64_t now_ms) {
    if (now.probe.state != sent_.probe.state || now.temperature.state != sent_.temperature.state || now_ms - since_ms_ >= kEveryMs) {
        sent_ = now;
        since_ms_ = now_ms;
    }
    sent_.calibration = now.calibration;
    return sent_;
}

}  // namespace meter::ha
