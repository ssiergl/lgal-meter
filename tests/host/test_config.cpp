// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the settings: from and to JSON (meter/config_core.h) and in flash (meter/config.h)
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "meter/config.h"
#include "nvs.h"

using namespace meter::config;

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
// NVS with one namespace; what is written counts with the commit
static std::map<std::string, std::string> g_flash, g_written;
static bool g_full = false;
static int g_open = 0;

esp_err_t nvs_open(const char* ns, nvs_open_mode_t mode, nvs_handle_t* out) {
    if (std::string(ns) != "meter" || (mode == NVS_READONLY && g_flash.empty())) return ESP_FAIL;
    ++g_open;
    g_written = g_flash;
    *out = 1;
    return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t, const char* key, void* out, size_t* len) {
    const auto it = g_flash.find(key);
    if (it == g_flash.end() || it->second.size() > *len) return ESP_FAIL;
    std::memcpy(out, it->second.data(), *len = it->second.size());
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char* key, const void* value, size_t len) {
    if (g_full) return ESP_FAIL;
    g_written[key] = std::string(static_cast<const char*>(value), len);
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) {
    g_flash = g_written;
    return ESP_OK;
}
void nvs_close(nvs_handle_t) { --g_open; }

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
    const char* defaults = R"({"temperature_only":false,"temperature_source":"sensor","fixed_celsius":25.00})";
    CHECK(json({}) == defaults && put("{}") == defaults && put(R"({"unknown":1})") == defaults);
    CHECK(put(R"({"temperature_only":true})") ==
          R"({"temperature_only":true,"temperature_source":"sensor","fixed_celsius":25.00})");
    // members that are not given keep their value
    CHECK(put(R"({"fixed_celsius":24.5})", {true, Source::Fixed, 20}) ==
          R"({"temperature_only":true,"temperature_source":"fixed","fixed_celsius":24.50})");
    CHECK(put(defaults, {true, Source::Fixed, 20}) == defaults);
    CHECK(put(R"({"fixed_celsius":0})").find("0.00") != std::string::npos);
    CHECK(put(R"({"fixed_celsius":50.00})").find("50.00") != std::string::npos);

    CHECK(put("[]") == "body" && put("true") == "body");
    for (const char* v : {"1", "\"true\"", "null"})
        CHECK(put((std::string(R"({"fixed_celsius":20,"temperature_only":)") + v + "}").c_str()) == "temperature_only");
    for (const char* v : {"\"last\"", "\"\"", "0", "null"})
        CHECK(put((std::string(R"({"temperature_source":)") + v + "}").c_str()) == "temperature_source");
    for (const char* v : {"-0.01", "50.01", "\"25\"", "1e1", "null", "99999999999999"})
        CHECK(put((std::string(R"({"fixed_celsius":)") + v + "}").c_str()) == "fixed_celsius");
}

static void test_use() {
    CHECK(uses_probe({}) && uses_sensor({}));
    CHECK(uses_probe({false, Source::Fixed, 25}) && !uses_sensor({false, Source::Fixed, 25}));
    CHECK(!uses_probe({true, Source::Sensor, 25}) && uses_sensor({true, Source::Sensor, 25}));
    CHECK(uses_sensor({true, Source::Fixed, 25}));  // something has to be measured
}

static void test_flash() {
    std::printf("Settings: flash\n");
    const std::string defaults = json({}), other = json({true, Source::Fixed, 18.25f});
    init();  // nothing stored yet
    CHECK(json(get()) == defaults && g_flash.empty());
    CHECK(set({true, Source::Fixed, 18.25f}) == ESP_OK && json(get()) == other);
    init();  // after a restart
    CHECK(json(get()) == other);

    CHECK(set({false, Source::Sensor, 51}) == ESP_ERR_INVALID_ARG && json(get()) == other);
    g_full = true;
    CHECK(set({}) == ESP_FAIL && json(get()) == other);  // not stored: not used either
    g_full = false;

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
    std::memcpy(&blob[blob.size() - sizeof(wrong)], &wrong, sizeof(wrong));
    init();
    CHECK(json(get()) == defaults);
    CHECK(g_open == 0);
}

int main() {
    test_json();
    test_use();
    test_flash();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
