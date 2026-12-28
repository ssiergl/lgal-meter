// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the condition of the probe (meter/condition_core.h), the calibrations in flash
// (meter/condition.h) and their JSON (meter/state_json.h)
#include <cstdio>
#include <cstring>
#include <string>

#include "flash_sim.h"
#include "meter/condition.h"
#include "meter/state_json.h"

using namespace meter::condition;
using meter::cal::Step;
using meter::ezo::Point;
using flashsim::g_flash;

bool g_log_verbose = false;
static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

static Slope slope(float acid, float base, float offset) { return {acid, base, offset, true}; }

static void test_rating() {
    std::printf("Condition: rating\n");
    const auto rating = [](const Slope& s) {
        const char* name = rating_name(rate(s));
        return std::string(name ? name : "-");
    };
    // the examples of the data sheet for a new probe and for an aging one, of which only the side
    // above pH 7 has been calibrated here
    CHECK(rating(slope(91.3f, 92.1f, -9.4f)) == "good" && rating(slope(100, 89.5f, 22.9f)) == "aging");
    CHECK(rating(slope(71.3f, 89.5f, 22.9f)) == "worn");
    CHECK(rating(slope(100, 90, 15)) == "good" && rating(slope(90, 100, -15)) == "good" && rating(slope(105, 98, 0)) == "good");
    CHECK(rating(slope(100, 89.9f, 0)) == "aging" && rating(slope(89.9f, 97, 0)) == "aging" && rating(slope(97, 97, -15.1f)) == "aging");
    CHECK(rating(slope(85, 97, 30)) == "aging" && rating(slope(97, 84.9f, 0)) == "worn" && rating(slope(97, 97, -30.1f)) == "worn");
    CHECK(rating(slope(105.1f, 97, 0)) == "doubtful" && rating(slope(80, 110, 40)) == "doubtful");
    // only pH 7; without the offset, as with old firmware
    CHECK(rating(slope(100, 100, -9.4f)) == "good" && rating(slope(100, 100, 16)) == "aging");
    CHECK(rating({100, 92, 0, false}) == "good" && rating({100, 100, 0, false}) == "-");
}

static void test_due() {
    std::printf("Condition: reminder\n");
    constexpr int64_t kDone = 1798500000, kMonth = 2629746;
    CHECK(!due(Kind::Ph, kDone, 12, kDone) && !due(Kind::Ph, kDone, 12, kDone + 12 * kMonth - 1));
    CHECK(due(Kind::Ph, kDone, 12, kDone + 12 * kMonth) && due(Kind::Ph, kDone, 3, kDone + 4 * kMonth));
    CHECK(!due(Kind::Ph, kDone, 0, kDone + 100 * kMonth));  // no reminder
    CHECK(!due(Kind::Ph, 0, 12, kDone) && !due(Kind::Ph, kDone, 12, 0));  // one of the times is not known
    CHECK(!due(Kind::Ph, kDone, 12, kDone - 13 * kMonth));  // the clock is behind
    CHECK(!due(Kind::Ec, kDone, 12, kDone + 100 * kMonth) && !due(Kind::None, kDone, 12, kDone + 100 * kMonth));
}

static Record record(int64_t utc, Kind kind = Kind::Ph) {
    Record r;
    r.utc = utc;
    r.kind = kind;
    r.count = 2;
    r.steps[0] = {Point::Mid, 7.02f, true};
    r.steps[1] = {Point::High, 10.06f, true};
    r.has_slope = true;
    r.slope = slope(100, 92.1f, -9.4f);
    if (kind != Kind::Ec) return r;
    r.steps[0] = {Point::Dry, 0, true};
    r.steps[1] = {Point::Single, 53000, true};
    r.has_slope = false;
    return r;
}

static std::string times(const Records& r) {
    std::string s;
    for (int i = 0; i < r.count; ++i) s += std::to_string(r.record[i].utc) + " ";
    return s;
}

static void test_records() {
    std::printf("Condition: the last calibrations\n");
    Records r;
    CHECK(r.calibrated_at(Kind::Ph, 2) == 0);
    r.drop_newest();
    CHECK(r.count == 0 && valid(r));
    for (int i = 1; i <= 3; ++i) r.add(record(i));
    CHECK(times(r) == "3 2 1 ");
    r.drop_newest();
    CHECK(times(r) == "2 1 " && r.calibrated_at(Kind::Ph, 2) == 2);
    // another EZO has its own, and one without points has none
    r.add(record(5, Kind::Ec));
    CHECK(r.calibrated_at(Kind::Ph, 1) == 2 && r.calibrated_at(Kind::Ec, 1) == 5 && r.calibrated_at(Kind::Ec, 0) == 0);
    for (int i = 11; i <= 18; ++i) r.add(record(i));
    CHECK(times(r) == "18 17 16 15 14 13 12 11 " && valid(r) && r.calibrated_at(Kind::Ec, 1) == 0);
    r.add(record(19));
    CHECK(times(r) == "19 18 17 16 15 14 13 12 ");
    r.add(record(0));  // the time was not known: that is not the time of the one before
    CHECK(r.calibrated_at(Kind::Ph, 2) == 0);

    for (int wrong : {-1, Records::kMax + 1}) {
        Records w = r;
        w.count = wrong;
        CHECK(!valid(w));
    }
    Records w = r;
    w.record[7].count = 4;
    CHECK(!valid(w));
    w.count = 7;
    CHECK(valid(w));
}

static void test_flash() {
    std::printf("Condition: flash\n");
    init();  // nothing stored yet
    CHECK(records().count == 0 && g_flash.empty() && calibrated_at(Kind::Ph, 2) == 0);
    add(record(1));
    add(record(2));
    add(record(3));
    drop_newest();
    CHECK(times(records()) == "2 1 " && calibrated_at(Kind::Ph, 2) == 2);
    init();  // after a restart
    CHECK(times(records()) == "2 1 " && calibrated_at(Kind::Ph, 2) == 2);
    CHECK(records().record[1].steps[1].point == Point::High && records().record[1].slope.has_offset);
    std::string& blob = g_flash["cal_records"];
    const std::string good = blob;
    blob[0] = 9;  // of another version
    init();
    CHECK(records().count == 0);
    blob = good;
    blob[8] = 100;  // more than there can be
    init();
    CHECK(records().count == 0);
    CHECK(flashsim::g_open == 0);
}

static std::string json(const meter::probe::Status& s, const Records& r) {
    lgal::Json j;
    j.obj();
    meter::write_condition(j, s, r);
    j.end();
    return j.str();
}

static void test_json() {
    std::printf("Condition: JSON\n");
    meter::probe::Status s;
    Records r;
    CHECK(json(s, r) == R"({"slope":null,"k":null,"calibrations":[]})");
    s.has_slope = true;
    s.slope = slope(71.3f, 89.5f, 22.9f);
    r.add(record(0, Kind::Ec));
    r.add(record(1798500000));
    CHECK(json(s, r) ==
          R"({"slope":{"acid":71.3,"base":89.5,"offset_mv":22.9},"k":null,"calibrations":[)"
          R"({"calibrated_at":1798500000,"kind":"ph","steps":[{"point":"mid","value":7.02},{"point":"high","value":10.06}],)"
          R"("slope":{"acid":null,"base":92.1,"offset_mv":-9.4},"condition":"good"},)"
          R"({"calibrated_at":null,"kind":"ec","steps":[{"point":"dry","value":null},{"point":"single","value":53000}],)"
          R"("slope":null,"condition":null}]})");
    s.has_slope = false;
    s.k = 0.1f;
    CHECK(json(s, {}) == R"({"slope":null,"k":0.10,"calibrations":[]})");
    s.has_slope = true;
    s.slope = {98, 100, 0, false};
    CHECK(json(s, {}).find(R"({"slope":{"acid":98.0,"base":null,"offset_mv":null},)") == 0);
}

int main() {
    test_rating();
    test_due();
    test_records();
    test_flash();
    test_json();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
