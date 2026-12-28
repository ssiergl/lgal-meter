// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/meter_api.h"

#include <string>

#include "lgal/events.h"
#include "lgal/http.h"
#include "lgal/json.h"
#include "meter/config.h"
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

esp_err_t send_config(httpd_req_t* req) {
    lgal::Json j;
    j.obj();
    config::write(j, config::get());
    j.end();
    return http::send_json(req, j.c_str());
}

esp_err_t get_config(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    return send_config(req);
}

esp_err_t put_config(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    std::string body;
    lgal::JsonReader doc;
    lgal::JsonToken tok[16];
    if (!http::read_json(req, 256, &body, &doc, tok, 16)) return ESP_OK;
    config::Config c = config::get();
    const char* field = nullptr;
    if (!config::parse(doc.root(), &c, &field)) return http::send_error(req, "400 Bad Request", "invalid_param", field);
    if (const esp_err_t err = config::set(c); err != ESP_OK)
        return http::send_error(req, "500 Internal Server Error", "storage_failed", esp_err_to_name(err));
    lgal::events::note("settings", req);
    return send_config(req);
}
}  // namespace

esp_err_t register_handlers(httpd_handle_t server) {
    if (!server) return ESP_ERR_INVALID_STATE;
    http::route(server, "/api/v1/meter/state", HTTP_GET, get_state);
    http::route(server, "/api/v1/meter/config", HTTP_GET, get_config);
    http::route(server, "/api/v1/meter/config", HTTP_PUT, put_config);
    return ESP_OK;
}

}  // namespace meter::api
