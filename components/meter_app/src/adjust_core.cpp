// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/adjust_core.h"

#include <cmath>

namespace meter::adjust {

bool valid(const Adjustment& a) { return std::fabs(a.offset) <= kMaxOffset; }

bool parse(const lgal::JsonValue& v, Adjustment* out) {
    const auto offset = v["offset"];
    Adjustment a;
    a.made = !offset.is_null();
    int64_t hundredths = 0;
    if (a.made && !offset.get_decimal(100, &hundredths)) return false;
    a.offset = static_cast<float>(hundredths) / 100;
    if (!valid(a)) return false;
    *out = a;
    return true;
}

void write(lgal::Json& j, const Adjustment& a) {
    if (a.utc) j.kv("adjusted_at", a.utc);
    else j.null("adjusted_at");
    if (a.made) j.kv("offset", static_cast<double>(a.offset), 2);
    else j.null("offset");
}

}  // namespace meter::adjust
