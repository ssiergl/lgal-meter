// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/history_api.h"

#include <ctime>

#include "lgal/http.h"
#include "lgal/json.h"
#include "meter/history.h"

namespace meter::history {

namespace {
namespace http = lgal::http;

// Those of this time, one after the other, until f returns false
template <typename F>
void each(int64_t from, int64_t to, F f) {
    for (int64_t day = from / kDay; day * kDay < to; ++day) {
        for (const Entry& e : values(day)) {
            int minute = 0;
            Values v;
            if (!unpack(e, &minute, &v)) continue;
            const int64_t utc = day * kDay + minute * 60;
            if (utc >= from && utc < to && !f(utc, v)) return;
        }
    }
}

// ?from=…&to=… in seconds (UTC), &step=… in minutes
bool read_range(httpd_req_t* req, int64_t step, Range* out) {
    int64_t from = 0, to = 0;
    if (!http::query_int(req, "from", &from) || !http::query_int(req, "to", &to)) {
        http::send_error(req, "400 Bad Request", "invalid_param", "from and to required");
        return false;
    }
    if (!http::optional_int(req, "step", 1, 1440, &step)) return false;
    if (make_range(from, to, step, out)) return true;
    http::send_error(req, "400 Bad Request", "invalid_param", "from before to, at most 400 steps");
    return false;
}

esp_err_t get_history(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    Range r;
    if (!read_range(req, 5, &r)) return ESP_OK;
    Chart chart(r);
    each(r.from, r.to(), [&chart](int64_t utc, const Values& v) {
        chart.add(utc, v);
        return true;
    });
    lgal::Json j;
    j.obj().kv("keep_days", kKeepDays);
    chart.write(j);
    j.end();
    return http::send_json(req, j.c_str());
}

esp_err_t get_csv(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    Range r;
    if (!read_range(req, 1440, &r)) return ESP_OK;  // it has every minute, whatever the step
    httpd_resp_set_type(req, "text/csv; charset=utf-8");
    httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=\"lgal-meter.csv\"");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    std::string part = kCsvHead;
    bool ok = true;
    const auto send = [&] {
        ok = ok && httpd_resp_send_chunk(req, part.data(), static_cast<ssize_t>(part.size())) == ESP_OK;
        part.clear();
    };
    each(r.from, r.to(), [&](int64_t utc, const Values& v) {
        const time_t t = utc;
        struct tm local {};
        localtime_r(&t, &local);
        part += csv(utc, local, v);
        if (part.size() > 4096) send();
        return ok;
    });
    if (!part.empty()) send();
    return ok ? httpd_resp_send_chunk(req, nullptr, 0) : ESP_FAIL;
}

// Everything is optional: from=…&to=… in seconds (UTC), &kind=alarm, &limit=…, &offset=…
esp_err_t get_events(httpd_req_t* req) {
    if (!http::authorize(req)) return ESP_OK;
    Query q;
    const auto kind = [&q](const char* s) {
        q.topic.emplace();
        return parse_topic(s, &*q.topic);
    };
    if (!http::optional_int(req, "from", 0, UINT32_MAX, &q.from) || !http::optional_int(req, "to", 0, UINT32_MAX, &q.to) ||
        !http::optional_word(req, "kind", "alarm, calibration, settings, system", kind) || !http::optional_int(req, "limit", 1, 200, &q.max) ||
        !http::optional_int(req, "offset", 0, UINT32_MAX, &q.skip))
        return ESP_OK;
    ++q.max;  // to see whether there are more
    std::vector<Event> found = events(q);
    const bool more = found.size() == q.max;
    if (more) found.pop_back();
    lgal::Json j;
    j.obj().kv("more", more).arr("events");
    for (const Event& e : found) {
        j.obj().kv("utc", e.utc).kv("kind", topic_name(topic_of(e.code))).kv("code", e.code).kv("what", e.what).kv("by", by_name(e.by)).end();
    }
    j.end().end();
    return http::send_json(req, j.c_str());
}
}  // namespace

void register_handlers(httpd_handle_t server) {
    http::route(server, "/api/v1/meter/history", HTTP_GET, get_history);
    http::route(server, "/api/v1/meter/history.csv", HTTP_GET, get_csv);
    http::route(server, "/api/v1/meter/events", HTTP_GET, get_events);
}

}  // namespace meter::history
