// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Small chart of the last 24 hours: the line is the mean, the band behind it reaches from the lowest to the
// highest value, the dashed lines are limits.

#include "lgal/display/look.h"
#include "meter/display/model.h"

namespace meter::display {

class Chart {
public:
    static constexpr int kHeight = 94;
    Chart(lv_obj_t* parent, int x, int y, int w, uint32_t colour);
    // digits: of the two values at the right edge; least: the smallest range that fills the height;
    // scale: of the values to those that are shown (µS/cm to mS/cm)
    void set(const Curve& c, float low, float high, int digits, float least, float scale, int minute);

private:
    static constexpr int kPlot = 70, kScale = 62;
    static constexpr int kTimes = 5;
    static void draw(lv_event_t* e);
    int y(float value) const;

    int width_;
    uint32_t colour_;
    Curve curve_;
    float bottom_ = 0, top_ = 1, low_ = NAN, high_ = NAN;
    int minute_ = -2;
    lv_obj_t *plot_, *highest_, *lowest_, *times_[kTimes];
};

}  // namespace meter::display
