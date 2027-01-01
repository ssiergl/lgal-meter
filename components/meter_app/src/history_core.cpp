// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/history_core.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>

namespace meter::history {

namespace {
constexpr uint16_t kNoValue = 0xFFFF;
constexpr int16_t kNoCelsius = INT16_MIN;
constexpr int kMinutes = 1440;
constexpr int kKindShift = 14;
constexpr uint16_t kMinuteMask = (1 << kKindShift) - 1;

uint16_t scaled(float v, float scale) {
    if (std::isnan(v)) return kNoValue;
    return static_cast<uint16_t>(std::clamp(std::lround(v * scale), 0L, 0xFFFEL));
}
float value(uint16_t v, float scale) { return v == kNoValue ? NAN : static_cast<float>(v) / scale; }

// Conductivity goes from 0.07 to 500 000 µS/cm: 13 bits for the digits, 3 for the decimal places
constexpr int kDigits = 8191;
constexpr float kScale[] = {100, 10, 1, 0.1f, 0.01f};
uint16_t pack_us(float v) {
    if (std::isnan(v)) return kNoValue;
    for (unsigned e = 0; e < std::size(kScale); ++e) {
        const long digits = std::lround(std::max(v, 0.0f) * kScale[e]);
        if (digits <= kDigits) return static_cast<uint16_t>(e << 13 | static_cast<unsigned>(digits));
    }
    return static_cast<uint16_t>((std::size(kScale) - 1) << 13 | kDigits);
}
float unpack_us(uint16_t v) { return v == kNoValue || v >> 13 >= std::size(kScale) ? NAN : static_cast<float>(v & kDigits) / kScale[v >> 13]; }

struct Close {
    void operator()(std::FILE* f) const { std::fclose(f); }
};
using FilePtr = std::unique_ptr<std::FILE, Close>;
}  // namespace

Entry pack(int minute, const Values& v) {
    Entry e;
    e.minute = static_cast<uint16_t>(static_cast<unsigned>(v.kind) << kKindShift | static_cast<unsigned>(minute));
    e.celsius = std::isnan(v.celsius) ? kNoCelsius : static_cast<int16_t>(std::clamp(std::lround(v.celsius * 100), -32767L, 32767L));
    e.value = v.kind == ezo::Kind::Ec ? pack_us(v.value) : scaled(v.value, 1000);
    e.salinity = scaled(v.salinity, 100);
    return e;
}

bool unpack(const Entry& e, int* minute, Values* v) {
    const unsigned kind = e.minute >> kKindShift;
    *minute = e.minute & kMinuteMask;
    if (*minute >= kMinutes || kind > static_cast<unsigned>(ezo::Kind::Ec)) return false;
    v->kind = static_cast<ezo::Kind>(kind);
    v->celsius = e.celsius == kNoCelsius ? NAN : static_cast<float>(e.celsius) / 100;
    v->value = v->kind == ezo::Kind::Ec ? unpack_us(e.value) : value(e.value, 1000);
    v->salinity = value(e.salinity, 100);
    return true;
}

const char* by_name(By b) {
    switch (b) {
        case By::Device: return "device";
        case By::Browser: return "browser";
        case By::ApiKey: return "api_key";
    }
    return "device";
}

std::string line(const Event& e) {
    char s[96];
    std::snprintf(s, sizeof(s), "%" PRId64 " %.23s %.31s %d\n", e.utc, e.code.c_str(), e.what.empty() ? "-" : e.what.c_str(),
                  static_cast<int>(e.by));
    return s;
}

bool parse(const char* line, Event* e) {
    char code[24], what[32];
    int by = 0;
    if (std::sscanf(line, "%" SCNd64 " %23s %31s %d", &e->utc, code, what, &by) != 4) return false;
    if (e->utc <= 0 || by < 0 || by > static_cast<int>(By::ApiKey)) return false;
    e->code = code;
    e->what = std::strcmp(what, "-") == 0 ? "" : what;
    e->by = static_cast<By>(by);
    return true;
}

const char* topic_name(Topic t) {
    switch (t) {
        case Topic::Alarm: return "alarm";
        case Topic::Calibration: return "calibration";
        case Topic::Settings: return "settings";
        case Topic::System: return "system";
    }
    return "system";
}

bool parse_topic(const char* s, Topic* t) {
    for (const Topic one : {Topic::Alarm, Topic::Calibration, Topic::Settings, Topic::System}) {
        if (std::strcmp(s, topic_name(one)) != 0) continue;
        *t = one;
        return true;
    }
    return false;
}

Topic topic_of(const std::string& code) {
    static const struct {
        const char* code;
        Topic topic;
    } kTopics[] = {
        {"alarm", Topic::Alarm},          {"warning", Topic::Alarm},    {"over", Topic::Alarm},   {"calibration", Topic::Calibration},
        {"cleared", Topic::Calibration}, {"restored", Topic::Calibration}, {"adjusted", Topic::Calibration}, {"unadjusted", Topic::Calibration},
        {"start", Topic::System},         {"updated", Topic::System},
    };
    for (const auto& t : kTopics)
        if (code == t.code) return t.topic;
    return Topic::Settings;
}

// ---------------------------------------------------------------------------
std::string Store::path(int64_t day, bool values) const { return dir_ + "/" + std::to_string(day) + (values ? ".val" : ".ev"); }

bool Store::append(int64_t day, bool values, const void* data, size_t len) const {
    const FilePtr f(std::fopen(path(day, values).c_str(), "ab"));
    return f && std::fwrite(data, 1, len, f.get()) == len && std::fflush(f.get()) == 0;
}

bool Store::add(int64_t utc, const Values& v) {
    const Entry e = pack(static_cast<int>(utc % kDay / 60), v);
    return append(utc / kDay, true, &e, sizeof(e));
}

bool Store::add(const Event& e) {
    const std::string s = line(e);
    return append(e.utc / kDay, false, s.data(), s.size());
}

std::vector<Entry> Store::values(int64_t day) const {
    std::vector<Entry> all;
    const FilePtr f(std::fopen(path(day, true).c_str(), "rb"));
    if (!f) return all;
    struct stat st {};
    if (stat(path(day, true).c_str(), &st) == 0) all.reserve(static_cast<size_t>(st.st_size) / sizeof(Entry));
    Entry part[64];
    for (size_t n; (n = std::fread(part, sizeof(Entry), std::size(part), f.get())) > 0;) all.insert(all.end(), part, part + n);
    return all;
}

std::vector<Event> Store::events(const Query& q) const {
    std::vector<Event> found;
    size_t skip = q.skip;
    const std::vector<File> all = files();
    for (auto file = all.rbegin(); file != all.rend() && found.size() < q.max; ++file) {
        if (file->values || file->day * kDay >= q.to || (file->day + 1) * kDay <= q.from) continue;
        const FilePtr f(std::fopen(path(file->day, false).c_str(), "r"));
        if (!f) continue;
        std::vector<Event> day;
        char text[96];
        for (Event e; std::fgets(text, sizeof(text), f.get());)
            if (parse(text, &e) && e.utc >= q.from && e.utc < q.to && (!q.topic || topic_of(e.code) == *q.topic)) day.push_back(e);
        // the clock may have been set back in between
        std::stable_sort(day.begin(), day.end(), [](const Event& a, const Event& b) { return a.utc < b.utc; });
        for (auto e = day.rbegin(); e != day.rend() && found.size() < q.max; ++e) {
            if (skip) --skip;
            else found.push_back(*e);
        }
    }
    return found;
}

std::vector<Store::File> Store::files() const {
    std::vector<File> all;
    DIR* dir = opendir(dir_.c_str());
    if (!dir) return all;
    while (const dirent* d = readdir(dir)) {
        char* end = nullptr;
        const long day = std::strtol(d->d_name, &end, 10);
        const bool values = std::strcmp(end, ".val") == 0;
        if (end == d->d_name || (!values && std::strcmp(end, ".ev") != 0)) continue;
        struct stat st {};
        if (stat(path(day, values).c_str(), &st) == 0) all.push_back({day, values, static_cast<uint64_t>(st.st_size)});
    }
    closedir(dir);
    std::sort(all.begin(), all.end(), [](const File& a, const File& b) { return a.day < b.day; });
    return all;
}

int Store::prune(int64_t now, uint64_t budget) const {
    const std::vector<File> all = files();
    uint64_t size = 0;
    for (const File& f : all) size += f.size;
    int deleted = 0;
    for (const File& f : all) {
        const bool old = f.day < now / kDay - kKeepDays;
        if (!old && (size <= budget || f.day >= now / kDay)) break;  // what is of today stays
        size -= f.size;
        if (std::remove(path(f.day, f.values).c_str()) == 0) ++deleted;
    }
    return deleted;
}

// ---------------------------------------------------------------------------
bool make_range(int64_t from, int64_t to, int64_t step, Range* out) {
    constexpr int64_t kLast = 0xFFFFFFFF;  // 2106
    if (from < 0 || to <= from || to > kLast || step < 1 || step > kMinutes) return false;
    const int64_t step_s = step * 60, count = (to - from + step_s - 1) / step_s;
    if (count > kMaxSteps) return false;
    *out = {from, static_cast<int32_t>(step_s), static_cast<int>(count)};
    return true;
}

Chart::Chart(const Range& r) : range_(r) {}

void Chart::add(Line& l, int64_t utc, float v) {
    const int i = range_.index(utc);
    if (i < 0 || std::isnan(v)) return;
    if (l.steps.empty()) l.steps.resize(static_cast<size_t>(range_.count));
    Step& s = l.steps[static_cast<size_t>(i)];
    s.min = s.n ? std::min(s.min, v) : v;
    s.max = s.n ? std::max(s.max, v) : v;
    s.sum += static_cast<double>(v);
    ++s.n;
}

void Chart::add(int64_t utc, const Values& v) {
    add(v.kind == ezo::Kind::Ec ? us_cm_ : ph_, utc, v.value);
    add(psu_, utc, v.salinity);
    add(celsius_, utc, v.celsius);
}

void Chart::write(lgal::Json& j) const {
    j.kv("from", range_.from).kv("step", static_cast<int>(range_.step_s / 60)).kv("count", range_.count);
    for (const Line* l : {&ph_, &us_cm_, &psu_, &celsius_}) {
        if (l->steps.empty()) continue;
        const auto decimals = [this, l](double v) { return l == &us_cm_ ? ezo::decimals(static_cast<float>(v)) : l->decimals; };
        j.arr(l->name);
        for (const Step& s : l->steps) {
            if (!s.n) {
                j.null(nullptr);
                continue;
            }
            j.arr();
            for (const double v : {s.sum / s.n, static_cast<double>(s.min), static_cast<double>(s.max)}) j.v(v, decimals(v));
            j.end();
        }
        j.end();
    }
}

std::string csv(int64_t utc, const struct tm& local, const Values& v) {
    char s[96];
    const size_t n = std::strftime(s, sizeof(s), "%Y-%m-%d %H:%M", &local);
    std::string row = std::to_string(utc) + "," + std::string(s, n);
    const auto cell = [&](float x, int decimals) {
        row += ',';
        if (std::isnan(x)) return;
        std::snprintf(s, sizeof(s), "%.*f", decimals, static_cast<double>(x));
        row += s;
    };
    const bool ec = v.kind == ezo::Kind::Ec;
    cell(ec ? NAN : v.value, 3);
    cell(ec ? v.value : NAN, ezo::decimals(ec ? v.value : 0));
    cell(v.salinity, 2);
    cell(v.celsius, 2);
    return row + "\r\n";
}

// ---------------------------------------------------------------------------
bool Recorder::minute(int64_t utc) {
    if (utc <= 0 || utc / 60 == minute_) return false;
    minute_ = utc / 60;
    return true;
}

std::vector<Event> Recorder::changes(const std::vector<std::string>& conditions, size_t critical) {
    std::vector<Event> found;
    const auto has = [](const std::vector<std::string>& all, const std::string& one) { return std::find(all.begin(), all.end(), one) != all.end(); };
    for (const std::string& c : before_)
        if (!has(conditions, c)) found.push_back({.code = "over", .what = c});
    for (size_t i = 0; i < conditions.size(); ++i)
        if (!has(before_, conditions[i])) found.push_back({.code = i < critical ? "alarm" : "warning", .what = conditions[i]});
    before_ = conditions;
    return found;
}

}  // namespace meter::history
