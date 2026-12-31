// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// REST interface of the history (docs/technical.md 8).

#include "esp_http_server.h"

namespace meter::history {

void register_handlers(httpd_handle_t server);

}  // namespace meter::history
