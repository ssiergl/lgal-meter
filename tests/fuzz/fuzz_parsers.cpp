// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Mutation fuzzer for the parsers of the meter that see input from outside the device: what an
// EZO circuit, or noise on its line, sends, and the settings of a request (tests/fuzz/run.sh,
// engine in components/lgal_core/tests/fuzz/fuzz.h).
//
//   fuzz_parsers [rounds per target] [seed]
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "fuzz.h"
#include "meter/config_core.h"
#include "meter/ezo_core.h"

using namespace lgal::fuzz;
namespace config = meter::config;
namespace ezo = meter::ezo;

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
    lgal::JsonToken tok[16];
    lgal::JsonReader doc;
    const char* field = nullptr;
    if (!doc.parse(body.data(), body.size(), tok, 16)) return false;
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
    return {bytes(R"({"temperature_only":false,"temperature_source":"sensor","fixed_celsius":25.00})"),
            bytes(R"({"temperature_only":true,"temperature_source":"fixed","fixed_celsius":0})"),
            bytes(R"({"fixed_celsius":49.995})")};
}

}  // namespace

int main(int argc, char** argv) {
    return run(argc, argv,
               {
                   {"ezo", t_ezo, ezo_seeds(), false},
                   {"config", t_config, config_seeds(), true},
               },
               {"\"sensor\"", "\"fixed\""});
}
