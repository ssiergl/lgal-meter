// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/cal.h"

#include <atomic>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lgal/nvs_blob.h"
#include "lgal/ota.h"
#include "lgal/settings.h"
#include "lgal/timesync.h"
#include "meter/condition.h"
#include "meter/ezo.h"
#include "meter/history.h"
#include "meter/probe.h"
#include "meter/temperature.h"

namespace meter::cal {

namespace {
constexpr const char* TAG = "cal";
constexpr const char* kNs = "meter";
constexpr const char* kKey = "cal_before";
constexpr uint16_t kVersion = 1;
constexpr int kTries = 3;  // noise on the line can cost an answer
constexpr int kRestores = 5;

// What the EZO had before
struct Before {
    bool pending;  // the new calibration is not complete: the EZO has to get this one back
    Kind kind;
    float k;             // cell constant, only with an EZO EC
    ezo::Backup backup;  // empty: it was not calibrated
};

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Run s_run;
Before s_before;  // these three only for the task
int s_failed = 0;         // times it could not be given back
bool s_recorded = false;  // this calibration is among those of condition.h

std::atomic<bool> s_stepping{false};
struct Stepping {  // in step()
    Stepping() { s_stepping = true; }
    ~Stepping() { s_stepping = false; }
};

uint32_t now_ms() { return xTaskGetTickCount() * portTICK_PERIOD_MS; }

// Changes the run and gives back what it is then
template <typename F>
Run change(F f) {
    portENTER_CRITICAL(&s_mux);
    f(s_run);
    const Run now = s_run;
    portEXIT_CRITICAL(&s_mux);
    return now;
}

void save_before() {
    const esp_err_t err = lgal::nvs_blob::save(kNs, kKey, kVersion, s_before);
    if (err != ESP_OK) ESP_LOGE(TAG, "flash: %s", esp_err_to_name(err));
}

void set_pending(bool pending) {
    if (s_before.pending == pending) return;
    s_before.pending = pending;
    save_before();
}

// A factory reset erases the settings, but the calibration is in the EZO. While that has only some of the new
// points, the old calibration has to outlast the reset: the start afterwards gives it back. So the task first
// finishes its step, it takes no other one,
void before_reset() {
    while (s_stepping) vTaskDelay(pdMS_TO_TICKS(50));
}
// and then the old calibration is stored once more
void after_erasing() {
    if (s_before.pending) save_before();
}

bool read(float celsius, float* value) {
    ezo::Reading r;
    for (int i = 0; i < kTries; ++i) {
        if (ezo::read(celsius, &r) != ESP_OK) continue;
        *value = r.value;
        return true;
    }
    return false;
}

void prepare(Kind kind) {
    s_before = {false, kind, 0, {}};
    s_failed = 0;
    s_recorded = false;
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < kTries && err != ESP_OK && err != ESP_ERR_NOT_SUPPORTED; ++i) {
        int points = 0;
        err = ezo::calibration(&points);
        if (err == ESP_OK && kind == Kind::Ec) err = ezo::cell_constant(&s_before.k);
        if (err == ESP_OK && points) err = ezo::back_up(&s_before.backup);
    }
    if (err != ESP_OK) ESP_LOGW(TAG, "the old calibration cannot be saved: %s", esp_err_to_name(err));
    change([&](Run& r) { r.prepared(err == ESP_OK); });
}

// The dry probe is the beginning of a new calibration: nothing of the old one may be left
bool start_again(float k) {
    if (ezo::clear_calibration() != ESP_OK) return false;
    if (k <= 0) k = s_before.k;
    return k <= 0 || ezo::set_cell_constant(k) == ESP_OK;
}

// The EZO has all points now
void complete(const Run& run) {
    set_pending(false);
    condition::Record r;
    const auto time = lgal::timesync::status();
    r.utc = time.valid ? time.utc : 0;
    r.kind = run.kind();
    r.count = static_cast<uint8_t>(run.count());
    for (int i = 0; i < run.count(); ++i) r.steps[i] = run.step(i);
    r.has_slope = r.kind == Kind::Ph && ezo::slope(&r.slope) == ESP_OK;
    condition::add(r);
    s_recorded = true;
    history::note("calibration", r.has_slope ? condition::rating_name(condition::rate(r.slope)) : "");
}

// The EZO calibrates with the temperature of the last reading, and the probe has to be in the
// solution still. Afterwards it has to show the value.
bool store(const Run& run) {
    const Step& s = run.current();
    float before = 0, after = 0;
    bool answers = read(run.compensation(), &before), ok = false;
    if (answers && run.fits(before)) {
        if (run.can_restore()) set_pending(true);
        ok = s.point != Point::Dry || start_again(run.k());
        ok = ok && ezo::calibrate(s.point, run.expected()) == ESP_OK;
        answers = read(run.compensation(), &after);
        ok = ok && answers && run.confirms(after);
    }
    ESP_LOGI(TAG, "%s %.2f at %.1f °C: %.3f before, %.3f now%s", ezo::point_name(s.point),
             static_cast<double>(run.expected()), static_cast<double>(run.celsius()), static_cast<double>(before),
             static_cast<double>(after), ok ? "" : ", not stored");
    // whoever sees that it is done finds the new calibration among those of condition.h
    Run next = run;
    next.stored(ok);
    if (next.state() == State::Done) complete(next);
    change([&](Run& r) { r.stored(ok); });
    return answers;
}

// false: once more, as soon as the EZO answers again
bool restore(Kind kind) {
    bool ok = false;
    if (kind == s_before.kind) {
        ok = (s_before.backup.count ? ezo::restore(s_before.backup) : ezo::clear_calibration()) == ESP_OK &&
             (kind != Kind::Ec || ezo::set_cell_constant(s_before.k) == ESP_OK);
        if (!ok && ++s_failed < kRestores) return false;
    }
    set_pending(false);
    if (ok && s_recorded) {
        condition::drop_newest();
        history::note("restored");
    }
    change([&](Run& r) { r.restored(ok); });
    ESP_LOGI(TAG, "old calibration %s", ok ? "given back" : "not taken back by the EZO");
    return true;
}
}  // namespace

void init() {
    condition::init();
    if (!lgal::nvs_blob::load(kNs, kKey, kVersion, &s_before)) s_before = {};
    if (s_before.pending) change([](Run& r) { r.resume(); });
    lgal::settings::set_factory_reset_hook(before_reset, after_erasing);
}

Error request(const Request& wanted) {
    const probe::Status p = probe::status();
    const Kind kind = probe::has_ezo(p.state) ? p.ezo.kind : Kind::None;
    Request r = wanted;
    if (r.action == Request::Action::Start && !r.bottle) r.bottle = condition::bottle(kind);  // mostly from the same maker again
    Error e = Error::None;
    change([&](Run& run) {
        // The restart at the end of an update would cut off what begins now. An update says that it is running
        // before it asks busy(). So when both begin at once, one of them sees the other.
        const bool begins = r.action == Request::Action::Start || r.action == Request::Action::Clear;
        if (begins && lgal::ota::in_progress())
            e = Error::Updating;
        else
            e = run.request(r, kind, p.points, now_ms());
    });
    return e;
}

Run status() {
    return change([](Run&) {});
}

bool running() { return status().state() != State::Idle; }

bool busy() { return status().busy(); }

bool step(Kind kind, float water) {
    const Stepping stepping;  // first: a factory reset that begins now waits for it, or is seen here
    if (lgal::settings::resetting()) return false;
    const uint32_t now = now_ms();
    const temperature::Status t = temperature::status();
    const Run run = change([&](Run& r) {
        r.sensor(t.state == temperature::State::Ok, t.celsius, now);
        r.tick(now);
    });
    const bool there = kind != Kind::None;
    switch (run.state()) {
        case State::Idle: break;
        case State::Preparing:
            if (there) prepare(kind);
            break;
        case State::Waiting:
        case State::Done: {
            ezo::Reading reading;
            const float celsius = run.state() == State::Done ? water : run.compensation();
            const bool ok = there && ezo::read(celsius, &reading) == ESP_OK;
            change([&](Run& r) { ok ? r.add(reading.value, now_ms()) : r.no_reading(); });
            return ok;
        }
        case State::Storing: return store(run);
        case State::Restoring: return there && restore(kind);
        case State::Clearing: {
            const bool ok = there && ezo::clear_calibration() == ESP_OK;
            if (ok) history::note("cleared");
            change([&](Run& r) { r.cleared(ok); });
            return ok;
        }
    }
    return there;
}

}  // namespace meter::cal
