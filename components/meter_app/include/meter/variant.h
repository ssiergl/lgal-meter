// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Which of the three devices this one is (docs/technical.md 6.9). The firmware is the same for all of them:
// tools/provision.py --kind stores it in the factory partition, and can change it later.

#include <cstdint>
#include <string_view>

#include "meter/ezo_core.h"

namespace meter {

enum class Variant : uint8_t {
    Unknown,  // none is stored: works with the EZO that it finds
    Ph,
    Ec,
    Temp,     // there is no EZO
};

// From its id in CONFIG_LGAL_DEVICE_KINDS
constexpr Variant variant_of(std::string_view kind) {
    if (kind == "ph") return Variant::Ph;
    if (kind == "ec") return Variant::Ec;
    if (kind == "temp") return Variant::Temp;
    return Variant::Unknown;
}

// Is this the EZO for it?
constexpr bool fits(Variant v, ezo::Kind kind) {
    switch (v) {
        case Variant::Ph: return kind == ezo::Kind::Ph;
        case Variant::Ec: return kind == ezo::Kind::Ec;
        case Variant::Temp: return false;
        case Variant::Unknown: break;
    }
    return kind == ezo::Kind::Ph || kind == ezo::Kind::Ec;
}

Variant variant();  // of this device, any task

}  // namespace meter
