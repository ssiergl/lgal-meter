// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Which values are beyond their limits right now (limits_core.h).

#include "meter/limits_core.h"

namespace meter::limits {

void update();    // regularly, only from the main loop
Status status();  // any task

}  // namespace meter::limits
