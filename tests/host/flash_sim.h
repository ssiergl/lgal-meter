// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Simulated flash (NVS) with the namespace of the meter; what is written counts with the commit.
// Its functions stand in for those of ESP-IDF: to be included by one source file of a test program.

#include <cstring>
#include <map>
#include <string>

#include "nvs.h"

namespace flashsim {
inline std::map<std::string, std::string> g_flash, g_written;
inline bool g_full = false;
inline int g_open = 0;
inline int g_commits = 0;
}  // namespace flashsim

esp_err_t nvs_open(const char* ns, nvs_open_mode_t mode, nvs_handle_t* out) {
    using namespace flashsim;
    if (std::string(ns) != "meter" || (mode == NVS_READONLY && g_flash.empty())) return ESP_FAIL;
    ++g_open;
    g_written = g_flash;
    *out = 1;
    return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t, const char* key, void* out, size_t* len) {
    using namespace flashsim;
    const auto it = g_flash.find(key);
    if (it == g_flash.end() || it->second.size() > *len) return ESP_FAIL;
    std::memcpy(out, it->second.data(), *len = it->second.size());
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char* key, const void* value, size_t len) {
    using namespace flashsim;
    if (g_full || std::strlen(key) > 15) return ESP_FAIL;
    g_written[key] = std::string(static_cast<const char*>(value), len);
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) {
    using namespace flashsim;
    g_flash = g_written;
    ++g_commits;
    return ESP_OK;
}
void nvs_close(nvs_handle_t) { --flashsim::g_open; }
