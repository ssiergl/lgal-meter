// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the settings: from and to JSON (meter/config_core.h) and in flash (meter/config.h)
#include <cstdio>
#include <cstring>
#include <string>

#include "flash_sim.h"
#include "meter/config.h"

using namespace meter::config;
using flashsim::g_flash;
using meter::Variant;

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
static std::string json(const Config& c) {
    lgal::Json j;
    j.obj();
    write(j, c);
    j.end();
    return j.str();
}

// The settings after this request, or the member that is refused
static std::string put(const char* body, Config c = {}) {
    lgal::JsonToken tok[16];
    lgal::JsonReader doc;
    CHECK(doc.parse(body, std::strlen(body), tok, 16));
    const std::string before = json(c);
    const char* field = nullptr;
    if (parse(doc.root(), &c, &field)) return json(c);
    CHECK(field && json(c) == before);
    return field ? field : "";
}

static void test_json() {
    std::printf("Settings: JSON\n");
    const char* defaults = R"({"temperature_source":"sensor","fixed_celsius":25.00,"remind_months":12,"water":"sea"})";
    CHECK(json({}) == defaults && put("{}") == defaults && put(R"({"unknown":1})") == defaults);
    CHECK(put(R"({"temperature_source":"fixed"})") ==
          R"({"temperature_source":"fixed","fixed_celsius":25.00,"remind_months":12,"water":"sea"})");
    // members that are not given keep their value
    CHECK(put(R"({"fixed_celsius":24.5})", {Source::Fixed, 20, 3, Water::Fresh}) ==
          R"({"temperature_source":"fixed","fixed_celsius":24.50,"remind_months":3,"water":"fresh"})");
    CHECK(put(R"({"water":"fresh"})", {Source::Fixed, 20, 3}) ==
          R"({"temperature_source":"fixed","fixed_celsius":20.00,"remind_months":3,"water":"fresh"})");
    CHECK(put(defaults, {Source::Fixed, 20, 3, Water::Fresh}) == defaults);
    CHECK(put(R"({"fixed_celsius":0})").find("0.00") != std::string::npos);
    CHECK(put(R"({"fixed_celsius":50.00})").find("50.00") != std::string::npos);
    CHECK(put(R"({"remind_months":0})").find("\"remind_months\":0,") != std::string::npos);
    CHECK(put(R"({"remind_months":24})").find("\"remind_months\":24,") != std::string::npos);

    CHECK(put("[]") == "body" && put("true") == "body");
    for (const char* v : {"\"last\"", "\"\"", "0", "null"})
        CHECK(put((std::string(R"({"fixed_celsius":20,"temperature_source":)") + v + "}").c_str()) == "temperature_source");
    for (const char* v : {"-0.01", "50.01", "\"25\"", "1e1", "null", "99999999999999"})
        CHECK(put((std::string(R"({"fixed_celsius":)") + v + "}").c_str()) == "fixed_celsius");
    for (const char* v : {"-1", "25", "268", "1.5", "\"12\"", "null"})
        CHECK(put((std::string(R"({"remind_months":)") + v + "}").c_str()) == "remind_months");
    for (const char* v : {"\"tap\"", "\"\"", "1", "null"})
        CHECK(put((std::string(R"({"water":)") + v + "}").c_str()) == "water");
}

static void test_use() {
    for (const Variant v : {Variant::Unknown, Variant::Ph, Variant::Ec})
        CHECK(uses_sensor({}, v) && !uses_sensor({Source::Fixed, 25}, v));
    CHECK(uses_sensor({}, Variant::Temp) && uses_sensor({Source::Fixed, 25}, Variant::Temp));
}

static void test_flash() {
    std::printf("Settings: flash\n");
    const Config fixed = {Source::Fixed, 18.25f, 6, Water::Fresh};
    const std::string defaults = json({}), other = json(fixed);
    init();  // nothing stored yet
    CHECK(json(get()) == defaults && g_flash.empty());
    CHECK(set(fixed) == ESP_OK && json(get()) == other);
    init();  // after a restart
    CHECK(json(get()) == other);

    CHECK(set({Source::Sensor, 51}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    CHECK(set({Source::Sensor, 25, 25}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    CHECK(set({Source::Sensor, 25, 12, static_cast<Water>(2)}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    flashsim::g_full = true;
    CHECK(set({}) == ESP_FAIL && json(get()) == other);  // not stored: not used either
    flashsim::g_full = false;

    const std::string good = g_flash["config"];
    std::string& blob = g_flash["config"];
    blob[0] = 9;  // of another version
    init();
    CHECK(json(get()) == defaults);
    blob = good.substr(1);  // of another size
    init();
    CHECK(json(get()) == defaults);
    blob = good;
    const float wrong = -200;
    const float right = 18.25f;
    const size_t at = blob.find(std::string(reinterpret_cast<const char*>(&right), sizeof(right)));
    CHECK(at != std::string::npos);
    std::memcpy(&blob[at], &wrong, sizeof(wrong));
    init();
    CHECK(json(get()) == defaults);
    CHECK(flashsim::g_open == 0);
}

int main() {
    test_json();
    test_use();
    test_flash();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
