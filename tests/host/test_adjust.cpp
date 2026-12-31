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

static Adjustment one(float measured, float actual) { return {0, 1, {{measured, actual}}}; }
static Adjustment two(Point a, Point b) { return {0, 2, {a, b}}; }

// ---------------------------------------------------------------------------
static void test_values() {
    std::printf("Adjustment: values\n");
    for (const float t : {-3.f, 0.f, 25.26f, 50.f}) CHECK(Adjustment{}.apply(t) == t);
    CHECK(near(one(25.26f, 25.43f).apply(25.26f), 25.43f) && near(one(25.26f, 25.43f).apply(10), 10.17f));
    CHECK(near(one(25, 24.2f).apply(0), -0.8f));
    // two points: right in both of them, and on the line through them everywhere else
    const Adjustment line = two({10, 10.1f}, {30, 30.5f});
    CHECK(near(line.apply(10), 10.1f) && near(line.apply(30), 30.5f) && near(line.apply(20), 20.3f) && near(line.apply(0), -0.1f));
    const Adjustment turned = two({30, 30.5f}, {10, 10.1f});  // the order does not matter
    for (const float t : {0.f, 17.f, 42.f}) CHECK(near(turned.apply(t), line.apply(t)));
}

static std::string reason(const Adjustment& a) {
    const ErrorText* e = refused(a);
    CHECK(valid(a) == !e);
    return e ? e->code : "";
}

static void test_refused() {
    std::printf("Adjustment: what is refused\n");
    CHECK(reason({}).empty() && reason(one(25, 25)).empty());
    CHECK(reason(one(25, 30)).empty() && reason(one(25, 20)).empty());
    CHECK(reason(one(25, 30.01f)) == "too_far" && reason(one(25, 19.99f)) == "too_far" && reason(one(25, NAN)) == "too_far");
    CHECK(reason(two({20, 20.2f}, {30, 30.3f})).empty() && reason(two({30, 30.3f}, {20, 20.2f})).empty());
    CHECK(reason(two({20.11f, 20}, {30.11f, 30})).empty());  // exactly 10 K, whatever a float makes of it
    CHECK(reason(two({20, 20}, {29.99f, 30})) == "too_close" && reason(two({20, 20}, {20, 20})) == "too_close");
    CHECK(reason(two({20, 20}, {30, 35.01f})) == "too_far" && reason(two({20, 14}, {30, 30})) == "too_far");
    CHECK(reason(two({20, 20}, {30, 30.9f})).empty() && reason(two({20, 20}, {30, 31.1f})) == "points_differ");
    CHECK(reason(two({20, 20}, {30, 28.9f})) == "points_differ" && reason(two({10, 10}, {40, 42.9f})).empty());
    // no water, and more points than there are
    CHECK(!valid(one(-1, -1)) && !valid(one(51, 51)));
    Adjustment many;
    many.count = 3;
    CHECK(!valid(many));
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
constexpr int kTokens = 24;

// The adjustment of this request, or the member that is refused
static std::string post(const std::string& body) {
    lgal::JsonToken tok[kTokens];
    lgal::JsonReader doc;
    CHECK(body.size() < 256 && doc.parse(body.data(), body.size(), tok, kTokens));
    Adjustment a = one(1, 2);
    const char* field = nullptr;
    if (parse(doc.root(), &a, &field)) return json(a);
    CHECK(field && a.count == 1 && a.points[0].actual == 2);
    return field ? field : "";
}

static void test_json() {
    std::printf("Adjustment: JSON\n");
    const std::string none = R"({"adjusted_at":null,"points":[]})";
    CHECK(json({}) == none && post(R"({"points":[]})") == none);
    CHECK(post(R"({"points":[{"measured":25.26,"actual":25.4}]})") == R"({"adjusted_at":null,"points":[{"measured":25.26,"actual":25.40}]})");
    Adjustment a = two({-0.31f, 0}, {49.99f, 50});
    a.utc = 1798470000;
    const std::string both = json(a);
    CHECK(both == R"({"adjusted_at":1798470000,"points":[{"measured":-0.31,"actual":0.00},{"measured":49.99,"actual":50.00}]})");
    // the largest answer can be sent as it is, only the meter sets the time
    CHECK(post(both) == R"({"adjusted_at":null,)" + both.substr(both.find("\"points\"")));

    for (const char* body : {"{}", "[]", "true", R"({"points":null})", R"({"points":{}})", R"({"points":[1]})", R"({"points":[{}]})",
                             R"({"points":[{"measured":25}]})", R"({"points":[{"actual":25}]})", R"({"points":[{"measured":"25","actual":25}]})",
                             R"({"points":[{"measured":25,"actual":-0.01}]})", R"({"points":[{"measured":49,"actual":50.01}]})",
                             R"({"points":[{"measured":25,"actual":1e1}]})", R"({"points":[{"measured":25,"actual":null}]})",
                             R"({"points":[{"measured":1,"actual":1},{"measured":20,"actual":20},{"measured":40,"actual":40}]})"})
        CHECK(post(body) == "points");
}

static void test_flash() {
    std::printf("Adjustment: flash\n");
    const std::string none = json({});
    Adjustment a = one(25.26f, 25.43f);
    a.utc = 1798470000;
    init();  // nothing stored yet
    CHECK(json(get()) == none && g_flash.empty());
    CHECK(set(a) == ESP_OK && json(get()) == json(a));
    init();  // after a restart
    CHECK(json(get()) == json(a));

    CHECK(set(one(25, 31)) == ESP_ERR_INVALID_ARG && json(get()) == json(a));
    flashsim::g_full = true;
    CHECK(set({}) == ESP_FAIL && json(get()) == json(a));  // not stored: not used either
    flashsim::g_full = false;
    CHECK(set({}) == ESP_OK && json(get()) == none);

    CHECK(set(a) == ESP_OK);
    std::string& blob = g_flash["temp_adjust"];
    const float right = 25.43f, wrong = 250;
    const size_t at = blob.find(std::string(reinterpret_cast<const char*>(&right), sizeof(right)));
    CHECK(at != std::string::npos);
    std::memcpy(&blob[at], &wrong, sizeof(wrong));
    init();
    CHECK(json(get()) == none);
    CHECK(flashsim::g_open == 0);
}

int main() {
    test_values();
    test_refused();
    test_json();
    test_flash();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
