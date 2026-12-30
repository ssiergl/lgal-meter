// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/variant.h"

#include "lgal/device.h"
#include "lgal/device_name.h"
#include "sdkconfig.h"

namespace meter {

namespace {
constexpr bool listed(std::string_view kind) {
    return !lgal::devname::kind_text(CONFIG_LGAL_DEVICE_KINDS, kind).empty();
}
static_assert(listed("ph") && listed("ec") && listed("temp"),
              "CONFIG_LGAL_DEVICE_KINDS has to list ph, ec and temp (sdkconfig.defaults). An old sdkconfig in the "
              "build directory does not: delete it");
}  // namespace

Variant variant() { return variant_of(lgal::device::kind()); }

}  // namespace meter
