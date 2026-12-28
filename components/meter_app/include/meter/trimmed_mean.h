// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Mean of the last values without the lowest and the highest quarter, so that a single disturbed
// value does not show. Host-tested (tests/host/test_temperature.cpp).

namespace meter {

class TrimmedMean {
public:
    static constexpr int kSize = 8;

    void add(float v) {
        ring_[next_] = v;
        next_ = (next_ + 1) % kSize;
        if (count_ < kSize) ++count_;
    }
    void clear() { count_ = next_ = 0; }
    int count() const { return count_; }

    float value() const {  // 0 without values
        if (!count_) return 0;
        float sorted[kSize];
        for (int i = 0; i < count_; ++i) {  // for so few values GCC warns about std::sort without reason
            int at = i;
            for (; at > 0 && sorted[at - 1] > ring_[i]; --at) sorted[at] = sorted[at - 1];
            sorted[at] = ring_[i];
        }
        const int cut = count_ / 4;
        float sum = 0;
        for (int i = cut; i < count_ - cut; ++i) sum += sorted[i];
        return sum / static_cast<float>(count_ - 2 * cut);
    }

private:
    float ring_[kSize] = {};
    int count_ = 0, next_ = 0;
};

}  // namespace meter
