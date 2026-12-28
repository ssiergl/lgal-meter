// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/ezo_core.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace meter::ezo {

namespace {
constexpr bool digit(char c) { return c >= '0' && c <= '9'; }

// A decimal number with an optional space and sign in front (some answers have a space there).
// strtof() alone would also take "nan", "inf" and hex numbers. Returns its end or nullptr.
const char* number(const char* s, float* out) {
    while (*s == ' ') ++s;
    const char* p = *s == '-' ? s + 1 : s;
    if (!digit(*p)) return nullptr;
    while (digit(*p)) ++p;
    if (*p == '.' && digit(p[1]))
        for (++p; digit(*p);) ++p;
    char* end = nullptr;
    *out = std::strtof(s, &end);
    return end == p && std::isfinite(*out) ? p : nullptr;
}
}  // namespace

const char* LineReader::feed(uint8_t c) {
    if (c != '\r') {
        if (c < ' ' || c > '~' || len_ == kMaxLine) bad_ = true;
        else buf_[len_++] = static_cast<char>(c);
        return nullptr;
    }
    buf_[len_] = '\0';
    const bool usable = len_ && !bad_;
    clear();
    return usable ? buf_ : nullptr;
}

Line classify(const char* line) {
    if (*line == '?') return Line::Answer;
    if (*line != '*') return Line::Data;
    if (!strcasecmp(line, "*OK")) return Line::Ok;
    if (!strcasecmp(line, "*ER")) return Line::Error;
    if (!strcasecmp(line, "*RS") || !strcasecmp(line, "*RE")) return Line::Started;
    return Line::Code;
}

const char* values(const char* line, const char* name) {
    if (*line != '?') return nullptr;
    ++line;
    if (*line == ',') ++line;  // "?,O,EC" in the data sheet of the EZO EC
    const size_t n = std::strlen(name);
    if (strncasecmp(line, name, n) != 0 || line[n] != ',') return nullptr;
    return line + n + 1;
}

bool numbers(const char* s, float* out, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (i && *s++ != ',') return false;
        if (!(s = number(s, &out[i]))) return false;
    }
    return *s == '\0';
}

bool listed(const char* list, const char* name) {
    const size_t n = std::strlen(name);
    for (;;) {
        const size_t len = std::strcspn(list, ",");
        if (len == n && strncasecmp(list, name, n) == 0) return true;
        if (!list[len]) return false;
        list += len + 1;
    }
}

const char* kind_name(Kind k) {
    switch (k) {
        case Kind::None: return nullptr;
        case Kind::Ph: return "ph";
        case Kind::Ec: return "ec";
        case Kind::Other: return "other";
    }
    return nullptr;
}

bool parse_info(const char* values, Info* out) {
    const char* comma = std::strchr(values, ',');
    if (!comma || comma == values) return false;
    const size_t len = std::strlen(comma + 1);
    if (!len || len >= sizeof(out->firmware)) return false;
    const size_t n = static_cast<size_t>(comma - values);
    const auto is = [&](const char* name) { return n == std::strlen(name) && strncasecmp(values, name, n) == 0; };
    out->kind = is("pH") ? Kind::Ph : is("EC") ? Kind::Ec : Kind::Other;
    std::memcpy(out->firmware, comma + 1, len + 1);
    return true;
}

}  // namespace meter::ezo
