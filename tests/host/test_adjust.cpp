// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the adjustment of the temperature: what it does to a value, from and to JSON
// (meter/adjust_core.h) and in flash (meter/adjust.h)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "flash_sim.h"
#include "meter/adjust.h"

using namespace meter::adjust;
using flashsim::g_flash;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

static bool near(float a, float b) { return std::fabs(a - b) < 0.005f; }

static Adjustment by(float offset, int64_t utc = 0) { return {utc, true, offset}; }

// ---------------------------------------------------------------------------
static void test_values() {
    std::printf("Adjustment: values\n");
    for (const float t : {-3.f, 0.f, 25.26f, 50.f}) CHECK(Adjustment{}.apply(t) == t && near(by(0.17f).apply(t), t + 0.17f));
    CHECK(near(by(-0.8f).apply(0), -0.8f) && by(0).apply(25) == 25);
    CHECK(valid({}) && valid(by(5)) && valid(by(-5)) && !valid(by(5.01f)) && !valid(by(-5.01f)) && !valid(by(NAN)));
}

// ---------------------------------------------------------------------------
static std::string json(const Adjustment& a) {
    lgal::Json j;
    j.obj();
    write(j, a);
    j.end();
    return j.str();
}

// As many as in post_adjustment() (meter_api.cpp)
constexpr int kTokens = 8;

// The adjustment of this request, or nothing if it is refused
static std::string post(const std::string& body) {
    lgal::JsonToken tok[kTokens];
    lgal::JsonReader doc;
    CHECK(body.size() < 128 && doc.parse(body.data(), body.size(), tok, kTokens));
    Adjustment a = by(2);
    if (parse(doc.root(), &a)) return json(a);
    CHECK(a.made && a.offset == 2);
    return "";
}

static void test_json() {
    std::printf("Adjustment: JSON\n");
    const std::string none = R"({"adjusted_at":null,"offset":null})";
    CHECK(json({}) == none && post(R"({"offset":null})") == none);
    CHECK(post(R"({"offset":0.17})") == R"({"adjusted_at":null,"offset":0.17})");
    CHECK(post(R"({"offset":0})") == R"({"adjusted_at":null,"offset":0.00})");  // compared, and there was no difference
    CHECK(post(R"({"offset":5})") == R"({"adjusted_at":null,"offset":5.00})");
    // the answer can be sent as it is, only the meter sets the time
    CHECK(json(by(-4.99f, 1798470000)) == R"({"adjusted_at":1798470000,"offset":-4.99})");
    CHECK(post(R"({"adjusted_at":1798470000,"offset":-4.99})") == R"({"adjusted_at":null,"offset":-4.99})");

    for (const char* body : {"{}", "[]", "true", R"({"offset":"1"})", R"({"offset":{}})", R"({"offset":false})", R"({"offset":1e1})",
                             R"({"offset":5.01})", R"({"offset":-5.01})", R"({"points":[]})"})
        CHECK(post(body).empty());
}

static void test_flash() {
    std::printf("Adjustment: flash\n");
    const std::string none = json({});
    const Adjustment a = by(0.17f, 1798470000);
    init();  // nothing stored yet
    CHECK(json(get()) == none && g_flash.empty());
    CHECK(set(a) == ESP_OK && json(get()) == json(a));
    init();  // after a restart
    CHECK(json(get()) == json(a));

    CHECK(set(by(6)) == ESP_ERR_INVALID_ARG && json(get()) == json(a));
    flashsim::g_full = true;
    CHECK(set({}) == ESP_FAIL && json(get()) == json(a));  // not stored: not used either
    flashsim::g_full = false;
    CHECK(set({}) == ESP_OK && json(get()) == none);

    CHECK(set(a) == ESP_OK);
    std::string& blob = g_flash["temp_adjust"];
    const float right = 0.17f, wrong = 250;
    const size_t at = blob.find(std::string(reinterpret_cast<const char*>(&right), sizeof(right)));
    CHECK(at != std::string::npos);
    std::memcpy(&blob[at], &wrong, sizeof(wrong));
    init();
    CHECK(json(get()) == none);
    CHECK(flashsim::g_open == 0);
}

int main() {
    test_values();
    test_json();
    test_flash();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
