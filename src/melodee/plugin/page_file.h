// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/plugin/drum_map.h"
#include "melodee/plugin/plugin_pages.h"
#include <sample_host/page_file.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// A page file (docs/PLUGIN_PAGES.md): JSON naming a plug-in and the pages Melodee shows for it, from the card's
// Melodee/Plugin Pages folder, the plug-in's own package or Melodee's library (plugin/page_library.h). The format and
// its reader are the plug-in SDK's (sdk/sample-plugin-sdk, sample_host/page_file.h); resolving a file against a
// plug-in's parameters is Melodee's, below. The rack reads it at load (plugin/plugin_rack.cpp); a file that does not
// read or match is passed over for the next source. Plain C++, no JUCE: the host tests read it too.
namespace melodee {

using sample_host::PageFile;
using sample_host::PageFileParam;
using sample_host::PageFilePage;
using sample_host::PluginIdentity;
using sample_host::SkinControlSpec;
using sample_host::SkinKind;
using sample_host::SkinPageSpec;
using sample_host::SkinSpec;
using sample_host::page_file_matches;
using sample_host::read_page_file;
using sample_host::vst2_code;

// The file's pages as parameter indices (plugin_pages.h): `shown` the plug-in's parameters any page may show, `names`
// and `ids` every parameter's name and ID by index. A parameter the plug-in does not have is left out and said in
// `problems` (one line each); a page left empty is dropped by lay_out().
// The parameter `p` names, among `shown` (by ID when it gives one, else by name): its index, -1 none.
inline int find_param(const PageFileParam& p, const std::vector<int>& shown, const std::vector<std::string>& names,
                      const std::vector<std::string>& ids) {
    for (int s : shown) {
        size_t n = size_t(s);
        if (!p.id.empty() ? n < ids.size() && ids[n] == p.id : !p.name.empty() && n < names.size() && names[n] == p.name) return s;
    }
    return -1;
}

inline std::vector<PluginPage> resolve_page_file(const PageFile& file, const std::vector<int>& shown, const std::vector<std::string>& names,
                                                 const std::vector<std::string>& ids, std::vector<std::string>& problems) {
    auto lookup = [&](const PageFileParam& p) { return find_param(p, shown, names, ids); };
    auto missing = [&](const PageFileParam& p) {
        if (p.id.empty() && p.name.empty()) return;
        std::string line = "no parameter " + (p.id.empty() ? "\"" + p.name + "\"" : "with id " + p.id);
        if (std::find(problems.begin(), problems.end(), line) == problems.end()) problems.push_back(line);
    };
    std::vector<int> named;
    for (const auto& page : file.pages)
        for (const auto& p : page.params) {
            int i = lookup(p);
            if (i >= 0) named.push_back(i); else missing(p);
        }
    std::vector<PluginPage> out;
    for (const auto& page : file.pages) {
        PluginPage made;
        made.name = page.name;
        for (const auto& p : page.params)
            if (int i = lookup(p); i >= 0) { made.params.push_back(i); made.labels.push_back(p.label); }
        if (page.rest)
            for (int s : shown)
                if (std::find(named.begin(), named.end(), s) == named.end()) { made.params.push_back(s); made.labels.push_back(""); }
        made.picture = page.picture;
        for (const auto& part : page.parts) {
            int i = lookup(part);
            if (i < 0) missing(part);
            made.picture_params.push_back(i);
        }
        out.push_back(std::move(made));
    }
    return out;
}

} // namespace melodee
