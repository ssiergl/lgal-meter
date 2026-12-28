// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Simulated EZO circuit on the UART, after the data sheets of the EZO pH (V 6.2, and that of the
// first firmware) and the EZO EC (V 5.4). It has its own baud rate: with the wrong one both sides
// only hear noise. Its functions stand in for the UART driver: to be included by one source file of
// a test program.

#include <strings.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <set>
#include <string>

#include "driver/uart.h"

namespace ezosim {

inline double g_now = 0;  // ms

struct Circuit {
    std::string type = "pH", firmware = "2.17";
    bool plugged_in = true;
    // settings it keeps, as delivered
    uint32_t baud = 9600;
    bool continuous = true, ok = true;
    std::set<std::string> outputs = {"EC"};
    int points = 0;
    // the first firmware: other names for two commands, *OK before the answer
    bool old = false;

    float value = 7.5f, salinity = 35;
    float temperature = 25;  // forgotten when it restarts
    bool asleep = false;
    double cut_at = 0;         // its supply fails for a moment at this time, 0 = not
    int readings = 0;          // asked for
    int written = 0;           // settings stored
    std::string last_command;  // understood or not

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
        const std::string s = in_;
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
    double ready_at_ = 0, next_reading_ = 1000;

    std::string reading() const {
        char s[48];
        std::snprintf(s, sizeof(s), type == "EC" ? "%.0f" : "%.3f", static_cast<double>(value));
        if (type != "EC") return s;
        std::string all = outputs.count("EC") ? s : "";
        const auto add = [&](const char* name, const char* format, double v) {
            if (!outputs.count(name)) return;
            std::snprintf(s, sizeof(s), format, v);
            all += (all.empty() ? "" : ",") + std::string(s);
        };
        add("TDS", "%.0f", static_cast<double>(value) * 0.54);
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
        if (is("Cal") && query) return done((type == "EC" ? "?CAL," : "?Cal,") + std::to_string(points));
        if (is(old ? "Serial" : "Baud") && !query) {
            done();
            baud = static_cast<uint32_t>(std::atoi(arg.c_str()));
            ++written;
            temperature = 25;
            ready_at_ = g_now + 1000;
            next_reading_ = ready_at_ + 1000;
            emit("*RS", g_now + 200);
            return emit("*RE", ready_at_);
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
        emit("*ER");
    }
};

inline Circuit g_ezo;
inline uint32_t g_baud = 9600;           // of the ESP32
inline int g_disturbed = 0;              // one byte of so many is received wrong, 0 = none
inline uint32_t g_random = 1;
inline int g_wrong_bit = -1;             // counted from here, this one is received wrong, -1 = none

}  // namespace ezosim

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
