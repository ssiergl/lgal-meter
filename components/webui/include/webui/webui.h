// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Web UI: the pages of the meter are in www/, the frame around them in components/lgal_core/www/. The core
// packs both into the firmware and serves them (lgal/webfiles.h).

namespace webui {

// The meter's texts for the pages of the core (login, setup, maintenance)
void add_texts();

}  // namespace webui
