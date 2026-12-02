// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <cctype>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

// The name the stock app gives the new sample of an edit (Normalize "-Normalized", Resample Pad "-Flattened"; app_profile
// stock_sample_mode; sample-purist reference/session-1/FINDINGS.md, "Chop, Normalize and Flatten"): the sample's name
// with the suffix after it, and while a file of that name is there (`taken`), "-001", "-002" ... after the suffix. A
// name that already ends with the suffix (and a number after it) is not given it again: "X-Normalized" normalized again
// is "X-Normalized-001", that one "X-Normalized-002". Characters a card refuses become "-"; the name stays within
// `most` characters. Empty: all thousand names taken.
namespace melodee {

inline std::string stock_edit_name(const std::string& name, const std::string& suffix, const std::function<bool(const std::string&)>& taken,
                                   size_t most = 63) {
    std::string base;
    for (char c : name) base += c && std::strchr("/\\:\"*?<>|", c) ? '-' : c;
    auto digit = [&](size_t at) { return std::isdigit(static_cast<unsigned char>(base[at])) != 0; };
    if (base.size() >= suffix.size() + 4 && base[base.size() - 4] == '-' && digit(base.size() - 3) && digit(base.size() - 2) && digit(base.size() - 1)
        && base.compare(base.size() - 4 - suffix.size(), suffix.size(), suffix) == 0)
        base.resize(base.size() - 4); // its "-001"
    if (base.size() >= suffix.size() && base.compare(base.size() - suffix.size(), suffix.size(), suffix) == 0) base.resize(base.size() - suffix.size());
    if (most > suffix.size() + 4) base = base.substr(0, most - suffix.size() - 4);
    if (base.empty()) base = "Sample";
    if (!taken(base + suffix)) return base + suffix;
    char number[8];
    for (unsigned n = 1; n < 1000; ++n) {
        std::snprintf(number, sizeof(number), "-%03u", n);
        if (!taken(base + suffix + number)) return base + suffix + number;
    }
    return {};
}

} // namespace melodee
