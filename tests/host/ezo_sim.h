// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Simulated EZO circuit on the UART, after the data sheets of the EZO pH (V 6.2, and that of the
// first firmware) and the EZO EC (V 5.4), on calibrating also of the EZO Complete EC (V 1.3). It has
// its own baud rate: with the wrong one both sides only hear noise. Its functions stand in for the
// UART driver, and for those of the task watchdog: to be included by one source file of a test program.
//
// It shows `value` as it is, or with `probe.connected` what a probe with its errors gives in a
// solution, through the calibration that was stored.

#include <strings.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <set>
#include <string>
#include <vector>

#include "driver/uart.h"
#include "esp_task_wdt.h"

namespace ezosim {

inline double g_now = 0;  // ms

// A probe in the water or in a solution
struct Probe {
    bool connected = false;
    // its errors: a pH probe that is new but not perfect, a conductivity probe that shows too much
    double offset = -9.4, acid = 91.3, base = 92.1;  // mV in pH 7, % of the ideal slope
    double factor = 1.2, leak = 3;                   // µS/cm more, also when it is dry

    double celsius = 25;  // of the solution
    // Into another solution: pH, or conductivity in µS/cm. The probe follows with this time constant.
    void dip(double solution, double t = 25, double seconds = 4) {
        from_ = level(), to_ = solution, since_ = g_now, tau_ = seconds * 1000;
        celsius = t;
    }
    double level() const { return to_ + (from_ - to_) * std::exp((since_ - g_now) / tau_); }

private:
    double from_ = 7, to_ = 7, since_ = 0, tau_ = 1;
};

// What an EZO keeps of its calibration
struct Calibration {
    double points = 0;                          // as "Cal,?" shows them
    double offset = 0, acid = 100, base = 100;  // pH
    double dry = 0, low_at = 0, low = 0, high_at = 1, high = 1;  // EC: raw values and what to show there
    double k = 1;
};

struct Circuit {
    std::string type = "pH", firmware = "2.17";
    bool plugged_in = true;
    // settings it keeps, as delivered
    uint32_t baud = 9600;
    bool continuous = true, ok = true;
    std::set<std::string> outputs = {"EC"};
    int points = 0;
    Calibration cal;  // with a probe
    // the first firmware: other names for two commands, *OK before the answer
    bool old = false;
    // not in the data sheets: does it take the high point of a pH calibration without the low one,
    // is there a name in front of the answer to "Export,?", and does "Import" work as described?
    bool high_needs_low = false, export_has_name = false, import_is_silent = false;
    int export_strings = -1;  // so many instead of its own, such as 0 because it is not calibrated
    // does "Cal,clear" of an EZO EC also reset the cell constant, and is it missing in the export?
    bool clear_forgets_k = false, export_without_k = false;
    std::string sent, received;  // noise on the line: this command arrives as that one

    float value = 7.5f, salinity = 35;
    Probe probe;
    float temperature = 25;  // forgotten when it restarts
    bool asleep = false;
    double cut_at = 0;         // its supply fails for a moment at this time, 0 = not
    int readings = 0;          // asked for
    int written = 0;           // settings stored
    int refused = 0;           // commands it does not know
    std::string last_command;  // understood or not
    std::string points_stored;  // each with what the probe was in: "mid 7.00 in 7.00, "

    void power_on() {
        out_.clear();
        in_.clear();
        temperature = 25;
        asleep = false;
        ready_at_ = g_now + 1000;
        next_reading_ = ready_at_ + 1000;
        emit("*RE", ready_at_);
    }

    void receive(uint8_t c) {
        if (!plugged_in || g_now < ready_at_) return;
        if (asleep) {
            asleep = false;
            emit("*WA");
            return;
        }
        if (c != '\r') {
            in_ += static_cast<char>(c);
            return;
        }
        const std::string s = in_ == sent ? received : in_;
        in_.clear();
        last_command = s;
        execute(s);
    }

    // The next byte it has sent up to this time
    bool transmitted(double until, uint32_t host_baud, uint8_t* c) {
        if (!plugged_in) return false;
        // what happens before the next byte that is already on its way
        const auto due = [&](double at) { return at <= until && (out_.empty() || at <= out_.front().at); };
        if (cut_at > 0 && due(cut_at)) {
            g_now = std::fmax(g_now, cut_at);
            cut_at = 0;
            power_on();
        }
        if (continuous && !asleep && due(next_reading_)) {
            emit(reading(), next_reading_);
            next_reading_ += 1000;
        }
        if (out_.empty() || out_.front().at > until) return false;
        const Byte b = out_.front();
        out_.pop_front();
        g_now = std::fmax(g_now, b.at);
        *c = b.baud == host_baud ? b.c : static_cast<uint8_t>(b.c * 7 | 0x80);
        return true;
    }
    void flush() {
        uint8_t c;
        while (transmitted(g_now, 0, &c)) {}
    }

    void emit(const std::string& text, double at = 0) {
        at = std::fmax(at, g_now + 5);
        if (!out_.empty()) at = std::fmax(at, out_.back().at);
        for (char c : text + '\r') out_.push_back({at += 10000.0 / baud, static_cast<uint8_t>(c), baud});
    }

private:
    struct Byte {
        double at;
        uint8_t c;
        uint32_t baud;
    };
    std::deque<Byte> out_;
    std::string in_;
    double ready_at_ = 0, next_reading_ = g_now + 1000;

    bool since(double version) const { return std::atof(firmware.c_str()) >= version; }

    // mV per pH of an ideal probe
    static double nernst(double celsius) { return 59.16 * (273.15 + celsius) / 298.15; }
    double signal() const {  // pH: mV of the probe
        const double d = probe.level() - 7;
        return probe.offset - d * nernst(probe.celsius) * (d < 0 ? probe.acid : probe.base) / 100;
    }
    double raw() const { return (probe.level() * probe.factor + probe.leak) * cal.k; }  // EC
    double shown() const {
        if (!probe.connected) return static_cast<double>(value);
        if (type != "EC") {
            const double d = (cal.offset - signal()) / nernst(static_cast<double>(temperature));
            return 7 + d / (d < 0 ? cal.acid : cal.base) * 100;
        }
        const double x = std::fmax(raw() - cal.dry, 0);
        const double us = x < cal.low_at ? x * cal.low / cal.low_at
                                         : cal.low + (x - cal.low_at) * (cal.high - cal.low) / (cal.high_at - cal.low_at);
        return us / (1 + 0.0191 * (static_cast<double>(temperature) - 25));
    }

    // "Cal,…" with a point
    bool calibrate(const std::string& arg) {
        const size_t comma = arg.find(',');
        const bool named = comma != std::string::npos;
        const std::string name = named ? arg.substr(0, comma) : arg == "dry" || arg == "clear" ? arg : "single";
        const double n = std::atof(arg.c_str() + (named ? comma + 1 : 0));
        if (name == "clear") {
            points = 0;
            cal = {.k = clear_forgets_k ? 1 : cal.k};
            points_stored += "clear, ";
            return true;
        }
        char note[48];
        std::snprintf(note, sizeof(note), "%s %.2f in %.2f, ", name.c_str(), n, probe.level());
        if (type != "EC") {
            // before firmware 2.13 it took every buffer for one of 25 °C
            const double slope = nernst(since(2.13) ? static_cast<double>(temperature) : 25), d = cal.offset - signal();
            if (name == "mid") {
                cal = {.offset = signal() + (n - 7) * slope};
                points = 1;
            } else if (name == "low" && points) {
                cal.acid = d / (n - 7) / slope * 100;
                if (points < 2) points = 2;
            } else if (name == "high" && points && (points > 1 || !high_needs_low)) {
                cal.base = d / (n - 7) / slope * 100;
                points = cal.acid != 100 ? 3 : 2;
            } else {
                return false;
            }
        } else {
            const double x = raw() - cal.dry;
            if (name == "dry") {
                cal.dry = raw();
            } else if (name == "single" && n > 0 && x > 0) {
                cal.low_at = cal.low = 0, cal.high_at = x, cal.high = n;
                points = 1;
            } else if (name == "low" && x > 0) {
                next_low_at_ = x, next_low_ = n;  // no change yet
            } else if (name == "high" && x > next_low_at_) {
                cal.low_at = next_low_at_, cal.low = next_low_, cal.high_at = x, cal.high = n;
                points = 2;
            } else {
                return false;
            }
        }
        points_stored += note;
        return true;
    }
    double next_low_at_ = 0, next_low_ = 0;

    // The calibration as strings of hex digits, at the end a checksum
    std::vector<std::string> exported() const {
        Calibration c = cal;
        c.points = points;
        uint8_t bytes[sizeof(c) + 1] = {};
        std::memcpy(bytes, &c, sizeof(c));
        for (size_t i = 0; i < sizeof(c); ++i) bytes[sizeof(c)] = static_cast<uint8_t>(bytes[sizeof(c)] * 31 + bytes[i]);
        std::vector<std::string> all(1);
        for (uint8_t b : bytes) {
            char hex[3];
            std::snprintf(hex, sizeof(hex), "%02X", b);
            if (all.back().size() == 12) all.emplace_back();
            all.back() += hex;
        }
        return all;
    }
    size_t next_string_ = 0;
    std::string imported_;

    void import(const std::string& s) {
        imported_ += s;
        size_t size = 0;
        for (const auto& e : exported()) size += e.size();
        if (imported_.size() < size) return done();
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i + 1 < imported_.size(); i += 2)
            bytes.push_back(static_cast<uint8_t>(std::strtol(imported_.substr(i, 2).c_str(), nullptr, 16)));
        imported_.clear();
        uint8_t sum = 0;
        for (size_t i = 0; i + 1 < bytes.size(); ++i) sum = static_cast<uint8_t>(sum * 31 + bytes[i]);
        if (bytes.size() == sizeof(cal) + 1 && sum == bytes.back()) {
            const double k = cal.k;
            std::memcpy(&cal, bytes.data(), sizeof(cal));
            if (export_without_k) cal.k = k;
            points = static_cast<int>(cal.points);
            done();
        } else {
            emit("*ER");
        }
        restart();
    }

    void restart() {
        temperature = 25;
        ready_at_ = g_now + 1000;
        next_reading_ = ready_at_ + 1000;
        emit("*RS", g_now + 200);
        emit("*RE", ready_at_);
    }

    std::string reading() const {
        char s[48];
        std::snprintf(s, sizeof(s), type == "EC" ? "%.0f" : "%.3f", shown());
        if (type != "EC") return s;
        std::string all = outputs.count("EC") ? s : "";
        const auto add = [&](const char* name, const char* format, double v) {
            if (!outputs.count(name)) return;
            std::snprintf(s, sizeof(s), format, v);
            all += (all.empty() ? "" : ",") + std::string(s);
        };
        add("TDS", "%.0f", shown() * 0.54);
        add("S", "%.2f", static_cast<double>(salinity));
        add("SG", "%.3f", 1.026);
        return all.empty() ? "no output" : all;
    }

    void done(const std::string& answer = "", double at = 0) {
        if (ok && old) emit("*OK");
        if (!answer.empty()) emit(answer, at);
        if (ok && !old) emit("*OK", at);
    }

    void execute(const std::string& s) {
        const size_t comma = s.find(',');
        const std::string name = s.substr(0, comma), arg = comma == std::string::npos ? "" : s.substr(comma + 1);
        const auto is = [&](const char* n) { return !strcasecmp(name.c_str(), n); };
        const bool query = arg == "?";
        const auto flag = [&](bool* setting) {
            if (query) return done("?" + name + (*setting ? ",1" : ",0"));
            *setting = arg != "0";
            ++written;
            done();
        };
        if (is("i") && arg.empty()) return done(old ? "?I,PH,1.0" : "?i," + type + "," + firmware);
        if (is("R") && arg.empty()) {
            ++readings;
            return done(reading(), g_now + (type == "EC" ? 600 : old ? 1000 : 800));
        }
        if (is("C")) return flag(&continuous);
        if (is(old ? "Response" : "*OK")) return flag(&ok);
        if (is("T")) {
            if (query) return done("?T," + std::to_string(temperature));
            temperature = std::strtof(arg.c_str(), nullptr);
            return done();
        }
        if (is("Cal")) {
            if (query) return done((type == "EC" ? "?CAL," : "?Cal,") + std::to_string(points));
            if (!calibrate(arg)) return emit("*ER");
            ++written;
            return done("", g_now + (type == "EC" ? 600 : 900));
        }
        if (is("Slope") && query && type != "EC") {
            char text[48];
            std::snprintf(text, sizeof(text), "?Slope,%.1f,%.1f", cal.acid, cal.base);
            if (since(2.13)) std::snprintf(text + std::strlen(text), 16, ", %.2f", cal.offset);
            return done(text);
        }
        if (is("K") && type == "EC") {
            char text[24];
            std::snprintf(text, sizeof(text), "?K,%.*f", cal.k < 1 ? 2 : 1, cal.k);
            if (query) return done(text);
            cal.k = std::atof(arg.c_str());
            ++written;
            return done();
        }
        if (is("Export") && since(2.10)) {
            auto all = exported();
            if (export_strings >= 0) all.resize(static_cast<size_t>(export_strings), "00");
            if (query) {
                size_t size = 0;
                for (const auto& e : all) size += e.size();
                return done((export_has_name ? "?Export," : "") + std::to_string(all.size()) + "," + std::to_string(size));
            }
            if (next_string_ < all.size()) return done(all[next_string_++]);
            next_string_ = 0;
            return emit("*DONE");
        }
        if (is("Import") && since(2.10)) return import_is_silent ? void() : import(arg);
        if (is(old ? "Serial" : "Baud") && !query) {
            done();
            baud = static_cast<uint32_t>(std::atoi(arg.c_str()));
            ++written;
            return restart();
        }
        if (is("O") && type == "EC") {
            if (query) {
                std::string list;
                for (const char* o : {"EC", "TDS", "S", "SG"})
                    if (outputs.count(o)) list += "," + std::string(o);
                return done("?O" + (list.empty() ? "," : list));
            }
            const size_t c2 = arg.find(',');
            if (arg.substr(c2 + 1) == "1") outputs.insert(arg.substr(0, c2));
            else outputs.erase(arg.substr(0, c2));
            ++written;
            return done();
        }
        ++refused;
        emit("*ER");
    }
};

inline Circuit g_ezo;
inline uint32_t g_baud = 9600;           // of the ESP32
inline int g_disturbed = 0;              // one byte of so many is received wrong, 0 = none
inline uint32_t g_random = 1;
inline int g_wrong_bit = -1;             // counted from here, this one is received wrong, -1 = none

// The task watchdog
inline bool g_watched = false;  // the task has asked for it
inline double g_alive = 0;      // when it was told the last time that the task is alive
inline double g_silence = 0;    // the longest time in between

}  // namespace ezosim

esp_err_t esp_task_wdt_add(TaskHandle_t) {
    ezosim::g_watched = true;
    return ESP_OK;
}
esp_err_t esp_task_wdt_reset() {
    ezosim::g_silence = std::fmax(ezosim::g_silence, ezosim::g_now - ezosim::g_alive);
    ezosim::g_alive = ezosim::g_now;
    return ESP_OK;
}

esp_err_t uart_set_baudrate(uart_port_t, uint32_t baud) {
    ezosim::g_baud = baud;
    return ESP_OK;
}
esp_err_t uart_flush_input(uart_port_t) {
    ezosim::g_ezo.flush();
    return ESP_OK;
}
int uart_write_bytes(uart_port_t, const void* src, size_t size) {
    using namespace ezosim;
    for (size_t i = 0; i < size; ++i) {
        const uint8_t c = static_cast<const uint8_t*>(src)[i];
        g_now += 10000.0 / g_baud;
        g_ezo.receive(g_ezo.baud == g_baud ? c : static_cast<uint8_t>(c * 5 | 0x80));
    }
    return static_cast<int>(size);
}
int uart_read_bytes(uart_port_t, void* buf, uint32_t length, uint32_t ticks) {
    using namespace ezosim;
    const double until = g_now + ticks;
    uint8_t c = 0;
    if (length != 1 || !g_ezo.transmitted(until, g_baud, &c)) {
        g_now = until;
        return 0;
    }
    g_random = g_random * 1103515245 + 12345;
    if (g_disturbed && (g_random >> 16) % static_cast<uint32_t>(g_disturbed) == 0)
        c ^= static_cast<uint8_t>(1u << (g_random >> 8 & 7));
    if (g_wrong_bit >= 0 && g_wrong_bit < 8) c ^= static_cast<uint8_t>(1u << g_wrong_bit);
    if (g_wrong_bit >= 0) g_wrong_bit = g_wrong_bit < 8 ? -1 : g_wrong_bit - 8;
    *static_cast<uint8_t*>(buf) = c;
    return 1;
}
