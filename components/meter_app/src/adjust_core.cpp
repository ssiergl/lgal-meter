// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/adjust_core.h"

#include <cmath>
#include <iterator>

#include "meter/config_core.h"

namespace meter::adjust {

namespace {
constexpr ErrorText kTooFar = {"too_far", "The sensor is more than 5 °C off"};
constexpr ErrorText kTooClose = {"too_close", "The points are less than 10 °C apart"};
constexpr ErrorText kNoLine = {"points_differ", "The points do not fit together"};

constexpr float kRounding = 0.001f;  // the values have two decimals, exactly 10 K apart is enough

float slope(const Adjustment& a) {
    return (a.points[1].actual - a.points[0].actual) / (a.points[1].measured - a.points[0].measured);
}

bool number(const lgal::JsonValue& v, float* out) {
    int64_t hundredths = 0;
    if (!v.get_decimal(100, &hundredths)) return false;
    *out = static_cast<float>(hundredths) / 100;
    return true;
}

bool possible(const Point& p) { return p.actual >= config::kMinCelsius && p.actual <= config::kMaxCelsius; }
}  // namespace

float Adjustment::apply(float measured) const {
    if (!count) return measured;
    return points[0].actual + (measured - points[0].measured) * (count == 2 ? slope(*this) : 1);
}

const ErrorText* refused(const Adjustment& a) {
    for (int i = 0; i < a.count; ++i)
        if (!(std::fabs(a.points[i].actual - a.points[i].measured) <= kMaxOffset + kRounding)) return &kTooFar;
    if (a.count < 2) return nullptr;
    if (!(std::fabs(a.points[1].measured - a.points[0].measured) >= kMinDistance - kRounding)) return &kTooClose;
    return std::fabs(slope(a) - 1) <= kMaxTurn ? nullptr : &kNoLine;
}

bool valid(const Adjustment& a) {
    if (a.count > std::size(a.points)) return false;
    for (int i = 0; i < a.count; ++i)
        if (!possible(a.points[i])) return false;
    return !refused(a);
}

bool parse(const lgal::JsonValue& v, Adjustment* out, const char** field) {
    Adjustment a;
    *field = "points";
    const auto points = v["points"];
    if (points.type() != lgal::JsonType::Array || points.size() > static_cast<int>(std::size(a.points))) return false;
    for (int i = 0; i < points.size(); ++i) {
        Point& p = a.points[a.count++];
        if (!number(points[i]["measured"], &p.measured) || !number(points[i]["actual"], &p.actual) || !possible(p)) return false;
    }
    *field = nullptr;
    *out = a;
    return true;
}

void write(lgal::Json& j, const Adjustment& a) {
    if (a.utc) j.kv("adjusted_at", a.utc);
    else j.null("adjusted_at");
    j.arr("points");
    for (int i = 0; i < a.count; ++i)
        j.obj().kv("measured", static_cast<double>(a.points[i].measured), 2).kv("actual", static_cast<double>(a.points[i].actual), 2).end();
    j.end();
}

}  // namespace meter::adjust
