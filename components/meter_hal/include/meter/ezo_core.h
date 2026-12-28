// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// What the EZO circuits of Atlas Scientific (pH, EC) send in UART mode: lines of ASCII, each ended
// by <cr>. Pure logic, host-tested (tests/host/test_ezo.cpp) and fuzzed (tests/fuzz); ezo.h talks
// to the circuit.

#include <cstddef>
#include <cstdint>

namespace meter::ezo {

inline constexpr size_t kMaxLine = 40;  // longest string of the data sheets

// Puts characters together to lines. A line that is too long or has a character that is not ASCII
// text is dropped: the transfer was disturbed or the baud rate is wrong.
class LineReader {
public:
    // The line that this character ends, without <cr> and valid until the next call, or nullptr
    const char* feed(uint8_t c);
    void clear() { len_ = 0, bad_ = false; }

private:
    char buf_[kMaxLine + 1] = {};
    size_t len_ = 0;
    bool bad_ = false;
};

enum class Line : uint8_t {
    Ok,       // *OK: the command is done
    Error,    // *ER: it was not understood
    Started,  // *RS, *RE: the circuit restarts or is ready, its temperature is back at 25 °C
    Code,     // another response code: *OV, *UV (supply too high, too low), *SL, *WA
    Answer,   // "?name,values" to the query "name,?"
    Data,     // anything else: a reading
};
Line classify(const char* line);

// Values of the answer to a query: "?Cal,2" -> "2". nullptr when the line answers another query.
const char* values(const char* line, const char* name);

// Exactly n decimal numbers, separated by commas
bool numbers(const char* s, float* out, size_t n);

// Is this name in the list ("EC,TDS,S,SG")? Upper and lower case are the same.
bool listed(const char* list, const char* name);

enum class Kind : uint8_t {
    None,
    Ph,
    Ec,
    Other,  // a circuit for something else (ORP, dissolved oxygen …)
};
const char* kind_name(Kind k);  // "ph", "ec", "other" or nullptr

struct Info {
    Kind kind = Kind::None;
    char firmware[8] = {};
};
bool parse_info(const char* values, Info* out);  // answer to "i": "pH,2.16"

struct Reading {
    float value = 0;     // pH, or conductivity in µS/cm
    float salinity = 0;  // only EC: practical salinity (PSU)
};

}  // namespace meter::ezo
