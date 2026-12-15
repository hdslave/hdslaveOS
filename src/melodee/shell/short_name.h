// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <cctype>
#include <string>

// A name in a cell too narrow for it, always something of it (Sequences, issue 165): whole; else in small letters after
// each word's first ("Verse 1"), the space before its number closed ("Verse2"); else its start and an ellipsis, the number or letter it ends on kept, so that VERSE 1
// and VERSE 2 stay apart ("Bri…2"). `fits(text)`: whether the cell has room for it.
namespace melodee {

template <class Fits>
std::string short_name(const std::string& name, Fits fits) {
    if (fits(name)) return name;
    std::string small = name;
    for (size_t n = 1; n < small.size(); ++n)
        if (std::isalnum(static_cast<unsigned char>(small[n - 1]))) small[n] = char(std::tolower(static_cast<unsigned char>(small[n])));
    if (fits(small)) return small;
    auto joint = [](char c) { return c == ' ' || c == '-'; };
    // What it ends on: a last word of one or two characters, or its one or two last digits.
    size_t tail = small.size();
    while (tail > 0 && small.size() - tail < 2 && std::isdigit(static_cast<unsigned char>(small[tail - 1]))) --tail;
    if (tail == small.size())
        for (size_t most = 1; most <= 2; ++most)
            if (small.size() > most + 1 && joint(small[small.size() - most - 1])) { tail = small.size() - most; break; }
    if (tail > 1 && tail < small.size() && joint(small[tail - 1]))
        if (const std::string closed = small.substr(0, tail - 1) + small.substr(tail); fits(closed)) return closed;
    for (const std::string& end : {small.substr(tail), std::string()})
        for (size_t keep = small.size() - end.size(); keep > (end.empty() ? 0u : 1u); --keep) {
            if (joint(small[keep - 1])) continue;
            const std::string cut = small.substr(0, keep) + "\xe2\x80\xa6" + end;
            if (fits(cut)) return cut;
        }
    return small.substr(0, 1);
}

} // namespace melodee
