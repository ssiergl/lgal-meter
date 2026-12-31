// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/display/curve.h"

#include <algorithm>
#include <cstring>

#include "lgal/display/language.h"
#include "lgal/display/pictures.h"

namespace meter::display {

namespace ui = lgal::display;

namespace {

constexpr int kQuarter = 6 * 60;  // minutes between two lines of the grid

void line(lv_layer_t* layer, int x1, int y1, int x2, int y2, uint32_t colour, int width, int dash = 0) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = lv_color_hex(colour);
    d.width = width;
    d.dash_width = d.dash_gap = dash;
    d.round_start = d.round_end = width > 1 && !dash;
    d.p1.x = x1, d.p1.y = y1, d.p2.x = x2, d.p2.y = y2;
    lv_draw_line(layer, &d);
}

}  // namespace

Chart::Chart(lv_obj_t* parent, int x, int y, int w, uint32_t colour) : width_(w - kScale), colour_(colour) {
    plot_ = ui::box(parent, x, y, width_, kPlot, ui::kBack);
    lv_obj_add_event_cb(plot_, draw, LV_EVENT_DRAW_MAIN_END, this);
    highest_ = ui::label(parent, 0, y - 4, ui::Font::Small, ui::kMuted);
    lowest_ = ui::label(parent, 0, y + kPlot - 16, ui::Font::Small, ui::kMuted);
    for (lv_obj_t* l : {highest_, lowest_}) ui::place(l, x + width_, kScale, LV_TEXT_ALIGN_RIGHT);
    for (lv_obj_t*& t : times_) {
        t = ui::label(parent, 0, y + kPlot + 4, ui::Font::Small, ui::kMuted);
        ui::place(t, x, 60, LV_TEXT_ALIGN_CENTER);
    }
}

int Chart::y(float value) const {
    return static_cast<int>(std::lround((kPlot - 5) * (1 - (value - bottom_) / (top_ - bottom_)))) + 2;
}

void Chart::set(const Curve& c, float low, float high, int digits, float least, float scale, int minute) {
    const bool same = std::memcmp(&c, &curve_, sizeof(c)) == 0 && std::memcmp(&low, &low_, sizeof(low)) == 0 &&
                      std::memcmp(&high, &high_, sizeof(high)) == 0 && minute == minute_;
    if (same) return;
    curve_ = c, low_ = low, high_ = high, minute_ = minute;

    float smallest = NAN, largest = NAN;
    for (const Curve::Point& p : c.points) smallest = std::fmin(smallest, p.low), largest = std::fmax(largest, p.high);
    const bool any = !std::isnan(smallest);
    ui::set_text(highest_, any ? ui::number(largest * scale, digits) : "");
    ui::set_text(lowest_, any ? ui::number(smallest * scale, digits) : "");
    if (any) {
        // at least this much of the scale, so that the noise of a steady value does not look like mountains
        const float middle = (smallest + largest) / 2, half = std::max(largest - smallest, least) / 2;
        bottom_ = middle - half, top_ = middle + half;
    }
    // the last times that can be divided by 6 hours; without a clock there are none
    const int since = minute < 0 ? 0 : minute % kQuarter;
    for (int i = 0; i < kTimes; ++i) {
        const int ago = since + i * kQuarter;
        const int x = width_ - 1 - ago * width_ / (24 * 60);
        const bool shown = minute >= 0 && x >= 16 && x <= width_ - 16;
        ui::show(times_[i], shown);
        if (!shown) continue;
        ui::set_text(times_[i], ui::clock((minute - ago + 2 * 24 * 60) % (24 * 60)));
        lv_obj_set_x(times_[i], lv_obj_get_style_x(plot_, LV_PART_MAIN) + x - 30);
    }
    lv_obj_invalidate(plot_);
}

void Chart::draw(lv_event_t* e) {
    const Chart& self = *static_cast<Chart*>(lv_event_get_user_data(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(self.plot_, &a);
    const int w = self.width_;
    const auto x = [&](int i) { return static_cast<int>(a.x1) + i * (w - 3) / (Curve::kPoints - 1) + 1; };

    if (self.minute_ >= 0) {
        for (int ago = self.minute_ % kQuarter; ago < 24 * 60; ago += kQuarter) {
            const int at = a.x2 - ago * w / (24 * 60);
            line(layer, at, a.y1, at, a.y2, ui::kLine, 1);
        }
    }
    line(layer, a.x1, a.y2, a.x2, a.y2, ui::kLine, 1);

    lv_draw_rect_dsc_t band;
    lv_draw_rect_dsc_init(&band);
    band.bg_color = lv_color_hex(self.colour_);
    band.bg_opa = LV_OPA_20;
    for (int i = 0; i < Curve::kPoints; ++i) {
        const Curve::Point& p = self.curve_.points[i];
        if (std::isnan(p.mean)) continue;
        lv_area_t r = {x(i), a.y1 + self.y(p.high), i + 1 < Curve::kPoints ? x(i + 1) - 1 : x(i), a.y1 + self.y(p.low)};
        lv_draw_rect(layer, &band, &r);
    }
    for (float limit : {self.low_, self.high_}) {
        if (limit > self.bottom_ && limit < self.top_) {
            line(layer, a.x1, a.y1 + self.y(limit), a.x2, a.y1 + self.y(limit), ui::kAlarm, 1, 5);
        }
    }
    for (int i = 0; i < Curve::kPoints; ++i) {
        const Curve::Point& p = self.curve_.points[i];
        if (std::isnan(p.mean)) continue;
        const bool joined = i > 0 && !std::isnan(self.curve_.points[i - 1].mean);
        const int from = joined ? i - 1 : i;
        line(layer, x(from), a.y1 + self.y(self.curve_.points[from].mean), x(i), a.y1 + self.y(p.mean), self.colour_, 2);
    }
}

}  // namespace meter::display
