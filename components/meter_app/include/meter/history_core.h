// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The history (docs/technical.md 7.4): the values of every minute and what has happened, in files of one day each,
// and what is asked of them. Only needs the C library, host-tested (tests/host/test_history.cpp); history.h puts
// the files into flash.

#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "lgal/json.h"
#include "meter/ezo_core.h"

namespace meter::history {

inline constexpr int kKeepDays = 90;  // older ones are deleted
inline constexpr int64_t kDay = 86400;

// The values of one minute, NAN = there was none
struct Values {
    ezo::Kind kind = ezo::Kind::None;  // which value it is
    float value = NAN;                 // pH, or µS/cm
    float salinity = NAN;              // PSU, only with Kind::Ec
    float celsius = NAN;

    bool any() const { return !std::isnan(value) || !std::isnan(salinity) || !std::isnan(celsius); }
};

// As it is in the file: 8 bytes
struct Entry {
    uint16_t minute;  // of the day (UTC), with the kind in the upper bits
    int16_t celsius;  // 0.01 °C
    uint16_t value;   // 0.001 pH, or conductivity with four digits
    uint16_t salinity;  // 0.01 PSU
};
static_assert(sizeof(Entry) == 8);
Entry pack(int minute, const Values& v);
bool unpack(const Entry& e, int* minute, Values* v);  // false: not one of ours

// Who has done it
enum class By : uint8_t { Device, Browser, ApiKey };
const char* by_name(By b);  // "device", "browser", "api_key"

struct Event {
    int64_t utc = 0;
    // "alarm", "warning", "over"; "calibration", "cleared", "restored"; "start", "updated"; and those of the core: "settings"
    std::string code;
    // more about it: the condition "ph_low", the rating "good", the settings "limits", the firmware before and now
    // "0.1.0/0.2.0"; may be empty
    std::string what = {};
    By by = By::Device;
};
// One line of the file, "1798470000 alarm ph_low 0"
std::string line(const Event& e);
bool parse(const char* line, Event* e);

// What an event is about
enum class Topic : uint8_t { Alarm, Calibration, Settings, System };
const char* topic_name(Topic t);  // "alarm", "calibration", "settings", "system"
bool parse_topic(const char* s, Topic* t);
Topic topic_of(const std::string& code);

// Which events
struct Query {
    int64_t from = 0, to = INT64_MAX;  // UTC, to itself does not belong to it
    std::optional<Topic> topic = {};
    size_t skip = 0, max = 50;
};

// The files in a directory: <day>.val and <day>.ev, the days counted since 1970 (UTC)
class Store {
public:
    explicit Store(std::string dir) : dir_(std::move(dir)) {}

    bool add(int64_t utc, const Values& v);
    bool add(const Event& e);
    // The values of a day, in the order in which they were stored
    std::vector<Entry> values(int64_t day) const;
    // The newest first
    std::vector<Event> events(const Query& q) const;

    // Deletes files older than kKeepDays, and more of the oldest while all together are larger than the budget.
    // Returns how many
    int prune(int64_t now, uint64_t budget) const;

private:
    struct File {
        int64_t day;
        bool values;
        uint64_t size;
    };
    std::string path(int64_t day, bool values) const;
    std::vector<File> files() const;  // the oldest first
    bool append(int64_t day, bool values, const void* data, size_t len) const;

    std::string dir_;
};

// A chart: so many steps of the same length, each with mean, smallest and largest value
struct Range {
    int64_t from = 0;    // UTC, start of the first step
    int32_t step_s = 0;  // full minutes
    int count = 0;

    int64_t to() const { return from + int64_t{step_s} * count; }
    int index(int64_t utc) const { return utc < from || utc >= to() ? -1 : static_cast<int>((utc - from) / step_s); }
};
inline constexpr int kMaxSteps = 400;
// from and to in seconds (UTC), step in minutes
bool make_range(int64_t from, int64_t to, int64_t step, Range* out);

class Chart {
public:
    explicit Chart(const Range& r);
    void add(int64_t utc, const Values& v);
    // Members into the open object: "from":…,"step":5,"ph":[[8.21,8.19,8.23],null,…],"celsius":[…]. A value that
    // was never there has no member.
    void write(lgal::Json& j) const;

private:
    struct Step {
        double sum = 0;
        float min = 0, max = 0;
        uint32_t n = 0;
    };
    struct Line {
        const char* name;
        int decimals;
        std::vector<Step> steps;  // empty = no value so far
    };
    void add(Line& l, int64_t utc, float v);

    Range range_;
    Line ph_{"ph", 3, {}}, us_cm_{"us_cm", 0, {}}, psu_{"psu", 2, {}}, celsius_{"celsius", 2, {}};
};

// "1798470000,2026-12-28 16:00,8.213,,,25.43"; local: the same moment in the time zone of the device
inline constexpr const char* kCsvHead = "utc,time,ph,us_cm,psu,celsius\r\n";
std::string csv(int64_t utc, const struct tm& local, const Values& v);

// Once a minute, and what has begun or ended since the last look
class Recorder {
public:
    // utc: 0 = no valid time. True when the values of this minute are to be kept
    bool minute(int64_t utc);
    // conditions: those of alarms.h, critical: how many of them, at the front, are alarms
    std::vector<Event> changes(const std::vector<std::string>& conditions, size_t critical);

private:
    int64_t minute_ = 0;
    std::vector<std::string> before_;
};

}  // namespace meter::history
