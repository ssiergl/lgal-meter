// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The meter in Home Assistant, over MQTT (ha_core.h).

#include "lgal/ha.h"

namespace meter::ha {

lgal::ha::Device device();  // for lgal::start::mqtt()

}  // namespace meter::ha
