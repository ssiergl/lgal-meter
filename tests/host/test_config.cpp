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

// As many as in put_config() (meter_api.cpp)
constexpr int kTokens = 48;

// The settings after this request, or the member that is refused
static std::string put(const char* body, Config c = {}) {
    lgal::JsonToken tok[kTokens];
    lgal::JsonReader doc;
    CHECK(std::strlen(body) < 512 && doc.parse(body, std::strlen(body), tok, kTokens));
    const std::string before = json(c);
    const char* field = nullptr;
    if (parse(doc.root(), &c, &field)) return json(c);
    CHECK(field && json(c) == before);
    return field ? field : "";
}

// Without limits
#define NONE R"({"low":null,"high":null})"
#define LIMITS R"(,"limits":{"ph":)" NONE R"(,"psu":)" NONE R"(,"us_cm":)" NONE R"(,"celsius":)" NONE "}}"

static void test_json() {
    std::printf("Settings: JSON\n");
    const char* defaults = R"({"temperature_source":"sensor","fixed_celsius":25.00,"remind_months":12,"water":"sea")" LIMITS;
    CHECK(json({}) == defaults && put("{}") == defaults && put(R"({"unknown":1})") == defaults);
    CHECK(put(R"({"temperature_source":"fixed"})") ==
          R"({"temperature_source":"fixed","fixed_celsius":25.00,"remind_months":12,"water":"sea")" LIMITS);
    // members that are not given keep their value
    CHECK(put(R"({"fixed_celsius":24.5})", {Source::Fixed, 20, 3, Water::Fresh}) ==
          R"({"temperature_source":"fixed","fixed_celsius":24.50,"remind_months":3,"water":"fresh")" LIMITS);
    CHECK(put(R"({"water":"fresh"})", {Source::Fixed, 20, 3}) ==
          R"({"temperature_source":"fixed","fixed_celsius":20.00,"remind_months":3,"water":"fresh")" LIMITS);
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

// The limits of this value after the request, or the member that is refused
static std::string put_limits(const char* name, const std::string& body, const Config& c = {}) {
    const std::string s = put((R"({"limits":)" + body + "}").c_str(), c), key = std::string("\"") + name + "\":";
    const size_t at = s.find(key, s.find("limits"));
    return at == std::string::npos ? s : s.substr(at + key.size(), s.find('}', at) + 1 - at - key.size());
}

static void test_limits() {
    std::printf("Settings: limits\n");
    CHECK(put_limits("ph", R"({"ph":{"low":7.8,"high":8.6}})") == R"({"low":7.80,"high":8.60})");
    CHECK(put_limits("celsius", R"({"ph":{"low":7.8,"high":8.6}})") == NONE);
    CHECK(put_limits("psu", R"({"psu":{"low":0,"high":50}})") == R"({"low":0.00,"high":50.00})");
    CHECK(put_limits("us_cm", R"({"us_cm":{"high":500000}})") == R"({"low":null,"high":500000})");
    CHECK(put_limits("celsius", R"({"celsius":{"low":23.5}})") == R"({"low":23.50,"high":null})");
    // what is not given stays, null takes a limit away
    Config c;
    c.limits.ph = {7.8f, 8.6f};
    CHECK(put_limits("ph", "{}", c) == R"({"low":7.80,"high":8.60})" && put_limits("ph", R"({"ph":{}})", c) == R"({"low":7.80,"high":8.60})");
    CHECK(put_limits("ph", R"({"ph":{"high":8.4}})", c) == R"({"low":7.80,"high":8.40})");
    CHECK(put_limits("ph", R"({"ph":{"low":null}})", c) == R"({"low":null,"high":8.60})");
    CHECK(put_limits("ph", R"({"ph":{"low":8.6}})", c) == "ph" && put_limits("ph", R"({"ph":{"low":8.7}})", c) == "ph");
    CHECK(put_limits("ph", R"({"ph":{"low":8.7,"high":8.8}})", c) == R"({"low":8.70,"high":8.80})");
    // the largest answer comes back as it is
    c.limits = {{0.01f, 13.99f}, {10.01f, 49.99f}, {100001, 499999}, {10.01f, 49.99f}};
    c.source = Source::Fixed;
    CHECK(put(json(c).c_str()) == json(c));

    for (const char* v : {"null", "[]", "7", "\"off\""}) CHECK(put_limits("ph", v) == "limits");
    for (const char* v : {"null", "[7,8]", R"({"low":"7"})", R"({"low":-0.01})", R"({"high":14.01})", R"({"low":8,"high":8})", R"({"low":9,"high":8})", R"({"low":1e1})", R"({"high":true})"})
        CHECK(put_limits("ph", std::string(R"({"ph":)") + v + "}") == "ph");
    CHECK(put_limits("x", R"({"psu":{"high":50.01}})") == "psu" && put_limits("x", R"({"us_cm":{"high":500001}})") == "us_cm");
    CHECK(put_limits("x", R"({"celsius":{"high":50.01}})") == "celsius");
}

static void test_use() {
    for (const Variant v : {Variant::Unknown, Variant::Ph, Variant::Ec})
        CHECK(uses_sensor({}, v) && !uses_sensor({Source::Fixed, 25}, v));
    CHECK(uses_sensor({}, Variant::Temp) && uses_sensor({Source::Fixed, 25}, Variant::Temp));
}

static void test_flash() {
    std::printf("Settings: flash\n");
    const Config fixed = {Source::Fixed, 18.25f, 6, Water::Fresh, {.ph = {7.8f, NAN}}};
    const std::string defaults = json({}), other = json(fixed);
    init();  // nothing stored yet
    CHECK(json(get()) == defaults && g_flash.empty());
    CHECK(set(fixed) == ESP_OK && json(get()) == other);
    init();  // after a restart
    CHECK(json(get()) == other);

    CHECK(set({Source::Sensor, 51}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    CHECK(set({Source::Sensor, 25, 25}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    CHECK(set({Source::Sensor, 25, 12, static_cast<Water>(2)}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    CHECK(set({.limits = {.celsius = {27, 24}}}) == ESP_ERR_INVALID_ARG && json(get()) == other);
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
    test_limits();
    test_use();
    test_flash();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
