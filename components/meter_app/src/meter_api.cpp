// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/meter_api.h"

#include <string>

#include "lgal/events.h"
#include "lgal/http.h"
#include "lgal/json.h"
#include "lgal/timesync.h"
#include "lgal/ws.h"
#include "meter/adjust.h"
#include "meter/cal.h"
#include "meter/cal_json.h"
#include "meter/condition.h"
#include "meter/config.h"
#include "meter/history.h"
#include "meter/history_api.h"
#include "meter/readings.h"
#include "meter/state_json.h"

namespace meter::api {

namespace {
namespace http = lgal::http;

void write_state(lgal::Json& j) {
    const Readings r = readings();
    write_probe(j, r.probe, r.calibration, r.limits.probe);
    write_temperature(j, r.temperature, r.limits.temperature);
    write_alarms(j, alarms_of(r));
}

// The members of the meter in the status message of the WebSocket
void write_live(lgal::Json& j) {
    write_state(j);
    j.obj("cal");
    cal::write(j, cal::status());
    j.end();
}

esp_err_t get_state(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    lgal::Json j;
    j.obj();
    write_state(j);
    j.end();
    return http::send_json(req, j.c_str());
}

esp_err_t get_probe(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    lgal::Json j;
    j.obj();
    write_condition(j, probe::status(), condition::records());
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
    lgal::JsonToken tok[48];
    if (!http::read_json(req, 512, &body, &doc, tok, 48)) return ESP_OK;
    config::Config c = config::get();
    const char* field = nullptr;
    if (!config::parse(doc.root(), &c, &field)) return http::send_error(req, "400 Bad Request", "invalid_param", field);
    if (const esp_err_t err = config::set(c); err != ESP_OK)
        return http::send_error(req, "500 Internal Server Error", "storage_failed", esp_err_to_name(err));
    const bool limits = doc.root()["limits"].valid();
    if (limits) lgal::events::note("settings", req, history::kLimits);
    if (!limits || doc.root().size() > 1) lgal::events::note("settings", req, history::kMeasuring);
    return send_config(req);
}

esp_err_t send_cal(httpd_req_t* req) {
    lgal::Json j;
    j.obj();
    cal::write(j, cal::status());
    j.end();
    return http::send_json(req, j.c_str());
}

esp_err_t get_cal(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    return send_cal(req);
}

esp_err_t post_cal(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    std::string body;
    lgal::JsonReader doc;
    lgal::JsonToken tok[24];
    if (!http::read_json(req, 256, &body, &doc, tok, 24)) return ESP_OK;
    cal::Request r;
    r.water = config::get().water;
    const char* field = nullptr;
    if (!cal::parse(doc.root(), &r, &field)) return http::send_error(req, "400 Bad Request", "invalid_param", field);
    if (const cal::Error e = cal::request(r); e != cal::Error::None) {
        const cal::ErrorText t = cal::error_text(e);
        return http::send_error(req, cal::is_invalid(e) ? "400 Bad Request" : "409 Conflict", t.code, t.message);
    }
    return send_cal(req);
}

esp_err_t send_adjustment(httpd_req_t* req) {
    lgal::Json j;
    j.obj();
    adjust::write(j, adjust::get());
    j.end();
    return http::send_json(req, j.c_str());
}

esp_err_t get_adjustment(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    return send_adjustment(req);
}

esp_err_t post_adjustment(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    std::string body;
    lgal::JsonReader doc;
    lgal::JsonToken tok[24];
    if (!http::read_json(req, 256, &body, &doc, tok, 24)) return ESP_OK;
    adjust::Adjustment a;
    const char* field = nullptr;
    if (!adjust::parse(doc.root(), &a, &field)) return http::send_error(req, "400 Bad Request", "invalid_param", field);
    if (const adjust::ErrorText* e = adjust::refused(a)) return http::send_error(req, "409 Conflict", e->code, e->message);
    const auto time = lgal::timesync::status();
    if (a.count && time.valid) a.utc = time.utc;
    if (const esp_err_t err = adjust::set(a); err != ESP_OK)
        return http::send_error(req, "500 Internal Server Error", "storage_failed", esp_err_to_name(err));
    lgal::events::note(a.count ? "adjusted" : "unadjusted", req);
    return send_adjustment(req);
}
}  // namespace

esp_err_t register_handlers(httpd_handle_t server) {
    if (!server) return ESP_ERR_INVALID_STATE;
    http::route(server, "/api/v1/meter/state", HTTP_GET, get_state);
    http::route(server, "/api/v1/meter/probe", HTTP_GET, get_probe);
    http::route(server, "/api/v1/meter/config", HTTP_GET, get_config);
    http::route(server, "/api/v1/meter/config", HTTP_PUT, put_config);
    http::route(server, "/api/v1/meter/cal", HTTP_GET, get_cal);
    http::route(server, "/api/v1/meter/cal", HTTP_POST, post_cal);
    http::route(server, "/api/v1/meter/temp/cal", HTTP_GET, get_adjustment);
    http::route(server, "/api/v1/meter/temp/cal", HTTP_POST, post_adjustment);
    history::register_handlers(server);
    lgal::ws::set_status_writer(write_live);
    return ESP_OK;
}

}  // namespace meter::api
