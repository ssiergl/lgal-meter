// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Mutation fuzzer for the parsers of the meter that see input from outside the device: what an
// EZO circuit, or noise on its line, sends, the settings of a request and those for calibrating and adjusting; and
// for what a power cut may have left in the files of the history
// (tests/fuzz/run.sh, engine in components/lgal_core/tests/fuzz/fuzz.h).
//
//   fuzz_parsers [rounds per target] [seed]
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "fuzz.h"
#include "meter/adjust_core.h"
#include "meter/cal_json.h"
#include "meter/config_core.h"
#include "meter/ezo_core.h"
#include "meter/history_core.h"

using namespace lgal::fuzz;
namespace adjust = meter::adjust;
namespace cal = meter::cal;
namespace config = meter::config;
namespace ezo = meter::ezo;
namespace history = meter::history;

namespace {

Bytes bytes(const char* s) { return Bytes(s, s + std::strlen(s)); }

void t_ezo(const Bytes& b) {
    ezo::LineReader reader;
    for (uint8_t c : b) {
        const char* line = reader.feed(c);
        if (!line) continue;
        const size_t len = std::strlen(line);
        if (!len || len > ezo::kMaxLine) std::abort();
        const ezo::Line kind = ezo::classify(line);
        for (const char* name : {"i", "C", "O", "Cal", "Slope", "K", "Export"}) {
            const char* v = ezo::values(line, name);
            if (!v) continue;
            if (kind != ezo::Line::Answer || v > line + len) std::abort();
            ezo::Info info;
            if (ezo::parse_info(v, &info) &&
                (info.kind == ezo::Kind::None || !std::strlen(info.firmware) || !ezo::kind_name(info.kind)))
                std::abort();
            for (const char* output : {"EC", "TDS", "S", "SG"}) ezo::listed(v, output);
            ezo::Slope slope;
            if (ezo::parse_slope(v, &slope) &&
                !(std::isfinite(slope.acid) && std::isfinite(slope.base) && std::isfinite(slope.offset)))
                std::abort();
        }
        ezo::Backup backup;
        while (backup.add(line)) {
            if (std::strcmp(backup.string[backup.count - 1], line)) std::abort();
        }
        if (backup.count && (kind != ezo::Line::Data || backup.count != ezo::Backup::kStrings)) std::abort();
        for (size_t n = 1; n <= 3; ++n) {
            float v[3] = {};
            if (!ezo::numbers(line, v, n)) continue;
            if (kind != ezo::Line::Data) std::abort();
            for (float x : v)
                if (!std::isfinite(x)) std::abort();
        }
    }
}

std::vector<Bytes> ezo_seeds() {
    return {bytes("*RE\r7.123\r8.213\r*OK\r"),
            bytes("?i,pH,2.17\r*OK\r?C,1\r*OK\r"),
            bytes("?i,EC,2.13\r*OK\r?,O,EC,TDS,S,SG\r*OK\r?CAL,2\r"),
            bytes("53060,35.02\r*OK\r-1.22\r"),
            bytes("53060,28652,35.02,1.026\r*ER\r"),
            bytes("?Slope,99.7,100.3, -0.89\r*OK\r?Slope,99.7,100.3\r"),
            bytes("10,120\r596F75206172\r59 6F 75 20 61 72\r*DONE\r?Export,10,120\r?K,0.10\r"),
            bytes("?I,PH,1.0\r*UV\r*WA\r99999999999999999999999999999999999999.9\r")};
}

std::string text(const config::Config& c) {
    lgal::Json j;
    j.obj();
    config::write(j, c);
    j.end();
    return j.str();
}

bool parse(const std::string& body, config::Config* c) {
    lgal::JsonToken tok[48];
    lgal::JsonReader doc;
    const char* field = nullptr;
    if (!doc.parse(body.data(), body.size(), tok, 48)) return false;
    const bool ok = config::parse(doc.root(), c, &field);
    if (ok == (field != nullptr)) std::abort();
    return ok;
}

void t_config(const Bytes& b) {
    config::Config c;
    if (!parse(std::string(b.begin(), b.end()), &c)) {
        if (text(c) != text({})) std::abort();  // refused: nothing has changed
        return;
    }
    if (!config::valid(c)) std::abort();
    config::Config again;
    if (!parse(text(c), &again) || text(again) != text(c)) std::abort();
}

std::vector<Bytes> config_seeds() {
    return {bytes(R"({"temperature_source":"sensor","fixed_celsius":25.00,"remind_months":12,"water":"sea"})"),
            bytes(R"({"temperature_source":"fixed","fixed_celsius":0})"),
            bytes(R"({"fixed_celsius":49.995,"remind_months":0,"water":"fresh"})"),
            bytes(R"({"limits":{"ph":{"low":7.8,"high":8.6},"psu":{"low":33},"us_cm":{"high":500000},"celsius":{"low":null}}})")};
}

void t_adjust(const Bytes& b) {
    lgal::JsonToken tok[24];
    lgal::JsonReader doc;
    adjust::Adjustment a;
    const char* field = nullptr;
    if (!doc.parse(reinterpret_cast<const char*>(b.data()), b.size(), tok, 24)) return;
    if (adjust::parse(doc.root(), &a, &field) == (field != nullptr)) std::abort();
    if (adjust::valid(a) == (adjust::refused(a) != nullptr)) std::abort();
    if (adjust::refused(a)) return;
    // whatever is taken over, no value of the water moves far
    for (int i = 0; i < a.count; ++i)
        if (!(std::fabs(a.apply(a.points[i].measured) - a.points[i].actual) < 0.01f)) std::abort();
    for (const float t : {0.f, 25.f, 50.f})
        if (!(std::fabs(a.apply(t) - t) <= adjust::kMaxOffset + adjust::kMaxTurn * 60)) std::abort();
}

std::vector<Bytes> adjust_seeds() {
    return {bytes(R"({"points":[]})"), bytes(R"({"points":[{"measured":25.26,"actual":25.43}]})"),
            bytes(R"({"points":[{"measured":10.2,"actual":10},{"measured":30.5,"actual":30.1}]})")};
}

// A calibration with so many of its three points stored
cal::Run calibration(ezo::Kind kind, int stored) {
    using ezo::Point;
    cal::Run r;
    const uint8_t points = cal::bit(kind == ezo::Kind::Ph ? Point::Mid : Point::Dry) | cal::bit(Point::Low) | cal::bit(Point::High);
    r.request({.points = points}, kind, 0, 0);
    r.prepared(true);
    uint32_t now = 0;
    for (int i = 0;; ++i) {
        for (int k = 0; k < 20; ++k) {
            r.sensor(true, 25, now += 2000);
            r.add(r.current().value, now);
        }
        if (i == stored) return r;
        if (r.request({.action = cal::Request::Action::Store}, kind, 0, now) != cal::Error::None) std::abort();
        r.stored(true);
    }
}

void t_cal(const Bytes& b) {
    lgal::JsonToken tok[24], again[64];
    lgal::JsonReader doc;
    cal::Request r;
    r.points = 0xff;
    const char* field = nullptr;
    if (!doc.parse(reinterpret_cast<const char*>(b.data()), b.size(), tok, 24)) return;
    if (!cal::parse(doc.root(), &r, &field)) {
        if (!field || r.points != 0xff) std::abort();
        return;
    }
    if (field || !std::isfinite(r.value) || r.celsius < config::kMinCelsius || r.celsius > config::kMaxCelsius) std::abort();
    if (r.bottle && !cal::is_bottle(r.bottle)) std::abort();
    // whatever it asks for, the calibration stays one that makes sense
    for (ezo::Kind kind : {ezo::Kind::Ph, ezo::Kind::Ec}) {
        const bool ec = kind == ezo::Kind::Ec;
        for (int stored = 0; stored <= cal::Run::kSteps; ++stored) {
            cal::Run run = calibration(kind, stored);
            const cal::Error e = run.request(r, kind, 0, 0);
            if (e == cal::Error::None && r.action == cal::Request::Action::Start) std::abort();
            for (int i = ec; i < run.count(); ++i) {
                const float value = run.step(i).value;
                if (!(value >= (ec ? 10 : 1) && value <= (ec ? 500000 : 13)) || !cal::is_bottle(run.step(i).bottle)) std::abort();
            }
            if (run.count() && ec && run.step(0).value != 0) std::abort();
            lgal::Json j;
            j.obj();
            cal::write(j, run);
            j.end();
            if (!doc.parse(j.c_str(), j.str().size(), again, 64)) std::abort();
        }
    }
}

std::vector<Bytes> cal_seeds() {
    return {bytes(R"({"action":"start","water":"sea","points":["mid","low","high"]})"),
            bytes(R"({"action":"start","water":"fresh","k":0.1})"),
            bytes(R"({"action":"store","value":80000,"celsius":21})"),
            bytes(R"({"action":"set","value":10.06,"bottle_celsius":20,"celsius":21.5})"),
            bytes(R"({"action":"store","value":7,"celsius":null})"),
            bytes(R"({"action":"cancel"})"),
            bytes(R"({"action":"finish"})")};
}

void t_history(const Bytes& b) {
    // a line of the events
    history::Event e;
    const std::string line(b.begin(), b.end());
    if (history::parse(line.c_str(), &e)) {
        history::Event again;
        if (!history::parse(history::line(e).c_str(), &again) || history::line(again) != history::line(e)) std::abort();
        if (!*history::topic_name(history::topic_of(e.code)) || !*history::by_name(e.by)) std::abort();
    }
    // the values of some minutes, in a chart whose range is in the data as well
    int64_t ask[3] = {};
    std::memcpy(ask, b.data(), std::min(b.size(), sizeof(ask)));
    history::Range r;
    if (!history::make_range(ask[0], ask[1], ask[2], &r)) history::make_range(0, 86400, 5, &r);
    if (r.count < 1 || r.count > history::kMaxSteps || r.step_s < 60) std::abort();
    history::Chart chart(r);
    for (size_t at = 0; at + sizeof(history::Entry) <= b.size(); at += sizeof(history::Entry)) {
        history::Entry entry;
        std::memcpy(&entry, b.data() + at, sizeof(entry));
        int minute = 0;
        history::Values v;
        if (!history::unpack(entry, &minute, &v)) continue;
        if (minute < 0 || minute >= 1440) std::abort();
        for (const float x : {v.value, v.salinity, v.celsius})
            if (std::isinf(x)) std::abort();
        chart.add(r.from + minute * 60, v);
        if (history::csv(r.from + minute * 60, {}, v).size() > 90) std::abort();
    }
    lgal::Json j;
    j.obj();
    chart.write(j);
    j.end();
    lgal::JsonToken tok[2048];
    lgal::JsonReader doc;
    if (j.str().size() < 8000 && !doc.parse(j.c_str(), j.str().size(), tok, 2048)) std::abort();
}

std::vector<Bytes> history_seeds() {
    Bytes values;
    for (const history::Values& v : {history::Values{ezo::Kind::Ph, 8.213f, NAN, 25.43f}, history::Values{ezo::Kind::Ec, 53060, 35.02f, NAN},
                                     history::Values{ezo::Kind::None, NAN, NAN, 25}}) {
        const history::Entry e = history::pack(700, v);
        const auto* raw = reinterpret_cast<const uint8_t*>(&e);
        values.insert(values.end(), raw, raw + sizeof(e));
    }
    return {bytes("1798470000 alarm ph_low 0\n"), bytes("1798470000 settings - 2\n"), values};
}

}  // namespace

int main(int argc, char** argv) {
    return run(argc, argv,
               {
                   {"ezo", t_ezo, ezo_seeds(), false},
                   {"config", t_config, config_seeds(), true},
                   {"adjust", t_adjust, adjust_seeds(), true},
                   {"cal", t_cal, cal_seeds(), true},
                   {"history", t_history, history_seeds(), false},
               },
               {"\"sensor\"", "\"fixed\"", "\"mid\"", "\"single\"", "\"clear\""});
}
