// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/history.h"

#include <sys/stat.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lgal/events.h"
#include "lgal/nvs_blob.h"
#include "lgal/ota.h"
#include "lgal/settings.h"
#include "lgal/timesync.h"

namespace meter::history {

namespace {
constexpr const char* TAG = "history";
constexpr const char* kLabel = "storage";
constexpr const char* kBase = "/storage";
constexpr const char* kDir = "/storage/hist";
constexpr int kWaiting = 16;  // so many can wait to be written
constexpr int64_t kPruneEveryS = 3600;

// For the queue, which copies it byte by byte
struct Item {
    int64_t utc;
    Values values;
    char code[24];  // empty: the values of a minute
    char what[32];
    By by;
};

QueueHandle_t s_queue = nullptr;
SemaphoreHandle_t s_lock = nullptr;  // of the files
uint64_t s_budget = 0;

Store& store() {
    static Store s(kDir);
    return s;
}

struct Lock {
    Lock() { xSemaphoreTake(s_lock, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(s_lock); }
};

void task(void*) {
    int64_t pruned = 0;
    for (;;) {
        Item i;
        if (xQueueReceive(s_queue, &i, portMAX_DELAY) != pdTRUE || lgal::settings::resetting()) continue;
        const Lock lock;
        const bool ok = i.code[0] ? store().add(Event{i.utc, i.code, i.what, i.by}) : store().add(i.utc, i.values);
        if (!ok) ESP_LOGW(TAG, "not written");
        if (ok && i.utc / kPruneEveryS == pruned) continue;
        pruned = i.utc / kPruneEveryS;
        if (const int n = store().prune(i.utc, s_budget)) ESP_LOGI(TAG, "%d old files deleted", n);
    }
}

void send(const Item& i) {
    if (s_queue && xQueueSend(s_queue, &i, 0) != pdTRUE) ESP_LOGW(TAG, "too much at once");
}

void copy(char* to, size_t len, const char* from) { std::snprintf(to, len, "%s", from); }

const char* start_reason() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON: return "power_on";
        case ESP_RST_BROWNOUT: return "power_low";
        case ESP_RST_SW: return "restart";
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT: return "crash";
        default: return "";
    }
}

// After an update, or the way back from one
void note_update() {
    struct Firmware {
        char version[32];
    } last = {}, now = {};
    copy(now.version, sizeof(now.version), lgal::ota::running_version());
    const bool known = lgal::nvs_blob::load("meter", "firmware", 1, &last);  // not on the very first start
    if (known && !std::strcmp(last.version, now.version)) return;
    if (known) note("updated", (std::string(last.version) + "/" + now.version).c_str());
    const esp_err_t err = lgal::nvs_blob::save("meter", "firmware", 1, now);
    if (err != ESP_OK) ESP_LOGE(TAG, "flash: %s", esp_err_to_name(err));
}

// What an event of the core is about
const char* area_name(int32_t area) {
    switch (area) {
        case lgal::events::kLanguage: return "language";
        case lgal::events::kTime: return "time";
        case lgal::events::kLed: return "led";
        case lgal::events::kName: return "name";
        case lgal::events::kDisplay: return "display";
        case kMeasuring: return "measuring";
        case kLimits: return "limits";
        default: return "";
    }
}
}  // namespace

esp_err_t init() {
    esp_vfs_littlefs_conf_t conf = {};
    conf.base_path = kBase;
    conf.partition_label = kLabel;
    conf.format_if_mount_failed = true;
    if (const esp_err_t err = esp_vfs_littlefs_register(&conf); err != ESP_OK) {
        ESP_LOGE(TAG, "partition: %s", esp_err_to_name(err));
        return err;
    }
    struct stat st {};
    if (stat(kDir, &st) != 0 && mkdir(kDir, 0755) != 0) return ESP_FAIL;
    size_t total = 0, used = 0;
    if (esp_littlefs_info(kLabel, &total, &used) != ESP_OK) return ESP_FAIL;
    s_budget = uint64_t{total} / 4 * 3;  // the rest is for LittleFS itself and the last blocks of the files
    s_lock = xSemaphoreCreateMutex();
    const QueueHandle_t queue = xQueueCreate(kWaiting, sizeof(Item));
    if (!s_lock || !queue) return ESP_ERR_NO_MEM;
    s_queue = queue;
    if (xTaskCreate(task, "history", 5120, nullptr, 2, nullptr) != pdPASS) {
        s_queue = nullptr;
        return ESP_ERR_NO_MEM;
    }
    lgal::events::set_hook([](const char* code, lgal::events::By by, int32_t value) { note(code, area_name(value), static_cast<By>(by)); });
    ESP_LOGI(TAG, "%u of %u KB used", static_cast<unsigned>(used / 1024), static_cast<unsigned>(total / 1024));
    return ESP_OK;
}

void watch(const Readings& r, const alarms::Output& a) {
    static Recorder recorder;
    static bool started = false;
    const auto time = lgal::timesync::status();
    if (!time.valid) return;
    if (!started) {
        note("start", start_reason());
        note_update();
    }
    started = true;
    for (const Event& e : recorder.changes(a.conditions, a.alarms)) note(e.code.c_str(), e.what.c_str());
    if (!recorder.minute(time.utc)) return;
    Item i = {};
    i.utc = time.utc;
    // the value of a probe that is not calibrated would only mislead later
    if (r.probe.state == probe::State::Ok) {
        i.values.kind = r.probe.ezo.kind;
        i.values.value = r.probe.value.value;
        if (i.values.kind == ezo::Kind::Ec) i.values.salinity = r.probe.value.salinity;
    }
    if (r.temperature.state == temperature::State::Ok) i.values.celsius = r.temperature.celsius;
    if (i.values.any()) send(i);
}

void note(const char* code, const char* what, By by) {
    const auto time = lgal::timesync::status();
    if (!time.valid) return;
    Item i = {};
    i.utc = time.utc;
    copy(i.code, sizeof(i.code), code);
    copy(i.what, sizeof(i.what), what);
    i.by = by;
    send(i);
}

std::vector<Entry> values(int64_t day) {
    if (!s_queue) return {};
    const Lock lock;
    return store().values(day);
}

std::vector<Event> events(const Query& q) {
    if (!s_queue) return {};
    const Lock lock;
    return store().events(q);
}

}  // namespace meter::history
