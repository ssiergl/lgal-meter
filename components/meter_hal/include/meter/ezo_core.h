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
    Done,     // *DONE: the last string of an export was the one before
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
// Decimals of a conductivity: the EZO gives at most four digits that count
constexpr int decimals(float us_cm) { return us_cm < 100 ? 2 : us_cm < 1000 ? 1 : 0; }

// Points of a calibration. EZO pH: Mid first, it deletes the others; Low and High are for the sides
// below and above pH 7. EZO EC: Dry first, then Single, or Low and High.
enum class Point : uint8_t { Mid, Low, High, Dry, Single };
const char* point_name(Point p);  // "mid", "low", "high", "dry", "single"

// The command that stores a point: "Cal,mid,7.00", "Cal,dry", "Cal,53000". value: pH, or
// conductivity in µS/cm
struct Command {
    char text[20];
};
Command calibrate_command(Kind kind, Point p, float value);

// How a calibrated pH probe compares with the ideal one. The two sides of pH 7 are calibrated
// separately; one that is not calibrated has exactly 100 %.
struct Slope {
    float acid = 100, base = 100;  // %
    float offset = 0;              // mV in pH 7, ideal is 0
    bool has_offset = false;       // from firmware 2.13 on
};
bool parse_slope(const char* values, Slope* out);  // answer to "Slope,?": "99.7,100.3, -0.89"

// A calibration as the circuit gives it out, to be given back to it later: strings of hex digits
struct Backup {
    static constexpr size_t kStrings = 24, kLength = 20;  // the data sheets show 10 of 12 characters
    uint8_t count = 0;
    char string[kStrings][kLength + 1] = {};

    bool add(const char* s);  // false: this is no such string, or there are too many
    bool operator==(const Backup& b) const;
};

}  // namespace meter::ezo
