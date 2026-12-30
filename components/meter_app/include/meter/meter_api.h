// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// REST API of the meter, with sign-in:
//
//   GET      /api/v1/meter/state    current readings with their state (state_json.h)
//   GET      /api/v1/meter/probe    slope or cell constant and the last calibrations (state_json.h)
//   GET/PUT  /api/v1/meter/config   settings (config_core.h); PUT changes the members that are given
//   GET/POST /api/v1/meter/cal      calibration (cal_json.h): how far it is, and the next action
//
// The status message of the WebSocket (lgal/ws.h) has the members of .../state, and .../cal as "cal".

#include "esp_err.h"
#include "esp_http_server.h"

namespace meter::api {

esp_err_t register_handlers(httpd_handle_t server);

}  // namespace meter::api
