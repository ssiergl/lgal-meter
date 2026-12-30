// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of what the meter shows in Home Assistant (meter/ha_core.h): the entities of the three
// devices, their topics and when a value goes out
#include <cstdio>
#include <string>
#include <vector>

#include "lgal/json_reader.h"
#include "meter/ha_core.h"

using namespace meter::ha;
using meter::Readings;
using meter::Variant;
using meter::config::Config;
using meter::config::Source;
using meter::ezo::Kind;
using Probe = meter::probe::State;
using Temperature = meter::temperature::State;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

// ---------------------------------------------------------------------------
static Parts g_parts;

static std::string discovery(const Parts& p, bool german = false) {
    g_parts = p;
    lgal::ha::Info info;
    info.german = german;
    info.id = "m";
    info.base = "b";
    lgal::Json j;
    lgal::ha::write_discovery(j, info, [](lgal::ha::Entities& e) { write_entities(e, g_parts); });
    lgal::JsonReader doc;
    std::vector<lgal::JsonToken> tok(400);
    CHECK(doc.parse(j.c_str(), j.str().size(), tok.data(), int(tok.size())));
    return j.str();
}

// What the entities of the meter are: "ph temperature -salinity", with a minus those that Home Assistant removes
static std::string shown(const Parts& p) {
    const std::string all = discovery(p);
    std::string s;
    for (const char* key : {"ph", "conductivity", "salinity", "temperature", "condition", "calibrated", "calibration_due"}) {
        const std::string id = std::string("\"m_") + key + "\":{\"platform\":\"sensor\"";
        if (all.find(id + ",\"unique_id\":\"m_" + key + "\"") != std::string::npos) s += std::string(key) + " ";
        else if (all.find(id + "}") != std::string::npos) s += std::string("-") + key + " ";
    }
    return s;
}

static void test_parts() {
    std::printf("Home Assistant: entities of each device\n");
    const Config c;
    const char* const ph = "ph -conductivity -salinity temperature condition calibrated calibration_due ";
    const char* const ec = "-ph conductivity salinity temperature -condition calibrated -calibration_due ";
    // by the variant, whatever EZO was found
    for (const Kind found : {Kind::None, Kind::Ph, Kind::Ec, Kind::Other}) {
        CHECK(shown(parts(Variant::Ph, c, found)) == ph);
        CHECK(shown(parts(Variant::Ec, c, found)) == ec);
        CHECK(shown(parts(Variant::Temp, c, found)) == "temperature ");
    }
    // without one by the EZO, and nothing is taken away as long as that is not known
    CHECK(shown(parts(Variant::Unknown, c, Kind::Ph)) == ph && shown(parts(Variant::Unknown, c, Kind::Ec)) == ec);
    CHECK(shown(parts(Variant::Unknown, c, Kind::None)) == "temperature " && shown(parts(Variant::Unknown, c, Kind::Other)) == "temperature ");

    Config other;
    other.source = Source::Fixed;
    other.remind_months = 0;
    CHECK(shown(parts(Variant::Ph, other, Kind::Ph)) == "ph -conductivity -salinity -temperature condition calibrated -calibration_due ");
    CHECK(shown(parts(Variant::Temp, other, Kind::None)) == "temperature ");  // it always uses the sensor
}

static void test_entities() {
    std::printf("Home Assistant: messages\n");
    const auto has = [](const std::string& all, const char* part) { return all.find(part) != std::string::npos; };
    const std::string ph = discovery({Kind::Ph, true, true}), ec = discovery({Kind::Ec, false, true});
    CHECK(has(ph, R"("m_ph":{"platform":"sensor","unique_id":"m_ph","name":"pH","state_topic":"b/probe/state",)"
                  R"("value_template":"{{ value_json.ph }}","device_class":"ph","state_class":"measurement",)"
                  R"("suggested_display_precision":2})"));
    CHECK(has(ph, R"("name":"Temperature","state_topic":"b/temperature/state","value_template":"{{ value_json.celsius }}",)"
                  R"("device_class":"temperature","state_class":"measurement","unit_of_measurement":"°C","suggested_display_precision":1})"));
    CHECK(has(ph, R"("name":"Probe condition","state_topic":"b/probe/state","value_template":"{{ value_json.condition }}",)"
                  R"("device_class":"enum","options":["good","aging","worn","doubtful"],"entity_category":"diagnostic",)"));
    CHECK(has(ph, R"("name":"Last calibration","state_topic":"b/probe/state","value_template":"{{ value_json.calibrated_at }}",)"
                  R"("device_class":"timestamp","entity_category":"diagnostic"})"));
    CHECK(has(ph, R"("name":"Next calibration","state_topic":"b/probe/state","value_template":"{{ value_json.due_at }}",)"
                  R"("device_class":"timestamp","entity_category":"diagnostic"})"));
    CHECK(has(ec, R"("name":"Conductivity","state_topic":"b/probe/state","value_template":"{{ value_json.us_cm }}",)"
                  R"("device_class":"conductivity","state_class":"measurement","unit_of_measurement":"µS/cm",)"));
    CHECK(has(ec, R"("name":"Salinity","state_topic":"b/probe/state","value_template":"{{ value_json.psu }}",)"
                  R"("state_class":"measurement","unit_of_measurement":"PSU","suggested_display_precision":1,)"));

    const std::string ph_de = discovery({Kind::Ph, true, true}, true), ec_de = discovery({Kind::Ec, false, true}, true);
    for (const char* name : {"pH", "Temperatur", "Zustand der Sonde", "Letzte Kalibrierung", "Nächste Kalibrierung"})
        CHECK(has(ph_de, (std::string("\"name\":\"") + name + "\"").c_str()));
    CHECK(has(ec_de, R"("name":"Leitfähigkeit")") && has(ec_de, R"("name":"Salinität")") && !has(ec_de, "Salinity"));
}

// ---------------------------------------------------------------------------
static Readings in_the_tank() {
    Readings r;
    r.probe.state = Probe::Ok;
    r.probe.ezo = {Kind::Ph, "2.17"};
    r.probe.points = 2;
    r.probe.has_slope = true;
    r.probe.slope = {100, 92.1f, -9.4f, true};
    r.probe.value = {8.2134f, 0};
    r.calibration = {1798500000, 1830036000, false};
    r.temperature.state = Temperature::Ok;
    r.temperature.celsius = 25.434f;
    return r;
}

static void test_topics() {
    std::printf("Home Assistant: topics\n");
    Readings r = in_the_tank();
    CHECK(probe_topic(r, Kind::Ph) == R"({"state":"ok","ph":8.213,"condition":"good","calibrated_at":"2026-12-28T23:20:00+00:00",)"
                                      R"("due_at":"2027-12-28T23:20:00+00:00"})");
    CHECK(temperature_topic(r) == R"({"state":"ok","celsius":25.43})");
    r.probe.state = Probe::Calibrating;
    CHECK(probe_topic(r, Kind::Ph).find(R"("state":"calibrating","ph":null,"condition":"good")") != std::string::npos);
    r.temperature.state = Temperature::Calibrating;
    CHECK(temperature_topic(r) == R"({"state":"calibrating","celsius":null})");

    // nothing connected yet: every member is there all the same, the entities read them
    r = {};
    CHECK(probe_topic(r, Kind::Ph) == R"({"state":"off","ph":null,"condition":null,"calibrated_at":null,"due_at":null})");
    CHECK(probe_topic(r, Kind::Ec) == R"({"state":"off","us_cm":null,"psu":null,"condition":null,"calibrated_at":null,"due_at":null})");
    CHECK(temperature_topic(r) == R"({"state":"off","celsius":null})");

    r = in_the_tank();
    r.probe.ezo.kind = Kind::Ec;
    r.probe.has_slope = false;
    r.probe.value = {53120, 35.021f};
    r.calibration.due_at = 0;
    CHECK(probe_topic(r, Kind::Ec) == R"({"state":"ok","us_cm":53120,"psu":35.02,"condition":null,)"
                                      R"("calibrated_at":"2026-12-28T23:20:00+00:00","due_at":null})");
}

static void test_pace() {
    std::printf("Home Assistant: when a value goes out\n");
    Pace pace;
    Readings now = in_the_tank();
    const auto sent = [&](int64_t ms) { return pace.update(now, ms); };
    int64_t t = 5000;
    CHECK(sent(t).probe.value.value == 8.2134f);  // the first one at once
    now.probe.value.value = 8.25f;
    now.temperature.celsius = 26;
    CHECK(sent(t + 2000).probe.value.value == 8.2134f && sent(t + 29999).temperature.celsius == 25.434f);
    CHECK(sent(t + 30000).probe.value.value == 8.25f && sent(t + 30000).temperature.celsius == 26);
    t += 30000;

    now.probe.state = Probe::Implausible;  // a state at once, also that of the other one
    now.probe.value.value = 0;
    CHECK(sent(t + 2000).probe.state == Probe::Implausible);
    t += 2000;
    now.temperature.state = Temperature::NoSensor;
    CHECK(sent(t + 2000).temperature.state == Temperature::NoSensor);
    t += 2000;
    now.temperature.state = Temperature::Ok;
    now.temperature.celsius = 24;
    CHECK(sent(t + 2000).temperature.celsius == 24);
    now.temperature.celsius = 23;
    CHECK(sent(t + 31999).temperature.celsius == 24 && sent(t + 32000).temperature.celsius == 23);

    now.calibration.due_at = 1;  // and so does another reminder
    CHECK(sent(t + 32001).calibration.due_at == 1);
}

int main() {
    test_parts();
    test_entities();
    test_topics();
    test_pace();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
