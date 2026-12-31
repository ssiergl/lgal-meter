// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The display of the meter on a computer, with the pictures of the firmware (components/meter_display).
// tools/mock/display.py starts it and writes one line of JSON for every moment:
//
//   {"ms": 1200, "language": "de", "left": false, "right": true, "light": {...}, "model": {...}}
//
// light: the settings as in /api/v1/system/display. The answer is one line of JSON as well, with what the user
// wants, how bright the display is and all texts with their place (left, top, width, height). After it comes the
// picture if it has changed:
//
//   {"command": {"action": "start", "points": ["mid", "high"]}, "percent": 25, "texts": [["All OK", 42, 11, 58, 25]],
//    "bytes": 461120}

#include <cstdio>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "computer.h"
#include "lgal/display/language.h"
#include "lgal/display/light.h"
#include "lgal/json.h"
#include "lgal/json_reader.h"
#include "meter/display/screens.h"

namespace {

using lgal::JsonValue;
using namespace meter::display;

float number(const JsonValue& v) {
    int64_t n;
    return v.get_decimal(1000, &n) ? static_cast<float>(n) / 1000 : NAN;
}

int whole(const JsonValue& v, int none = 0) {
    int64_t n;
    return v.get(&n) ? static_cast<int>(n) : none;
}

bool flag(const JsonValue& v) {
    bool b = false;
    return v.get(&b) && b;
}

std::string word(const JsonValue& v) {
    char out[64] = "";
    return v.get(out, sizeof(out)) ? out : "";
}

template <size_t N>
int one_of(const JsonValue& v, const char* const (&names)[N]) {
    for (size_t i = 0; i < N; ++i) {
        if (v.equals(names[i])) return static_cast<int>(i);
    }
    return 0;
}

Reading reading(const JsonValue& v) { return {number(v["value"]), number(v["low"]), number(v["high"]), flag(v["beyond"])}; }

Curve curve(const JsonValue& v) {
    Curve c;
    for (int i = 0; i < Curve::kPoints && i < v.size(); ++i) {
        c.points[i] = {number(v[i][0]), number(v[i][1]), number(v[i][2])};
    }
    return c;
}

Date date(const JsonValue& v) { return {whole(v[0]), whole(v[1]), whole(v[2])}; }

Model model(const JsonValue& v) {
    Model m;
    const JsonValue d = v["device"], c = v["cal"];
    constexpr const char* kNet[] = {"none", "lan", "wifi"};
    constexpr const char* kKind[] = {"unknown", "ph", "ec", "temp"};
    constexpr const char* kProbe[] = {"off", "starting", "calibrating", "ok", "uncalibrated", "fault"};
    constexpr const char* kCondition[] = {"unknown", "good", "aging", "worn", "doubtful"};
    constexpr const char* kState[] = {"idle", "preparing", "waiting", "storing", "done", "restoring", "clearing"};
    m.device = {word(d["model"]), word(d["name"]), word(d["firmware"]), static_cast<lgal::display::Device::Net>(one_of(d["net"], kNet)),
                word(d["address"]), flag(d["setup"]), word(d["setup_name"]), word(d["setup_address"]), flag(d["configured"]),
                whole(d["minute"], -1), whole(d["update"], -1)};
    m.kind = static_cast<Model::Kind>(one_of(v["kind"], kKind));
    m.fresh = flag(v["fresh"]);
    m.probe = static_cast<Model::Probe>(one_of(v["probe"], kProbe));
    m.ph = reading(v["ph"]), m.salinity = reading(v["salinity"]), m.conductivity = reading(v["conductivity"]);
    m.celsius = reading(v["celsius"]), m.has_sensor = flag(v["has_sensor"]);
    m.probe_curve = curve(v["probe_curve"]), m.salinity_curve = curve(v["salinity_curve"]), m.celsius_curve = curve(v["celsius_curve"]);
    for (int i = 0; i < v["conditions"].size(); ++i) m.conditions.push_back(word(v["conditions"][i]));
    m.alarms = whole(v["alarms"]);
    m.condition = static_cast<Model::Condition>(one_of(v["condition"], kCondition));
    m.slope_acid = number(v["slope_acid"]), m.slope_base = number(v["slope_base"]), m.offset_mv = number(v["offset_mv"]);
    m.k = number(v["k"]), m.calibrated = date(v["calibrated"]), m.next = date(v["next"]), m.due = flag(v["due"]);
    m.cal.state = static_cast<Calibrating::State>(one_of(c["state"], kState));
    m.cal.step = whole(c["step"]), m.cal.steps = whole(c["steps"]), m.cal.dry = flag(c["dry"]);
    m.cal.solution = number(c["solution"]), m.cal.reading = number(c["reading"]), m.cal.celsius = number(c["celsius"]);
    m.cal.steady = whole(c["steady"]), m.cal.fits = flag(c["fits"]), m.cal.refused = flag(c["refused"]), m.cal.can_restore = flag(c["can_restore"]);
    return m;
}

lgal::display::Brightness brightness(const JsonValue& v) {
    lgal::display::Brightness b;
    const JsonValue night = v["night"];
    const auto minute = [&](const char* key) {
        const std::string s = word(night[key]);
        return static_cast<uint16_t>(s.size() == 5 ? std::stoi(s.substr(0, 2)) * 60 + std::stoi(s.substr(3)) : 0);
    };
    if (!v.valid()) return b;
    b.normal = static_cast<uint8_t>(whole(v["brightness"]));
    b.night = {flag(night["enabled"]), minute("start"), minute("end"), static_cast<uint8_t>(whole(night["brightness"]))};
    return b;
}

// What can be seen, a text with the place it really takes. LVGL puts "..." at the end of one that is too long
void add_texts(lv_obj_t* obj, lgal::Json& j) {
    if (lv_obj_is_hidden(obj)) return;
    if (const char* text = lv_obj_check_type(obj, &lv_label_class) ? lv_label_get_text(obj) : ""; *text) {
        lv_area_t at;
        lv_obj_get_coords(obj, &at);
        lv_point_t size;
        lv_text_get_size(&size, text, lv_obj_get_style_text_font(obj, LV_PART_MAIN), 0, lv_obj_get_style_text_line_space(obj, LV_PART_MAIN),
                         lv_area_get_width(&at), LV_TEXT_FLAG_NONE);
        const lv_text_align_t align = lv_obj_get_style_text_align(obj, LV_PART_MAIN);
        const int32_t room = lv_area_get_width(&at) - size.x;
        const int32_t left = align == LV_TEXT_ALIGN_RIGHT ? room : align == LV_TEXT_ALIGN_CENTER ? room / 2 : 0;
        j.arr().v(text).v(static_cast<int>(at.x1 + left)).v(static_cast<int>(at.y1)).v(static_cast<int>(size.x)).v(static_cast<int>(size.y)).end();
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) add_texts(lv_obj_get_child(obj, static_cast<int32_t>(i)), j);
}

void add_command(const Command& c, lgal::Json& j) {
    using What = Command::What;
    if (c.what == What::None) {
        j.null("command");
        return;
    }
    constexpr const char* kActions[] = {"", "start", "store", "cancel", "finish", "setup"};
    j.obj("command").kv("action", kActions[static_cast<int>(c.what)]);
    if (c.what == What::Start) {
        j.arr("points");
        for (const auto& [there, name] : {std::pair{c.dry, "dry"}, {c.single, "single"}, {c.mid, "mid"}, {c.low, "low"}, {c.high, "high"}}) {
            if (there) j.v(name);
        }
        j.end();
    }
    j.end();
}

}  // namespace

int main() {
    lgal::display::Computer computer;
    lgal::display::Keys keys;
    Screens screens(computer.screen());
    Model now;
    int percent = 0;
    std::vector<lgal::JsonToken> tokens(4000);
    std::string line;
    bool first = true;
    while (std::getline(std::cin, line)) {
        lgal::JsonReader doc;
        if (!doc.parse(line.data(), line.size(), tokens.data(), static_cast<int>(tokens.size()))) {
            std::fprintf(stderr, "%s at %zu\n", doc.error(), doc.error_pos());
            return 1;
        }
        const JsonValue root = doc.root();
        const auto ms = static_cast<uint32_t>(whole(root["ms"]));
        if (root["model"].valid()) now = model(root["model"]);
        lgal::display::set_language(word(root["language"]).c_str());
        keys.update(flag(root["left"]), flag(root["right"]), ms);
        if (percent == 0) keys.ignore();  // as in display.cpp
        screens.update(now, keys, ms);
        const bool changed = computer.run(ms) || first;
        first = false;
        percent = lgal::display::percent(brightness(root["light"]), {keys.idle_ms(ms), screens.alarm(), screens.busy(), now.device.minute});
        const std::vector<uint8_t> picture = changed ? computer.picture() : std::vector<uint8_t>{};
        lgal::Json j;
        add_command(screens.command(), j.obj());
        j.kv("percent", percent).arr("texts");
        add_texts(computer.screen(), j);
        j.end().kv("bytes", static_cast<unsigned long>(picture.size())).end();
        std::printf("%s\n", j.c_str());
        std::fwrite(picture.data(), 1, picture.size(), stdout);
        std::fflush(stdout);
    }
    return 0;
}
