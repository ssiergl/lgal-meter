// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the history (meter/history_core.h): its files, what is asked of them, and what gets into them
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

#include "meter/history_core.h"

using namespace meter::history;
namespace ezo = meter::ezo;
using ezo::Kind;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

constexpr int64_t kNow = 1798470000;  // 2026-12-28 15:00 UTC
constexpr int64_t kToday = kNow / kDay;

static bool same(float a, float b, float d = 0) { return (std::isnan(a) && std::isnan(b)) || std::fabs(a - b) <= d; }

// ---------------------------------------------------------------------------
static Values back(int minute, const Values& v) {
    int m = -1;
    Values out;
    CHECK(unpack(pack(minute, v), &m, &out) && m == minute && out.kind == v.kind);
    return out;
}

static void test_entry() {
    std::printf("History: an entry\n");
    Values v = back(1439, {Kind::Ph, 8.213f, NAN, 25.43f});
    CHECK(same(v.value, 8.213f, 1e-6f) && same(v.salinity, NAN) && same(v.celsius, 25.43f, 1e-5f) && v.any());
    v = back(0, {Kind::Ec, 53060, 35.02f, NAN});
    CHECK(same(v.value, 53060) && same(v.salinity, 35.02f, 1e-5f) && same(v.celsius, NAN));
    v = back(7, {Kind::None, NAN, NAN, -3.1f});
    CHECK(same(v.value, NAN) && same(v.celsius, -3.1f, 1e-6f));
    CHECK(!back(7, {}).any());
    // conductivity keeps four digits
    for (const float us : {0.0f, 0.07f, 81.91f, 81.92f, 99.97f, 412.4f, 819.1f, 1413.0f, 8191.0f, 8192.0f, 12880.0f, 81910.0f, 81920.0f, 500000.0f})
        CHECK(same(back(1, {Kind::Ec, us}).value, us, us * 0.0007f + 0.005f));
    CHECK(same(back(1, {Kind::Ec, 1e9f}).value, 819100) && same(back(1, {Kind::Ec, -1}).value, 0));
    CHECK(same(back(1, {Kind::Ph, 99}).value, 65.534f, 1e-3f) && same(back(1, {.celsius = 1000}).celsius, 327.67f, 1e-3f));

    int m = 0;
    CHECK(!unpack({1440, 0, 0, 0}, &m, &v) && !unpack({0xFFFF, 0, 0, 0}, &m, &v));
}

static void test_line() {
    std::printf("History: an event\n");
    Event e;
    CHECK(line({kNow, "alarm", "ph_low"}) == "1798470000 alarm ph_low 0\n");
    CHECK(line({kNow, "settings", "", By::ApiKey}) == "1798470000 settings - 2\n");
    for (const Event& in : {Event{kNow, "alarm", "ph_low"}, Event{kNow, "settings", "", By::ApiKey}, Event{1, "x", "y", By::Browser}})
        CHECK(parse(line(in).c_str(), &e) && line(e) == line(in));
    CHECK(line({kNow, std::string(99, 'a'), std::string(99, 'b')}).size() < 96);
    CHECK(parse(line({kNow, std::string(99, 'a'), std::string(99, 'b')}).c_str(), &e) && e.code.size() == 23 && e.what.size() == 31);
    for (const char* bad : {"", "\n", "alarm", "1798470000", "1798470000 alarm ph_low", "0 alarm ph_low 0", "1798470000 alarm ph_low 3", "1798470000 alarm ph_low -1", "1798470000 alarm ph_low x"})
        CHECK(!parse(bad, &e));
    for (const Topic t : {Topic::Alarm, Topic::Calibration, Topic::Settings, Topic::System}) {
        Topic back = Topic::Alarm;
        CHECK(parse_topic(topic_name(t), &back) && back == t && !parse_topic("", &back) && !parse_topic("alarms", &back));
    }
    CHECK(topic_of("over") == Topic::Alarm && topic_of("cleared") == Topic::Calibration && topic_of("adjusted") == Topic::Calibration && topic_of("start") == Topic::System &&
          topic_of("updated") == Topic::System);
    CHECK(topic_of("key_added") == Topic::Settings && topic_of("what a new core has") == Topic::Settings);
    CHECK(std::string(by_name(By::Device)) == "device" && std::string(by_name(By::Browser)) == "browser" && std::string(by_name(By::ApiKey)) == "api_key");
}

// ---------------------------------------------------------------------------
struct Folder {
    std::string path;
    Folder() {
        const char* tmp = std::getenv("TMPDIR");
        path = std::string(tmp ? tmp : "/tmp") + "/lgal_meter_history";
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~Folder() { std::filesystem::remove_all(path); }
    void put(const std::string& name, size_t size = 8) const { std::ofstream(path + "/" + name, std::ios::binary) << std::string(size, '\0'); }
    std::string names() const {
        std::vector<std::string> all;
        for (const auto& f : std::filesystem::directory_iterator(path)) all.push_back(f.path().filename().string());
        std::sort(all.begin(), all.end());
        std::string s;
        for (const std::string& n : all) s += n + " ";
        return s;
    }
};

static std::string codes(const std::vector<Event>& all) {
    std::string s;
    for (const Event& e : all) s += e.code + " ";
    return s;
}

static void test_files() {
    std::printf("History: files\n");
    const Folder dir;
    Store store(dir.path);
    CHECK(store.values(kToday).empty() && store.events({}).empty() && store.prune(kNow, 0) == 0);
    CHECK(store.add(kToday * kDay - 1, {Kind::Ph, 8.1f}) && store.add(kToday * kDay, {Kind::Ph, 8.2f}) && store.add(kNow, {Kind::Ph, 8.3f}));
    CHECK(store.values(kToday - 1).size() == 1 && store.values(kToday).size() == 2 && store.values(kToday + 1).empty());
    int m = 0;
    Values v;
    CHECK(unpack(store.values(kToday)[1], &m, &v) && m == 15 * 60 && same(v.value, 8.3f, 1e-6f));
    for (int i = 0; i < 200; ++i) store.add(kNow + kDay + i * 60, {Kind::Ph, 8.2f});
    CHECK(store.values(kToday + 1).size() == 200);

    // events: the newest first, also when the clock was set back in between
    CHECK(store.add(Event{kNow - 3 * kDay, "a"}) && store.add(Event{kNow, "c"}) && store.add(Event{kNow - 60, "b"}) && store.add(Event{kNow, "d"}));
    CHECK(codes(store.events({})) == "d c b a " && codes(store.events({.max = 2})) == "d c " && codes(store.events({.skip = 3})) == "a ");
    CHECK(codes(store.events({.skip = 1, .max = 2})) == "c b " && store.events({.skip = 4}).empty());
    CHECK(codes(store.events({.to = kNow})) == "b a " && codes(store.events({.to = kNow - kDay})) == "a " && store.events({.to = kNow - 3 * kDay}).empty());
    CHECK(codes(store.events({.from = kNow})) == "d c " && codes(store.events({.from = kNow - 60, .to = kNow})) == "b " && store.events({.from = kNow + 1}).empty());
    CHECK(codes(store.events({.from = (kToday + 1) * kDay})).empty() && codes(store.events({.from = kToday * kDay, .to = kToday * kDay + 1})).empty());
    store.add(Event{kNow - 5 * kDay, "alarm", "ph_low"});
    store.add(Event{kNow - 4 * kDay, "over", "ph_low"});
    CHECK(codes(store.events({.topic = Topic::Alarm})) == "over alarm " && codes(store.events({.topic = Topic::Alarm, .skip = 1})) == "alarm ");
    CHECK(codes(store.events({.topic = Topic::Settings, .max = 3})) == "d c b " && store.events({.topic = Topic::System}).empty());
    std::ofstream(dir.path + "/" + std::to_string(kToday) + ".ev", std::ios::app) << "what is this?\n" << line({kNow + 1, "e"});
    CHECK(codes(store.events({.max = 2})) == "e d ");

    Store nowhere(dir.path + "/missing");
    CHECK(!nowhere.add(kNow, Values{}) && !nowhere.add(Event{kNow, "a"}) && nowhere.events({}).empty() && nowhere.prune(kNow, 0) == 0);
}

static void test_prune() {
    std::printf("History: old files\n");
    const Folder dir;
    const Store store(dir.path);
    const auto name = [](int64_t age, const char* type) { return std::to_string(kToday - age) + type; };
    for (const int age : {92, 91, 90, 1, 0}) dir.put(name(age, ".val"), 100);
    dir.put(name(91, ".ev"));
    dir.put("notes.txt");
    dir.put("x.val");
    CHECK(store.prune(kNow, 1000) == 3);
    CHECK(dir.names() == name(90, ".val") + " " + name(1, ".val") + " " + name(0, ".val") + " notes.txt x.val ");
    CHECK(store.prune(kNow, 300) == 0 && store.prune(kNow, 299) == 1);
    CHECK(store.prune(kNow, 0) == 1 && dir.names() == name(0, ".val") + " notes.txt x.val ");  // never what is of today
}

// ---------------------------------------------------------------------------
static std::string json(const Chart& c) {
    lgal::Json j;
    j.obj();
    c.write(j);
    j.end();
    return j.str();
}

static void test_range() {
    std::printf("History: what is asked\n");
    Range r;
    CHECK(make_range(kNow, kNow + 86400, 5, &r) && r.count == 288 && r.step_s == 300 && r.to() == kNow + 86400);
    CHECK(make_range(kNow, kNow + 301, 5, &r) && r.count == 2);  // a step that has begun
    CHECK(r.index(kNow - 1) == -1 && r.index(kNow) == 0 && r.index(kNow + 299) == 0 && r.index(kNow + 300) == 1 && r.index(kNow + 600) == -1);
    CHECK(make_range(0, 400 * 60, 1, &r) && !make_range(0, 400 * 60 + 1, 1, &r));
    CHECK(make_range(kNow, kNow + 90 * 86400, 1440, &r) && r.count == 90);
    CHECK(!make_range(kNow, kNow, 5, &r) && !make_range(kNow, kNow - 1, 5, &r) && !make_range(-1, 60, 5, &r));
    CHECK(!make_range(0, 60, 0, &r) && !make_range(0, 60, 1441, &r) && !make_range(0, INT64_MAX, 1440, &r) && !make_range(0, 60, INT64_MAX, &r));
}

static void test_chart() {
    std::printf("History: chart\n");
    Range r;
    make_range(kNow, kNow + 900, 5, &r);
    CHECK(json(Chart(r)) == R"({"from":1798470000,"step":5,"count":3})");
    Chart ph(r);
    ph.add(kNow - 60, {Kind::Ph, 1, NAN, 1});  // outside
    ph.add(kNow, {Kind::Ph, 8.2f, NAN, NAN});
    ph.add(kNow + 240, {Kind::Ph, 8.23f, NAN, NAN});
    ph.add(kNow + 60, {Kind::Ph, 8.17f, NAN, NAN});
    ph.add(kNow + 600, {Kind::None, NAN, NAN, 25.4f});
    ph.add(kNow + 900, {Kind::Ph, 1, NAN, 1});
    CHECK(json(ph) == R"({"from":1798470000,"step":5,"count":3,"ph":[[8.200,8.170,8.230],null,null],"celsius":[null,null,[25.40,25.40,25.40]]})");
    Chart ec(r);
    ec.add(kNow, {Kind::Ec, 53060, 35.02f, NAN});
    ec.add(kNow + 300, {Kind::Ec, 99.9f, 0.05f, NAN});
    ec.add(kNow + 360, {Kind::Ec, 412, 0.2f, NAN});
    CHECK(json(ec) == R"({"from":1798470000,"step":5,"count":3,"us_cm":[[53060,53060,53060],[256.0,99.90,412.0],null],)"
                      R"("psu":[[35.02,35.02,35.02],[0.13,0.05,0.20],null]})");
}

static void test_csv() {
    std::printf("History: CSV\n");
    struct tm t {};
    t.tm_year = 126;
    t.tm_mon = 11;
    t.tm_mday = 28;
    t.tm_hour = 16;
    CHECK(csv(kNow, t, {Kind::Ph, 8.2134f, NAN, 25.43f}) == "1798470000,2026-12-28 16:00,8.213,,,25.43\r\n");
    CHECK(csv(kNow, t, {Kind::Ec, 53060, 35.02f, NAN}) == "1798470000,2026-12-28 16:00,,53060,35.02,\r\n");
    CHECK(csv(kNow, t, {Kind::Ec, 412.4f, 0.2f, NAN}) == "1798470000,2026-12-28 16:00,,412.4,0.20,\r\n");
    CHECK(csv(kNow, t, {Kind::None, NAN, NAN, 25}) == "1798470000,2026-12-28 16:00,,,,25.00\r\n");
}

static std::string text(const std::vector<Event>& all) {
    std::string s;
    for (const Event& e : all) s += e.code + ":" + e.what + " ";
    return s;
}

static void test_recorder() {
    std::printf("History: what gets into it\n");
    Recorder r;
    CHECK(!r.minute(0) && r.minute(kNow) && !r.minute(kNow) && !r.minute(kNow + 59) && r.minute(kNow + 60));
    CHECK(r.minute(kNow) && !r.minute(0));  // the clock was set back
    CHECK(r.changes({}, 0).empty());
    CHECK(text(r.changes({"ph_low", "time_invalid"}, 1)) == "alarm:ph_low warning:time_invalid ");
    CHECK(r.changes({"ph_low", "time_invalid"}, 1).empty());
    CHECK(text(r.changes({"temperature_high", "ph_low"}, 2)) == "over:time_invalid alarm:temperature_high ");
    CHECK(text(r.changes({}, 0)) == "over:temperature_high over:ph_low ");
}

int main() {
    test_entry();
    test_line();
    test_files();
    test_prune();
    test_range();
    test_chart();
    test_csv();
    test_recorder();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
