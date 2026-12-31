// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The pictures of the meter and the way through them with the two buttons. Only LVGL, no ESP-IDF: the same code
// runs in the preview on a computer (tools/mock/display).

#include <memory>
#include <utility>

#include "lgal/display/keys.h"
#include "lgal/display/pictures.h"
#include "meter/display/model.h"

namespace meter::display {

class Page {
public:
    virtual ~Page() = default;
    virtual void update(const Model& m) = 0;
};

class Screens {
public:
    static constexpr uint32_t kStartMs = 2500;         // the name of the device
    static constexpr uint32_t kHomeMs = 2 * 60 * 1000;  // nobody presses a button: back to the readings

    explicit Screens(lv_obj_t* screen) : screen_(screen) {}
    ~Screens();

    // Regularly, with what there is to show
    void update(const Model& m, lgal::display::Keys& keys, uint32_t now_ms);

    Command command() { return std::exchange(command_, {}); }  // what the user wants, once
    bool alarm() const { return at_ == At::Alarm; }            // one that nobody has acknowledged
    bool busy() const { return at_ == At::Calibrate || at_ == At::GiveUp; }

private:
    enum class At : uint8_t { None, Start, Setup, Values, Probe, Menu, Info, Messages, Calibrate, GiveUp, Alarm, Update };

    void open(At at, const Model& m);
    void key(lgal::display::Key k, bool held, const Model& m);
    void choose(int entry, const Model& m);
    At forced(const Model& m, uint32_t now_ms);  // what has to be shown whatever the user does, or None

    lv_obj_t* screen_;
    std::unique_ptr<lgal::display::Frame> frame_;
    std::unique_ptr<Page> page_;
    std::unique_ptr<lgal::display::Menu> menu_;
    At at_ = At::None;
    int view_ = 0;
    int language_ = 0;
    uint32_t kept_ = 0;  // what decides which pictures and menu entries there are
    uint32_t started_ms_ = 0;
    bool started_ = false, starting_ = true;
    std::vector<std::string> acknowledged_;
    Command command_;
};

}  // namespace meter::display
