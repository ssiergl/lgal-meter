// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the EZO: its answers (meter/ezo_core.h) and the driver (components/meter_hal/src/
// ezo.cpp) against a simulated circuit (ezo_sim.h).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "ezo_sim.h"
#include "freertos/task.h"
#include "meter/ezo.h"

using namespace meter::ezo;
using ezosim::Circuit;
using ezosim::g_ezo;

bool g_log_verbose = false;
static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

TickType_t xTaskGetTickCount() { return static_cast<TickType_t>(static_cast<uint64_t>(ezosim::g_now)); }

static bool near(double a, double b, double tolerance = 0.0005) { return std::fabs(a - b) <= tolerance; }

// --- answers -----------------------------------------------------------------
static std::string lines(const char* text, size_t n) {
    LineReader r;
    std::string all;
    for (size_t i = 0; i < n; ++i)
        if (const char* line = r.feed(static_cast<uint8_t>(text[i]))) all += std::string(line) + "|";
    return all;
}
template <size_t N>
static std::string lines(const char (&text)[N]) { return lines(text, N - 1); }

static void test_lines() {
    std::printf("EZO: lines\n");
    CHECK(lines("9.560\r*OK\r") == "9.560|*OK|");
    CHECK(lines("9.5") == "");
    CHECK(lines("\r\r7\r") == "7|");
    CHECK(lines("9\xff" "56\r*OK\r") == "*OK|");  // disturbed: only that line is lost
    CHECK(lines("9\0" "56\r*OK\r") == "*OK|");
    const std::string longest(kMaxLine, 'x');
    CHECK(lines((longest + "\r").c_str(), kMaxLine + 1) == longest + "|");
    CHECK(lines((longest + "x\r1\r").c_str(), kMaxLine + 4) == "1|");
}

static void test_answers() {
    std::printf("EZO: answers\n");
    CHECK(classify("*OK") == Line::Ok && classify("*ok") == Line::Ok);
    CHECK(classify("*ER") == Line::Error);
    CHECK(classify("*RE") == Line::Started && classify("*RS") == Line::Started);
    CHECK(classify("*DONE") == Line::Done);
    CHECK(classify("*UV") == Line::Code && classify("*OKAY") == Line::Code);
    CHECK(classify("?Cal,2") == Line::Answer);
    CHECK(classify("9.560") == Line::Data);

    CHECK(!std::strcmp(values("?Cal,2", "Cal"), "2") && !std::strcmp(values("?CAL,2", "Cal"), "2"));
    CHECK(!std::strcmp(values("?,O,EC,TDS,S,SG", "O"), "EC,TDS,S,SG"));
    CHECK(!values("?Cal,2", "C") && !values("?C,1", "Cal") && !values("Cal,2", "Cal") && !values("?Cal", "Cal"));

    float v[3] = {};
    CHECK(numbers("7.123", v, 1) && near(v[0], 7.123));
    CHECK(numbers("-1.22", v, 1) && near(v[0], -1.22));
    CHECK(numbers("53000,35.01", v, 2) && near(v[0], 53000) && near(v[1], 35.01));
    CHECK(numbers("99.7,100.3, -0.89", v, 3) && near(v[2], -0.89));  // with the space of the data sheet
    for (const char* s : {"", "x", "nan", "inf", "0x10", "1e3", "7.", ".5", "7.1x", "7.1,", "7.1,8", "+7", "- 7", "7 ", "no output"})
        CHECK(!numbers(s, v, 1));
    CHECK(!numbers("7.1", v, 2) && !numbers("7.1;8", v, 2) && !numbers("7.1,", v, 2));

    CHECK(listed("EC,TDS,S,SG", "S") && listed("EC,TDS,S,SG", "ec") && listed("EC,TDS,S,SG", "SG"));
    CHECK(!listed("EC,TDS,SG", "S") && !listed("", "S") && !listed("ECX", "EC") && !listed("EC,", "S"));
    CHECK(!listed(",", "S") && !listed(",,EC", "S") && listed(",,EC", "EC"));

    Info i;
    CHECK(parse_info("pH,2.16", &i) && i.kind == Kind::Ph && !std::strcmp(i.firmware, "2.16"));
    CHECK(parse_info("PH,1.0", &i) && i.kind == Kind::Ph);
    CHECK(parse_info("EC,2.10", &i) && i.kind == Kind::Ec);
    CHECK(parse_info("ORP,2.10", &i) && i.kind == Kind::Other);
    CHECK(parse_info("p,2.10", &i) && i.kind == Kind::Other);
    for (const char* s : {"", "pH", "pH,", ",2.10", "pH,12345678"}) CHECK(!parse_info(s, &i));
}

static void test_calibration_texts() {
    std::printf("EZO: texts for calibrating\n");
    const auto command = [](Kind k, Point p, float v) { return std::string(calibrate_command(k, p, v).text); };
    CHECK(command(Kind::Ph, Point::Mid, 7) == "Cal,mid,7.00");
    CHECK(command(Kind::Ph, Point::Low, 4) == "Cal,low,4.00");
    CHECK(command(Kind::Ph, Point::High, 10.06f) == "Cal,high,10.06");
    CHECK(command(Kind::Ec, Point::Dry, 5) == "Cal,dry");
    CHECK(command(Kind::Ec, Point::Single, 53000) == "Cal,53000");
    CHECK(command(Kind::Ec, Point::Low, 84) == "Cal,low,84.00" && command(Kind::Ec, Point::Low, 798.24f) == "Cal,low,798.2");
    CHECK(command(Kind::Ec, Point::High, 150000) == "Cal,high,150000");
    CHECK(command(Kind::Ec, Point::High, 1e30f).size() == sizeof(Command::text) - 1);  // cut, not beyond its end

    Slope s;
    CHECK(parse_slope("99.7,100.3, -0.89", &s) && near(s.acid, 99.7, 1e-4) && near(s.base, 100.3, 1e-4));
    CHECK(near(s.offset, -0.89) && s.has_offset);
    CHECK(parse_slope("99.7,100.3", &s) && near(s.base, 100.3, 1e-4) && near(s.offset, 0) && !s.has_offset);
    for (const char* bad : {"", "99.7", "99.7,", "99.7,100.3,", "99.7,100.3,x", "99.7,100.3,-0.89,1"}) CHECK(!parse_slope(bad, &s));

    Backup b;
    CHECK(b.add("596F75206172") && b.add("59 6f 75 20 61 72") && b.count == 2);
    CHECK(!std::strcmp(b.string[0], "596F75206172") && !std::strcmp(b.string[1], "59 6f 75 20 61 72"));
    CHECK(!b.add("") && !b.add("596G") && !b.add("*DONE") && !b.add("7.123") && b.count == 2);
    CHECK(b.add(std::string(Backup::kLength, 'A').c_str()) && !b.add(std::string(Backup::kLength + 1, 'A').c_str()));
    while (b.count < Backup::kStrings) CHECK(b.add("00"));
    CHECK(!b.add("00") && b.count == Backup::kStrings);
    Backup other = b;
    CHECK(other == b);
    std::strcpy(other.string[Backup::kStrings - 1], "01");
    CHECK(!(other == b));
    other = b;
    --other.count;
    CHECK(!(other == b));
}

// --- driver ------------------------------------------------------------------
static void test_new_ph() {
    std::printf("EZO: new pH circuit\n");
    Info i;
    CHECK(connect(&i) == ESP_ERR_INVALID_STATE);  // before init()
    CHECK(init(UART_NUM_1, GPIO_NUM_4, GPIO_NUM_5) == ESP_OK);

    g_ezo = Circuit{};
    g_ezo.value = 8.213f;
    ezosim::g_now = 1990;  // in the middle of a reading that nobody asked for
    CHECK(connect(&i) == ESP_OK && i.kind == Kind::Ph && !std::strcmp(i.firmware, "2.17"));
    CHECK(!g_ezo.continuous && g_ezo.written == 1 && ezosim::g_now < 3000);
    int points = -1;
    CHECK(calibration(&points) == ESP_OK && points == 0);
    g_ezo.points = 3;
    CHECK(calibration(&points) == ESP_OK && points == 3);

    Reading r;
    const double start = ezosim::g_now;
    CHECK(read(24.567f, &r) == ESP_OK && near(r.value, 8.213) && near(g_ezo.temperature, 24.57));
    CHECK(ezosim::g_now - start < 1000);
    CHECK(read(-1.5f, &r) == ESP_OK && near(g_ezo.temperature, -1.5));

    // nothing left to change the next time: its memory is only written when needed
    CHECK(connect(&i) == ESP_OK && g_ezo.written == 1);
}

static void test_old_circuit() {
    std::printf("EZO: circuit with the first firmware\n");
    g_ezo = Circuit{};
    g_ezo.old = true;
    g_ezo.baud = 38400;
    g_ezo.value = 6.5f;
    Info i;
    CHECK(connect(&i) == ESP_OK && i.kind == Kind::Ph && !std::strcmp(i.firmware, "1.0"));
    CHECK(g_ezo.baud == 9600 && ezosim::g_baud == 9600 && !g_ezo.continuous);
    Reading r;
    CHECK(read(20, &r) == ESP_OK && near(r.value, 6.5));
}

static void test_other_rate() {
    std::printf("EZO: new circuit at 38400 baud, *OK switched off\n");
    g_ezo = Circuit{};
    g_ezo.baud = 38400;
    g_ezo.ok = false;
    Info i;
    // without *OK the change of the rate cannot be confirmed, the next attempt finds it
    if (connect(&i) != ESP_OK) CHECK(connect(&i) == ESP_OK);
    CHECK(g_ezo.baud == 9600 && g_ezo.ok && !g_ezo.continuous);
    Reading r;
    CHECK(read(20, &r) == ESP_OK && near(r.value, 7.5));
}

static void test_ec() {
    std::printf("EZO: EC circuit\n");
    for (const auto& outputs : {std::set<std::string>{"EC"}, {"EC", "TDS", "S", "SG"}, {"TDS"}, {}, {"EC", "S"}}) {
        g_ezo = Circuit{};
        g_ezo.type = "EC";
        g_ezo.firmware = "2.13";
        g_ezo.outputs = outputs;
        g_ezo.value = 53060;
        g_ezo.salinity = 35.02f;
        Info i;
        CHECK(connect(&i) == ESP_OK && i.kind == Kind::Ec);
        CHECK((g_ezo.outputs == std::set<std::string>{"EC", "S"}));
        Reading r;
        CHECK(read(25, &r) == ESP_OK && near(r.value, 53060) && near(r.salinity, 35.02));
    }
    CHECK(g_ezo.written == 1);  // the last one only had to stop its readings
    g_ezo.outputs = {"EC"};     // somebody else changed it
    Reading r;
    CHECK(read(25, &r) == ESP_ERR_INVALID_RESPONSE);
}

static void test_faults() {
    std::printf("EZO: faults\n");
    Info i;
    Reading r;
    g_ezo = Circuit{};
    g_ezo.plugged_in = false;
    double start = ezosim::g_now;
    CHECK(connect(&i) == ESP_ERR_TIMEOUT && ezosim::g_now - start <= 3100);
    CHECK(read(25, &r) == ESP_ERR_TIMEOUT);

    // plugged in or switched on while it is being looked for
    g_ezo.plugged_in = true;
    g_ezo.power_on();
    CHECK(connect(&i) == ESP_OK && i.kind == Kind::Ph);

    g_ezo.asleep = true;
    CHECK(connect(&i) == ESP_OK);

    // its supply fails during a reading: that one is lost
    g_ezo.cut_at = ezosim::g_now + 300;
    start = ezosim::g_now;
    CHECK(read(18, &r) == ESP_ERR_INVALID_STATE && ezosim::g_now - start < 1400);
    CHECK(read(18, &r) == ESP_OK && near(g_ezo.temperature, 18));
    // the same between two readings: its temperature is set again each time
    g_ezo.power_on();
    ezosim::g_now += 1500;
    CHECK(read(18, &r) == ESP_OK && near(g_ezo.temperature, 18));

    g_ezo = Circuit{};
    g_ezo.type = "ORP";
    CHECK(connect(&i) == ESP_OK && i.kind == Kind::Other);
}

// --- calibrating -------------------------------------------------------------
static double shown(float celsius) {
    Reading r;
    CHECK(read(celsius, &r) == ESP_OK);
    return static_cast<double>(r.value);
}
static double in(double solution, double celsius, float told) {
    g_ezo.probe.dip(solution, celsius);
    ezosim::g_now += 60e3;
    return shown(told);
}

static void test_calibrate_ph() {
    std::printf("EZO: calibrating pH\n");
    Info i;
    Slope s;
    int points = 0;
    g_ezo = Circuit{};
    g_ezo.probe.connected = true;
    CHECK(connect(&i) == ESP_OK);
    CHECK(slope(&s) == ESP_OK && near(s.acid, 100) && near(s.base, 100) && near(s.offset, 0) && s.has_offset);
    CHECK(std::fabs(in(7, 25, 25) - 7) > 0.1 && std::fabs(in(10, 25, 25) - 10) > 0.05);

    // buffers at room temperature, their value is that for this temperature
    in(7.02, 20, 20);
    CHECK(calibrate(Point::Mid, 7.02f) == ESP_OK && calibration(&points) == ESP_OK && points == 1);
    CHECK(near(shown(20), 7.02, 0.002));
    in(4, 20, 20);
    CHECK(calibrate(Point::Low, 4) == ESP_OK && calibration(&points) == ESP_OK && points == 2);
    in(10.06, 20, 20);
    CHECK(calibrate(Point::High, 10.06f) == ESP_OK && calibration(&points) == ESP_OK && points == 3);
    CHECK(slope(&s) == ESP_OK && near(s.acid, 91.3, 0.2) && near(s.base, 92.1, 0.2) && near(s.offset, -9.4, 0.2));
    CHECK(near(in(8.2, 25.5, 25.5f), 8.2, 0.002) && near(in(5.5, 18, 18), 5.5, 0.002));

    // the first point deletes the others
    in(7, 25, 25);
    CHECK(calibrate(Point::Mid, 7) == ESP_OK && slope(&s) == ESP_OK && near(s.acid, 100) && near(s.base, 100));
    // sea water: only the side above pH 7 counts
    in(10, 25, 25);
    CHECK(calibrate(Point::High, 10) == ESP_OK && slope(&s) == ESP_OK && near(s.acid, 100) && near(s.base, 92.1, 0.1));
    CHECK(near(in(8.2, 25, 25), 8.2, 0.002));

    CHECK(clear_calibration() == ESP_OK && calibration(&points) == ESP_OK && points == 0);
    CHECK(calibrate(Point::High, 10) == ESP_ERR_NOT_SUPPORTED);
    g_ezo.high_needs_low = true;
    in(7, 25, 25);
    CHECK(calibrate(Point::Mid, 7) == ESP_OK);
    in(10, 25, 25);
    CHECK(calibrate(Point::High, 10) == ESP_ERR_NOT_SUPPORTED);
    in(4, 25, 25);
    CHECK(calibrate(Point::Low, 4) == ESP_OK);

    g_ezo = Circuit{};
    g_ezo.firmware = "2.09";
    g_ezo.probe.connected = true;
    CHECK(connect(&i) == ESP_OK && slope(&s) == ESP_OK && !s.has_offset);
}

static void test_calibrate_ec() {
    std::printf("EZO: calibrating conductivity\n");
    Info i;
    int points = 0;
    float k = 0;
    g_ezo = Circuit{};
    g_ezo.type = "EC";
    g_ezo.probe.connected = true;
    CHECK(connect(&i) == ESP_OK && cell_constant(&k) == ESP_OK && near(k, 1));
    CHECK(set_cell_constant(0.1f) == ESP_OK && cell_constant(&k) == ESP_OK && near(k, 0.1));
    CHECK(set_cell_constant(10) == ESP_OK && cell_constant(&k) == ESP_OK && near(k, 10));
    CHECK(set_cell_constant(1) == ESP_OK);

    // one point: 53 mS/cm at 25 °C are 49.9 at 22 °C, and the EZO is told 25 °C
    CHECK(near(in(0, 22, 25), 3) && calibrate(Point::Dry, 0) == ESP_OK && near(shown(25), 0));
    CHECK(in(49900, 22, 25) > 55000);
    CHECK(calibrate(Point::Single, 49900) == ESP_OK && calibration(&points) == ESP_OK && points == 1);
    CHECK(near(shown(25), 49900, 1) && near(in(53000, 25, 25), 53000, 1));

    CHECK(clear_calibration() == ESP_OK && calibration(&points) == ESP_OK && points == 0);
    in(0, 25, 25);
    CHECK(calibrate(Point::Dry, 0) == ESP_OK);
    const double before = in(12880, 25, 25);
    CHECK(calibrate(Point::Low, 12880) == ESP_OK && near(shown(25), before));  // nothing changes yet
    in(80000, 25, 25);
    CHECK(calibrate(Point::High, 80000) == ESP_OK && calibration(&points) == ESP_OK && points == 2);
    CHECK(near(shown(25), 80000, 1) && near(in(53000, 25, 25), 53000, 5) && near(in(12880, 25, 25), 12880, 1));
}

static void test_backup() {
    std::printf("EZO: calibration out of it and in again\n");
    Info i;
    Slope s;
    int points = 0;
    for (bool name : {false, true}) {
        g_ezo = Circuit{};
        g_ezo.probe.connected = true;
        g_ezo.export_has_name = name;
        CHECK(connect(&i) == ESP_OK);
        in(7, 25, 25);
        CHECK(calibrate(Point::Mid, 7) == ESP_OK);
        in(10, 25, 25);
        CHECK(calibrate(Point::High, 10) == ESP_OK);
        static Backup b;
        CHECK(back_up(&b) == ESP_OK && b.count > 5);
        const Backup good = b;
        CHECK(back_up(&b) == ESP_OK && !std::memcmp(&b, &good, sizeof(b)));  // once more, from the beginning

        // half of a new calibration, in the wrong solution
        in(4, 25, 25);
        CHECK(calibrate(Point::Mid, 7) == ESP_OK && near(shown(25), 7, 0.002));
        double start = ezosim::g_now;
        CHECK(restore(good) == ESP_OK && ezosim::g_now - start < 2500);
        CHECK(near(g_ezo.temperature, 25) && near(shown(20), in(4, 25, 20)));  // it is ready at once
        CHECK(calibration(&points) == ESP_OK && points == 2 && slope(&s) == ESP_OK && near(s.base, 92.1, 0.1));
        CHECK(near(in(8.2, 25, 25), 8.2, 0.002));

        // a digit is wrong: it refuses all of them, keeps what it has and restarts
        in(7, 25, 25);
        CHECK(calibrate(Point::Mid, 7) == ESP_OK);
        b = good;
        b.string[3][5] = b.string[3][5] == '0' ? '1' : '0';
        CHECK(restore(b) == ESP_ERR_NOT_SUPPORTED && calibration(&points) == ESP_OK && points == 1);
        CHECK(restore(good) == ESP_OK && calibration(&points) == ESP_OK && points == 2);
        CHECK(restore({}) == ESP_ERR_INVALID_ARG);

        // somebody has read only some of the strings before
        for (int n = 0; n < 4; ++n) {
            for (const char c : {'E', 'x', 'p', 'o', 'r', 't', '\r'}) uart_write_bytes(UART_NUM_1, &c, 1);
            ezosim::g_now += 300;
        }
        CHECK(back_up(&b) == ESP_OK && !std::memcmp(&b, &good, sizeof(b)));

        g_ezo.plugged_in = false;
        start = ezosim::g_now;
        CHECK(back_up(&b) == ESP_ERR_TIMEOUT && ezosim::g_now - start < 2000);
        start = ezosim::g_now;
        CHECK(restore(good) == ESP_ERR_TIMEOUT && ezosim::g_now - start < 7000);
    }

    g_ezo = Circuit{};
    g_ezo.firmware = "1.98";
    Backup none;
    CHECK(connect(&i) == ESP_OK && back_up(&none) == ESP_ERR_NOT_SUPPORTED);
    for (int strings : {0, static_cast<int>(Backup::kStrings) + 5, 80}) {  // none, or more than fit
        g_ezo = Circuit{};
        g_ezo.export_strings = strings;
        CHECK(connect(&i) == ESP_OK && back_up(&none) == ESP_ERR_INVALID_RESPONSE);
    }
}

// Disturbed bytes cost a reading now and then, but the driver always finds its way back
static void test_disturbed() {
    std::printf("EZO: disturbed line\n");
    g_ezo = Circuit{};
    g_ezo.value = 8.213f;
    ezosim::g_disturbed = 40;
    Info i;
    Reading r;
    int good = 0, wrong = 0, failed = 0;
    for (int k = 0; k < 1000; ++k) {
        if (read(25, &r) != ESP_OK) {
            ++failed;
            connect(&i);
        } else if (near(r.value, 8.213)) {
            ++good;
        } else {
            ++wrong;  // there is no checksum: the averaging has to deal with single wrong digits
        }
    }
    CHECK(good > 600 && wrong < 100 && good + wrong + failed == 1000);
    ezosim::g_disturbed = 0;
    CHECK(connect(&i) == ESP_OK && read(25, &r) == ESP_OK && near(r.value, 8.213));

    // a string that is lost or has a wrong digit is asked for again
    Backup whole, b;
    CHECK(back_up(&whole) == ESP_OK);
    ezosim::g_disturbed = 1500;
    int same = 0, different = 0;
    for (int k = 0; k < 300; ++k) {
        if (back_up(&b) != ESP_OK) continue;
        if (b == whole) ++same;
        else ++different;
    }
    CHECK(same > 290 && different == 0);
    ezosim::g_disturbed = 0;
}

// Answers that stay in use are right, whichever bit of them is received wrong
static void test_wrong_bit() {
    std::printf("EZO: one wrong bit\n");
    Info i;
    int points = 0;
    for (int bit = 0; bit < 8 * 50; ++bit) {
        g_ezo = Circuit{};
        g_ezo.continuous = false;
        g_ezo.points = 2;
        ezosim::g_wrong_bit = bit;
        CHECK(connect(&i) == ESP_OK && i.kind == Kind::Ph && !std::strcmp(i.firmware, "2.17") && g_ezo.written <= 1);
        ezosim::g_wrong_bit = bit;
        CHECK(calibration(&points) == ESP_OK && points == 2);
        Slope s;
        g_ezo.cal = {.offset = -9.41, .acid = 91.3, .base = 92.1, .k = 0.1};
        ezosim::g_wrong_bit = bit;
        CHECK(slope(&s) == ESP_OK && near(s.acid, 91.3) && near(s.base, 92.1) && near(s.offset, -9.41) && s.has_offset);
        float k = 0;
        g_ezo.type = "EC";
        ezosim::g_wrong_bit = bit;
        CHECK(cell_constant(&k) == ESP_OK && near(k, 0.1));
    }
    ezosim::g_wrong_bit = -1;
}

// The tick counter starts again at 0 every 49.7 days: an answer that is on its way then still arrives
static void test_tick_overflow() {
    std::printf("EZO: tick counter starts again\n");
    Info i;
    Reading r;
    for (int before = 100; before <= 2000; before += 100) {
        g_ezo = Circuit{};
        g_ezo.continuous = false;
        ezosim::g_now = 0x1p32 - before;
        CHECK(read(25, &r) == ESP_OK && near(r.value, 7.5));
        ezosim::g_now = 0x1p32 - before;
        CHECK(connect(&i) == ESP_OK);
    }
}

int main() {
    test_lines();
    test_answers();
    test_calibration_texts();
    test_new_ph();
    test_old_circuit();
    test_other_rate();
    test_ec();
    test_faults();
    test_calibrate_ph();
    test_calibrate_ec();
    test_backup();
    test_disturbed();
    test_wrong_bit();
    test_tick_overflow();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
