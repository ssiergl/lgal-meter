// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Mutation fuzzer for the parsers of the meter that see input from outside the device: what an
// EZO circuit, or noise on its line, sends (tests/fuzz/run.sh, engine in
// components/lgal_core/tests/fuzz/fuzz.h).
//
//   fuzz_parsers [rounds per target] [seed]
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "fuzz.h"
#include "meter/ezo_core.h"

using namespace lgal::fuzz;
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
        for (const char* name : {"i", "C", "O", "Cal"}) {
            const char* v = ezo::values(line, name);
            if (!v) continue;
            if (kind != ezo::Line::Answer || v > line + len) std::abort();
            ezo::Info info;
            if (ezo::parse_info(v, &info) &&
                (info.kind == ezo::Kind::None || !std::strlen(info.firmware) || !ezo::kind_name(info.kind)))
                std::abort();
            for (const char* output : {"EC", "TDS", "S", "SG"}) ezo::listed(v, output);
        }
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
            bytes("?Slope,99.7,100.3, -0.89\r*OK\r"),
            bytes("?I,PH,1.0\r*UV\r*WA\r99999999999999999999999999999999999999.9\r")};
}

}  // namespace

int main(int argc, char** argv) { return run(argc, argv, {{"ezo", t_ezo, ezo_seeds(), false}}); }
