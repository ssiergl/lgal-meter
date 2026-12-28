// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Host stub: one task, run by the test; critical sections have nothing to keep out
#include <cstdint>
typedef int BaseType_t;
typedef uint32_t TickType_t;
typedef struct {} portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
#define pdPASS 1
#define pdMS_TO_TICKS(ms) (ms)
#define portTICK_PERIOD_MS 1
