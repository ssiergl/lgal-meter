// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Host stub: the test remembers the task and lets the simulated time pass in vTaskDelay(), one
// tick is 1 ms
#include "freertos/FreeRTOS.h"
typedef void (*TaskFunction_t)(void*);
typedef struct tskTaskControlBlock* TaskHandle_t;
BaseType_t xTaskCreate(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, int priority, void* handle);
void vTaskDelay(TickType_t ticks);
TickType_t xTaskGetTickCount();
