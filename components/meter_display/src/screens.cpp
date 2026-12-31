// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/display/screens.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <utility>

#include "display_texts.h"
#include "lgal/display/language.h"
#include "meter/display/curve.h"
#include "meter_texts.h"

namespace meter::display {

namespace ui = lgal::display;
using Base = ui::Text;  // the texts that every device has
using ui::Font;
using ui::kMargin;
using Kind = Model::Kind;
using Probe = Model::Probe;

namespace {

constexpr uint32_t kWater = ui::kAccent, kWarmth = 0xf59e6b;  // of the curves, as in the web pages
constexpr int kInside = ui::kWidth - 2 * kMargin;

// ---- values --------------------------------------------------------------------------------------

enum class What : uint8_t { Ph, Salinity, Conductivity, Celsius };

struct Shape {
    Text name;
    const char* unit;
    int digits;
    float least;  // of the scale of the chart
    float scale;
};

Shape shape(What w, float value) {
    switch (w) {
        case What::Ph: return {Text::ph, "", value >= 10 ? 1 : 2, 0.2f, 1};
        case What::Salinity: return {Text::salinity, "PSU", 1, 1, 1};
        case What::Conductivity:
            return value >= 10000 ? Shape{Text::conductivity, "mS/cm", 1, 1000, 0.001f}
                                  : Shape{Text::conductivity, "µS/cm", 0, 50, 1};
        default: return {Text::temperature, "°C", 1, 1, 1};
    }
}

// A limit may be finer than the reading next to it: 26.25 °C is not 26.3
std::string limit_text(float limit, const Shape& s) {
    const float v = limit * s.scale;
    const int digits = s.digits == 1 && std::fabs(v * 10 - std::round(v * 10)) > 0.05f ? 2 : s.digits;
    return ui::number(v, digits) + (*s.unit ? std::string(" ") + s.unit : "");
}

// While calibrating, as it is on the bottle of a solution: "12.88 mS/cm", "80 mS/cm", "1413 µS/cm"
std::string conductivity(float us_cm, bool solution) {
    const Shape s = shape(What::Conductivity, us_cm);
    const float v = us_cm * s.scale;
    const int digits = s.scale == 1 || (solution && std::fabs(v - std::round(v)) < 0.005f) ? 0 : 2;
    return ui::number(v, digits) + " " + s.unit;
}

const Reading& reading(const Model& m, What w) {
    return w == What::Ph ? m.ph : w == What::Salinity ? m.salinity : w == What::Conductivity ? m.conductivity : m.celsius;
}

// What the left button leads through
std::vector<What> views(const Model& m) {
    std::vector<What> out;
    if (m.kind == Kind::Ph || m.kind == Kind::Unknown) out = {What::Ph};
    if (m.kind == Kind::Ec) out = m.fresh ? std::vector{What::Conductivity} : std::vector{What::Salinity, What::Conductivity};
    if (m.kind == Kind::Temp || m.has_sensor) out.push_back(What::Celsius);
    return out;
}

const char* condition_text(const std::string& code) {
    constexpr struct {
        const char* code;
        Text text;
    } kTexts[] = {
        {"ph_low", Text::ph_low}, {"ph_high", Text::ph_high},
        {"salinity_low", Text::salinity_low}, {"salinity_high", Text::salinity_high},
        {"conductivity_low", Text::conductivity_low}, {"conductivity_high", Text::conductivity_high},
        {"temperature_low", Text::temperature_low}, {"temperature_high", Text::temperature_high},
        {"supply_missing", Text::supply_missing}, {"supply_low", Text::supply_low},
        {"rtc_fault", Text::rtc_fault}, {"time_invalid", Text::time_invalid},
        {"probe_uncalibrated", Text::probe_uncalibrated}, {"probe_implausible", Text::probe_implausible},
        {"probe_wrong_ezo", Text::probe_wrong_ezo}, {"probe_no_ezo", Text::probe_no_ezo},
        {"temperature_no_sensor", Text::temperature_no_sensor}, {"temperature_implausible", Text::temperature_implausible},
        {"temperature_no_converter", Text::temperature_no_converter},
    };
    for (const auto& t : kTexts) {
        if (code == t.code) return text(t.text);
    }
    return code.c_str();
}

struct Notice {
    uint32_t colour;
    std::string text;
};

// All there is to say, the most urgent first
std::vector<Notice> notices(const Model& m) {
    std::vector<Notice> out;
    for (size_t i = 0; i < m.conditions.size(); ++i) {
        out.push_back({i < m.alarms ? ui::kAlarm : ui::kWarn, condition_text(m.conditions[i])});
    }
    if (ui::offline(m.device)) out.push_back({ui::kWarn, ui::text(Base::no_network)});
    if (m.due) out.push_back({ui::kWarn, text(Text::due)});
    return out;
}

void head(ui::Frame& f, const Model& m) {
    f.corner(ui::corner(m.device).c_str());
    if (!m.device.configured) return f.state(ui::kText, m.device.model.c_str());
    if (m.probe == Probe::Calibrating) return f.state(ui::kService, text(Text::calibration));
    const auto all = notices(m);
    if (all.size() > 1) {
        return f.state(all[0].colour, ui::fill(text(Text::more), {{"v", all[0].text}, {"n", std::to_string(all.size() - 1)}}).c_str());
    }
    if (!all.empty()) return f.state(all[0].colour, all[0].text.c_str());
    if (m.probe == Probe::Starting && m.kind != Kind::Temp) return f.state(ui::kMuted, text(Text::starting));
    f.state(ui::kOk, text(Text::all_ok));
}

class Values : public Page {
public:
    Values(ui::Frame& f, What large, bool alone, What small)
        : frame_(f), large_(large), small_(small), alone_(alone),
          name_(ui::label(f.area(), kMargin, 0, Font::Text, ui::kMuted)),
          value_(ui::label(f.area(), kMargin, 30, Font::Large, ui::kText)),
          unit_(ui::label(f.area(), 0, 85, Font::Value, ui::kMuted)),
          chart_(f.area(), kMargin, ui::kHeight - ui::kHead - ui::kFoot - Chart::kHeight, kInside, large == What::Celsius ? kWarmth : kWater) {
        ui::show(unit_, alone);
        if (alone) return;
        // on the right, on the same line as the large one
        small_name_ = ui::label(f.area(), 0, 56, Font::Text, ui::kMuted);
        ui::place(small_name_, kRight - 180, 180, LV_TEXT_ALIGN_RIGHT);
        small_value_ = ui::label(f.area(), 0, 85, Font::Value, ui::kText);
        small_unit_ = ui::label(f.area(), 0, 99, Font::Text, ui::kMuted);
    }

    void update(const Model& m) override {
        head(frame_, m);
        const Reading& r = reading(m, large_);
        const Shape s = shape(large_, r.value);
        std::string name = text(s.name);
        if (*s.unit && !alone_) name += std::string("  ") + s.unit;
        ui::set_text(name_, name);
        const std::string value = ui::number(r.value * s.scale, s.digits);
        ui::set_text(value_, value);
        lv_obj_set_x(value_, std::isnan(r.value) ? kMargin : kMargin - 6);  // digits have some room at their left
        ui::set_colour(value_, colour(m, large_, r));
        const Curve& c = large_ == What::Celsius ? m.celsius_curve : large_ == What::Salinity ? m.salinity_curve : m.probe_curve;
        chart_.set(c, r.low, r.high, s.digits, s.least, s.scale, m.device.minute);
        if (alone_) {
            ui::set_text(unit_, s.unit);
            lv_obj_set_x(unit_, kMargin + ui::width(Font::Large, value) + 6);
            return;
        }
        const Reading& other = reading(m, small_);
        const Shape o = shape(small_, other.value);
        const int unit = *o.unit ? ui::width(Font::Text, o.unit) + 6 : 0;
        ui::place(small_unit_, kRight - unit, unit, LV_TEXT_ALIGN_RIGHT);
        ui::place(small_value_, kRight - unit - 170, 170, LV_TEXT_ALIGN_RIGHT);
        ui::set_text(small_name_, text(o.name));
        ui::set_text(small_value_, ui::number(other.value * o.scale, o.digits));
        ui::set_colour(small_value_, colour(m, small_, other));
        ui::set_text(small_unit_, o.unit);
    }

private:
    static constexpr int kRight = ui::kWidth - kMargin;
    static uint32_t colour(const Model& m, What w, const Reading& r) {
        if (std::isnan(r.value)) return ui::kField;
        if (r.beyond) return ui::kAlarm;
        return w != What::Celsius && m.probe == Probe::Uncalibrated ? static_cast<uint32_t>(ui::kWarn) : ui::kText;
    }

    ui::Frame& frame_;
    What large_, small_;
    bool alone_;
    lv_obj_t *name_, *value_, *unit_;
    Chart chart_;
    lv_obj_t *small_name_ = nullptr, *small_value_ = nullptr, *small_unit_ = nullptr;
};

// ---- probe ---------------------------------------------------------------------------------------

struct Rating {
    Text name, meaning;
    uint32_t colour;
};

Rating rating(Model::Condition c) {
    switch (c) {
        case Model::Condition::Good: return {Text::good, Text::result_good, ui::kOk};
        case Model::Condition::Aging: return {Text::aging, Text::result_aging, ui::kWarn};
        case Model::Condition::Worn: return {Text::worn, Text::result_worn, ui::kAlarm};
        case Model::Condition::Doubtful: return {Text::doubtful, Text::result_doubtful, ui::kWarn};
        default: return {Text::unknown, Text::back_to_tank, ui::kMuted};
    }
}

class ProbePage : public Page {
public:
    ProbePage(ui::Frame& f, const Model& m) : frame_(f), table_(f, text(Text::probe), m.kind == Kind::Ph ? 5 : 2) {}

    void update(const Model& m) override {
        head(frame_, m);
        const auto date = [](const Date& d) { return d.year ? ui::date(d.year, d.month, d.day) : std::string(text(Text::unknown)); };
        int row = 0;
        if (m.kind == Kind::Ph) {
            const Rating r = rating(m.condition);
            table_.set(row++, text(Text::condition), text(r.name), r.colour);
            const auto slope = [](float v) { return std::isnan(v) ? std::string("–") : ui::number(v, 0) + " %"; };
            table_.set(row++, text(Text::slope), slope(m.slope_acid) + " / " + slope(m.slope_base));
            table_.set(row++, text(Text::offset), std::isnan(m.offset_mv) ? "–" : ui::number(m.offset_mv, 0) + " mV");
        } else {
            table_.set(row++, text(Text::k), ui::number(m.k, 2));
        }
        table_.set(row++, text(Text::calibrated_on), date(m.calibrated));
        if (m.kind == Kind::Ph) table_.set(row, text(Text::next_on), date(m.next), m.due ? ui::kWarn : ui::kText);
    }

private:
    ui::Frame& frame_;
    ui::Table table_;
};

// ---- pictures of every device --------------------------------------------------------------------

template <class Picture>
class Basic : public Page {
public:
    explicit Basic(ui::Frame& f) : frame_(f), picture_(f) {}
    void update(const Model& m) override {
        head(frame_, m);
        picture_.update(m.device);
    }

private:
    ui::Frame& frame_;
    Picture picture_;
};

class StartPage : public Page {
public:
    explicit StartPage(lv_obj_t* screen) : picture_(screen) {}
    void update(const Model& m) override { picture_.update(m.device); }

private:
    ui::Start picture_;
};

class MessagesPage : public Page {
public:
    static constexpr int kRows = 6;  // more cannot come together
    explicit MessagesPage(ui::Frame& f) : frame_(f) {
        ui::label(f.area(), kMargin, 0, Font::Title, ui::kText, text(Text::messages));
        for (int i = 0; i < kRows; ++i) {
            dots_[i] = ui::box(f.area(), kMargin, 48 + i * 30, 12, 12, ui::kWarn, 6);
            texts_[i] = ui::label(f.area(), 0, 41 + i * 30, Font::Text, ui::kText);
            ui::place(texts_[i], kMargin + 26, kInside - 26);
        }
    }

    void update(const Model& m) override {
        head(frame_, m);
        auto all = notices(m);
        if (all.empty()) all.push_back({ui::kOk, text(Text::all_ok)});
        for (size_t i = 0; i < kRows; ++i) {
            const bool there = i < all.size();
            ui::show(dots_[i], there);
            ui::show(texts_[i], there);
            if (!there) continue;
            ui::set_fill(dots_[i], all[i].colour);
            ui::set_text(texts_[i], all[i].text);
        }
    }

private:
    ui::Frame& frame_;
    lv_obj_t *dots_[kRows], *texts_[kRows];
};

// ---- alarm ---------------------------------------------------------------------------------------

class AlarmPage : public Page {
public:
    explicit AlarmPage(ui::Frame& f)
        : frame_(f), card_(ui::box(f.area(), kMargin, 0, kInside, 212, ui::kAlarmFill, 16)),
          title_(ui::label(card_, 0, 16, Font::Title, 0xffffff)), value_(ui::label(card_, 0, 58, Font::Large, 0xffffff)),
          limit_(ui::label(card_, 0, 172, Font::Text, 0xffffff)) {
        for (lv_obj_t* l : {title_, value_, limit_}) ui::place(l, 16, kInside - 32, LV_TEXT_ALIGN_CENTER);
    }

    void update(const Model& m) override {
        head(frame_, m);
        if (!m.alarms) return;
        const std::string& code = m.conditions[0];
        ui::set_text(title_, condition_text(code));
        const auto is = [&](const char* name) { return code.rfind(name, 0) == 0; };
        const bool valued = !is("supply");
        lv_obj_set_y(title_, valued ? 16 : 88);
        ui::show(value_, valued);
        ui::show(limit_, valued);
        if (!valued) return;
        const What w = is("ph") ? What::Ph : is("salinity") ? What::Salinity : is("conductivity") ? What::Conductivity : What::Celsius;
        const Reading& r = reading(m, w);
        const Shape s = shape(w, r.value);
        ui::set_text(value_, ui::number(r.value * s.scale, s.digits));
        const float limit = code.size() > 4 && code.compare(code.size() - 4, 4, "_low") == 0 ? r.low : r.high;
        ui::set_text(limit_, ui::fill(text(Text::limit), {{"v", limit_text(limit, s)}}));
    }

private:
    ui::Frame& frame_;
    lv_obj_t *card_, *title_, *value_, *limit_;
};

// ---- calibrating ---------------------------------------------------------------------------------

class CalibratePage : public Page {
public:
    explicit CalibratePage(ui::Frame& f) : frame_(f) {
        title_ = ui::label(f.area(), kMargin, 0, Font::Title, ui::kText);
        ui::place(title_, kMargin, kInside);
        do_ = ui::label(f.area(), 0, 38, Font::Text, ui::kMuted);
        ui::wrap(do_, kMargin, kInside, 2);
        value_ = ui::label(f.area(), 0, 104, Font::Value, ui::kText);
        ui::place(value_, kMargin, 310);
        celsius_ = ui::label(f.area(), 0, 116, Font::Title, ui::kMuted);
        ui::place(celsius_, 340, ui::kWidth - kMargin - 340, LV_TEXT_ALIGN_RIGHT);
        bar_ = std::make_unique<ui::Progress>(f.area(), kMargin, 162, kInside, 12, ui::kService);
        hint_ = ui::label(f.area(), 0, 184, Font::Text, ui::kText);
        ui::place(hint_, kMargin, kInside);
    }

    void update(const Model& m) override {
        using State = Calibrating::State;
        const Calibrating& c = m.cal;
        const bool ec = m.kind == Kind::Ec;
        const bool waiting = c.state == State::Waiting;
        frame_.state(ui::kService, c.steps && c.step < c.steps && (waiting || c.state == State::Storing)
                                       ? ui::fill(text(Text::calibrating), {{"n", std::to_string(c.step + 1)}, {"m", std::to_string(c.steps)}}).c_str()
                                       : text(Text::calibration));
        frame_.corner(ui::corner(m.device).c_str());

        const bool done = c.state == State::Done;
        const bool ready = waiting && c.steady >= 100 && c.fits && (ec || !std::isnan(c.celsius));
        frame_.buttons({waiting ? text(Text::cancel) : nullptr},
                       {done ? text(Text::done) : waiting ? text(Text::store) : nullptr, done || ready});

        for (lv_obj_t* l : {value_, celsius_}) ui::show(l, waiting);
        bar_show(waiting);
        if (!waiting) {
            const Rating r = rating(m.condition);
            const bool rated = done && m.kind == Kind::Ph && m.condition != Model::Condition::Unknown;
            ui::set_text(title_, done ? text(Text::calibrated) : text(Text::calibration));
            ui::set_text(do_, done                          ? text(Text::back_to_tank)
                              : c.state == State::Preparing ? text(Text::preparing)
                              : c.state == State::Storing   ? text(Text::storing)
                              : c.state == State::Clearing  ? text(Text::clearing)
                                                            : text(Text::restoring));
            ui::set_text(hint_, "");
            ui::show(result_box(), rated);
            if (rated) {
                ui::set_fill(result_, r.colour);
                ui::set_text(result_title_, ui::fill(text(Text::result), {{"v", text(r.name)}}));
                ui::set_text(result_text_, text(r.meaning));
            }
            return;
        }
        if (result_) ui::show(result_box(), false);

        const std::string solution = ec ? conductivity(c.solution, true) : "pH " + ui::number(c.solution, 2);
        ui::set_text(title_, c.dry ? text(Text::dry) : ui::fill(text(Text::solution), {{"v", solution}}).c_str());
        ui::set_text(do_, text(c.dry ? Text::do_dry : ec ? Text::do_ec : Text::do_ph));
        ui::set_text(value_, ec ? conductivity(c.reading, false) : "pH " + ui::number(c.reading, 2));
        ui::set_text(celsius_, std::isnan(c.celsius) || c.dry ? "" : ui::number(c.celsius, 1) + " °C");
        bar_->set(c.steady);
        const bool wrong = c.steady >= 100 && !c.fits, cold = !ec && std::isnan(c.celsius);
        const bool refused = ready && c.refused;
        bar_->colour(ready ? ui::kOk : wrong ? ui::kWarn : ui::kService);
        ui::set_colour(hint_, wrong || cold || refused ? ui::kWarn : ready ? ui::kOk : ui::kMuted);
        ui::set_text(hint_, text(cold ? Text::no_celsius : wrong ? Text::no_fit : refused ? Text::not_stored : ready ? Text::steady : Text::waiting));
    }

private:
    void bar_show(bool shown) { bar_->show(shown); }
    lv_obj_t* result_box() {
        if (!result_) {
            card_ = ui::box(frame_.area(), kMargin, 100, kInside, 112, ui::kCard, 12);
            result_ = ui::box(card_, 16, 22, 14, 14, ui::kOk, 7);
            result_title_ = ui::label(card_, 0, 16, Font::Text, ui::kText);
            ui::place(result_title_, 44, kInside - 60);
            result_text_ = ui::label(card_, 0, 48, Font::Text, ui::kMuted);
            ui::wrap(result_text_, 44, kInside - 60, 2);
        }
        return card_;
    }

    ui::Frame& frame_;
    lv_obj_t *title_, *do_, *value_, *celsius_, *hint_;
    lv_obj_t *card_ = nullptr, *result_ = nullptr, *result_title_ = nullptr, *result_text_ = nullptr;
    std::unique_ptr<ui::Progress> bar_;
};

class GiveUpPage : public Page {
public:
    GiveUpPage(ui::Frame& f, const Model& m)
        : frame_(f), message_(f, ui::kWarn, text(Text::give_up), text(m.cal.can_restore ? Text::give_up_back : Text::give_up_lost)) {}
    void update(const Model& m) override {
        frame_.state(ui::kService, text(Text::calibration));
        frame_.corner(ui::corner(m.device).c_str());
    }

private:
    ui::Frame& frame_;
    ui::Message message_;
};

class Nothing : public Page {  // the menu only changes with the buttons
public:
    explicit Nothing(ui::Frame& f) : frame_(f) {}
    void update(const Model& m) override { head(frame_, m); }

private:
    ui::Frame& frame_;
};

enum Entry : int { kCalOne, kCalTwo, kCalThree, kMessages, kSetup, kInfo, kBack };

bool has_ezo(const Model& m) {
    return (m.kind == Kind::Ph || m.kind == Kind::Ec) && (m.probe == Probe::Ok || m.probe == Probe::Uncalibrated || m.probe == Probe::Starting);
}

std::vector<ui::Menu::Entry> entries(const Model& m) {
    std::vector<ui::Menu::Entry> out;
    const auto calibrate = [&](const std::string& with, int id) { out.push_back({ui::fill(text(Text::calibrate), {{"v", with}}), true, id}); };
    if (has_ezo(m) && m.kind == Kind::Ph) {
        calibrate(m.fresh ? ui::fill(text(Text::points_ph2), {{"a", "4"}, {"b", "7"}}) : ui::fill(text(Text::points_ph2), {{"a", "7"}, {"b", "10"}}), kCalTwo);
        calibrate(ui::fill(text(Text::points_ph3), {{"a", "4"}, {"b", "7"}, {"c", "10"}}), kCalThree);
        calibrate("pH 7", kCalOne);
    } else if (has_ezo(m)) {
        calibrate(text(Text::points_one), kCalOne);
        calibrate(text(Text::points_two), kCalTwo);
    }
    if (const size_t n = notices(m).size()) out.push_back({std::string(text(Text::messages)) + " (" + std::to_string(n) + ")", false, kMessages});
    out.push_back({ui::text(m.device.setup ? Base::setup_on : Base::setup), !m.device.setup, kSetup});
    out.push_back({ui::text(Base::info), false, kInfo});
    out.push_back({ui::text(Base::back), false, kBack});
    return out;
}

// All that the pictures and the menu depend on: when it changes, they are made anew
uint32_t basis(const Model& m) {
    return static_cast<uint32_t>(m.kind) | m.fresh << 3 | m.has_sensor << 4 | has_ezo(m) << 5 | m.device.setup << 6 |
           static_cast<uint32_t>(notices(m).size()) << 8;
}

}  // namespace

// ---- the way through the pictures ----------------------------------------------------------------

Screens::~Screens() = default;

void Screens::open(At at, const Model& m) {
    const int chosen = at == at_ && menu_ ? menu_->entry().id : -1;  // only made anew
    page_.reset();
    menu_.reset();
    frame_ = std::make_unique<ui::Frame>(screen_, ui::Frame::Place{});
    at_ = at;
    ui::Frame& f = *frame_;
    const auto buttons = [&](const char* left, const char* right) { f.buttons({left}, {right}); };
    switch (at) {
        case At::Start:
            buttons(nullptr, nullptr);
            lv_obj_clean(screen_);
            frame_.reset();
            page_ = std::make_unique<StartPage>(screen_);
            break;
        case At::Values: {
            const auto all = views(m);
            const int count = static_cast<int>(all.size());
            view_ = std::min(view_, count - 1);
            const What large = all[view_];
            const What small = large == all.back() ? all.front() : all.back();
            page_ = std::make_unique<Values>(f, large, count == 1, small);
            buttons(count > 1 || m.kind != Kind::Temp ? text(Text::view) : nullptr, ui::text(Base::menu));
            break;
        }
        case At::Probe:
            page_ = std::make_unique<ProbePage>(f, m);
            buttons(text(Text::view), ui::text(Base::menu));
            break;
        case At::Menu: {
            auto all = entries(m);
            const auto same = std::find_if(all.begin(), all.end(), [&](const auto& e) { return e.id == chosen; });
            const int selected = same == all.end() ? 0 : static_cast<int>(same - all.begin());
            menu_ = std::make_unique<ui::Menu>(f, ui::text(Base::menu), std::move(all), selected);
            page_ = std::make_unique<Nothing>(f);
            f.buttons({ui::text(Base::next)}, {ui::text(menu_->entry().hold ? Base::hold : Base::ok), true, menu_->entry().hold});
            break;
        }
        case At::Info:
            page_ = std::make_unique<Basic<ui::Info>>(f);
            buttons(nullptr, ui::text(Base::back));
            break;
        case At::Setup:
            page_ = std::make_unique<Basic<ui::Setup>>(f);
            buttons(nullptr, ui::text(Base::back));
            break;
        case At::Messages:
            page_ = std::make_unique<MessagesPage>(f);
            buttons(nullptr, ui::text(Base::back));
            break;
        case At::Calibrate: page_ = std::make_unique<CalibratePage>(f); break;
        case At::GiveUp:
            page_ = std::make_unique<GiveUpPage>(f, m);
            buttons(text(Text::no), text(Text::yes));
            break;
        case At::Alarm:
            page_ = std::make_unique<AlarmPage>(f);
            buttons(text(Text::details), ui::text(Base::ok));
            break;
        case At::Update:
            page_ = std::make_unique<Basic<ui::Update>>(f);
            buttons(nullptr, nullptr);
            break;
        case At::None: break;
    }
}

Screens::At Screens::forced(const Model& m, uint32_t now_ms) {
    if (starting_ && now_ms - started_ms_ < kStartMs) return At::Start;
    starting_ = false;
    if (m.device.update >= 0) return At::Update;
    if (m.cal.state != Calibrating::State::Idle) return at_ == At::GiveUp ? At::GiveUp : At::Calibrate;
    // an alarm that is over may come again: only those that are still there stay acknowledged
    std::erase_if(acknowledged_, [&](const std::string& a) {
        return std::find(m.conditions.begin(), m.conditions.begin() + m.alarms, a) == m.conditions.begin() + m.alarms;
    });
    for (size_t i = 0; i < m.alarms; ++i) {
        if (std::find(acknowledged_.begin(), acknowledged_.end(), m.conditions[i]) == acknowledged_.end()) return At::Alarm;
    }
    return At::None;
}

void Screens::choose(int entry, const Model& m) {
    using Do = Command::What;
    switch (entry) {
        case kCalOne:
        case kCalTwo:
        case kCalThree:
            command_ = {.what = Do::Start};
            if (m.kind == Kind::Ph) {
                command_.mid = true;
                command_.low = entry == kCalThree || (entry == kCalTwo && m.fresh);
                command_.high = entry == kCalThree || (entry == kCalTwo && !m.fresh);
            } else {
                command_.dry = true;
                command_.single = entry == kCalOne;
                command_.low = command_.high = entry == kCalTwo;
            }
            return;
        case kSetup:
            if (!m.device.setup) command_ = {.what = Do::Setup};
            return open(At::Setup, m);
        case kMessages: return open(At::Messages, m);
        case kInfo: return open(At::Info, m);
        default: return open(At::Values, m);
    }
}

void Screens::key(ui::Key k, bool held, const Model& m) {
    using Do = Command::What;
    const bool left = k == ui::Key::Left;
    if (at_ == At::Menu) {
        if (left && !held) {
            menu_->next();
            const auto& e = menu_->entry();
            frame_->buttons({ui::text(Base::next)}, {ui::text(e.hold ? Base::hold : Base::ok), true, e.hold});
        } else if (!left && (held || !menu_->entry().hold)) {
            choose(menu_->entry().id, m);
        }
        return;
    }
    if (held) return;
    switch (at_) {
        case At::Values:
        case At::Probe: {
            if (!left) return open(At::Menu, m);
            const int count = static_cast<int>(views(m).size());
            const bool probe = m.kind == Kind::Ph || m.kind == Kind::Ec;
            if (at_ == At::Values && view_ + 1 < count) {
                ++view_;
            } else if (at_ == At::Values && probe) {
                return open(At::Probe, m);
            } else {
                view_ = 0;
            }
            return open(At::Values, m);
        }
        case At::Info:
        case At::Setup:
        case At::Messages:
            if (!left) open(At::Values, m);
            return;
        case At::Calibrate: {
            const Calibrating& c = m.cal;
            if (c.state == Calibrating::State::Done && !left) command_ = {.what = Do::Finish};
            if (c.state != Calibrating::State::Waiting) return;
            if (left) return open(At::GiveUp, m);
            if (c.steady >= 100 && c.fits && (m.kind == Kind::Ec || !std::isnan(c.celsius))) command_ = {.what = Do::Store};
            return;
        }
        case At::GiveUp:
            if (!left) command_ = {.what = Do::Cancel};
            return open(At::Calibrate, m);
        case At::Alarm:
            acknowledged_.assign(m.conditions.begin(), m.conditions.begin() + m.alarms);
            return open(left ? At::Messages : At::Values, m);
        default: return;
    }
}

void Screens::update(const Model& m, ui::Keys& keys, uint32_t now_ms) {
    if (!started_) started_ = true, started_ms_ = now_ms;
    At wanted = forced(m, now_ms);
    if (wanted == At::None) {
        // as long as it is not set up, the way into the web pages is what there is to see
        const At home = !m.device.configured && m.device.setup ? At::Setup : At::Values;
        const bool there = at_ == At::Values || at_ == At::Probe || at_ == At::Menu || at_ == At::Info || at_ == At::Messages || at_ == At::Setup;
        wanted = there ? at_ : home;
        if (keys.idle_ms(now_ms) > kHomeMs && (at_ != home || view_ != 0)) wanted = home, view_ = 0, at_ = At::None;
        if (at_ == At::Setup && !m.device.setup && m.device.configured && keys.idle_ms(now_ms) > 5000) wanted = At::Values;
    }
    const bool other = std::exchange(language_, ui::language()) != ui::language(), changed = std::exchange(kept_, basis(m)) != kept_;
    if (wanted != at_ || other || changed) open(wanted, m);

    const ui::Key pressed = keys.pressed(), held = keys.held();
    if (held != ui::Key::None) {
        key(held, true, m);
    } else if (pressed != ui::Key::None) {
        key(pressed, false, m);
    }
    page_->update(m);
    if (frame_) frame_->pressed(static_cast<int>(keys.down()), keys.progress());
}

}  // namespace meter::display
