// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/meter_api.h"

#include "lgal/http.h"
#include "lgal/json.h"
#include "meter/probe.h"
#include "meter/state_json.h"
#include "meter/temperature.h"

namespace meter::api {

namespace {
namespace http = lgal::http;

esp_err_t get_state(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    lgal::Json j;
    j.obj();
    write_probe(j, probe::status());
    write_temperature(j, temperature::status());
    j.end();
    return http::send_json(req, j.c_str());
}
}  // namespace

esp_err_t register_handlers(httpd_handle_t server) {
    if (!server) return ESP_ERR_INVALID_STATE;
    http::route(server, "/api/v1/meter/state", HTTP_GET, get_state);
    return ESP_OK;
}

}  // namespace meter::api
