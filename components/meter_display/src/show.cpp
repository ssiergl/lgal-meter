// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/display/show.h"

#include <ctime>

#include "esp_log.h"
#include "lgal/display/display.h"
#include "lgal/net.h"
#include "lgal/timesync.h"
#include "meter/cal.h"
#include "meter/config.h"
#include "meter/display/feed.h"
#include "meter/display/screens.h"
#include "meter/history.h"
#include "meter/pins.h"

namespace meter::display {
namespace {

constexpr const char* TAG = "display";
constexpr uint32_t kValuesMs = 250, kCurvesMs = 5 * 60 * 1000;

Date date(int64_t utc) {
    if (!utc) return {};
    const time_t t = static_cast<time_t>(utc);
    tm local{};
    localtime_r(&t, &local);
    return {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
}

class Show : public lgal::display::Show {
public:
    explicit Show(lv_obj_t* screen) : screens_(screen) {}

    void update(lgal::display::Keys& keys, uint32_t now_ms) override {
        if (first_ || now_ms - values_ms_ >= kValuesMs) values(now_ms);
        // the clock may only get its time later, and without a stored kind the meter first has to find its EZO
        if (now_ms - curves_ms_ >= kCurvesMs || (!curves_ && model_.device.minute >= 0) || kind_ != model_.kind) curves(now_ms);
        first_ = false;
        screens_.update(model_, keys, now_ms);
        carry_out(screens_.command(), now_ms);
    }
    bool alarm() const override { return screens_.alarm(); }
    bool busy() const override { return screens_.busy(); }

private:
    void values(uint32_t now_ms) {
        values_ms_ = now_ms;
        const Readings r = readings();
        model_.device = lgal::display::this_device();
        fill(&model_, variant(), config::get(), r, alarms_of(r), cal::status());
        model_.calibrated = date(r.calibration.at);
        model_.next = date(r.calibration.due_at);
    }

    void curves(uint32_t now_ms) {
        curves_ms_ = now_ms;
        kind_ = model_.kind;
        const auto time = lgal::timesync::status();
        if (!time.valid) return;
        curves_ = true;
        const auto day = std::make_unique<Day>(time.utc, kind_);
        for (int64_t d = day->from() / history::kDay; d <= time.utc / history::kDay; ++d) {
            for (const history::Entry& e : history::values(d)) {
                int minute = 0;
                history::Values v;
                if (history::unpack(e, &minute, &v)) day->add(d * history::kDay + minute * 60, v);
            }
        }
        day->write(&model_);
    }

    void carry_out(const Command& c, uint32_t now_ms) {
        if (c.what == Command::What::None) return;
        if (c.what == Command::What::Setup) {
            lgal::net::start_setup_ap(true);
        } else if (const cal::Error e = cal::request(request(c, config::get().water)); e != cal::Error::None) {
            ESP_LOGW(TAG, "%s", cal::error_text(e).message);
        }
        values(now_ms);  // it shows at once
    }

    Screens screens_;
    Model model_;
    Model::Kind kind_ = Model::Kind::Unknown;  // the one of the curves
    uint32_t values_ms_ = 0, curves_ms_ = 0;
    bool first_ = true, curves_ = false;
};

}  // namespace

esp_err_t start() {
    lgal::display::Pins p{};
    p.host = pins::kTftSpiHost;
    p.sclk = pins::kTftSclk, p.mosi = pins::kTftMosi, p.miso = pins::kTftMiso, p.cs = pins::kTftCs, p.dc = pins::kTftDc;
    p.reset = pins::kTftReset, p.backlight = pins::kTftBacklight;
    p.left = pins::kFrontLeft, p.right = pins::kFrontRight;
    return lgal::display::start(p, [](lv_obj_t* screen) -> std::unique_ptr<lgal::display::Show> { return std::make_unique<Show>(screen); });
}

}  // namespace meter::display
