// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: a save, or a project's copy, cut off at every step it takes on the card (user_presets.cpp, mode prints-cut):
// after each, the folder of the project it writes is kept as four accidents would leave it.
#pragma once
#include "card_fault.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

struct CutOff {
    enum How {
        Killed, // the app gone: the files as they are
        Naming, // so between the names that say the copies are whole: every second one still has the one before
        Pulled, // the power gone: half of each file no wait has seen to the card
        Names,  // and the folders as the last wait for everything found them
    };
    struct File { std::string at; std::filesystem::path held; ino_t is; uintmax_t size; }; // at: beside the project's file; held "": a folder
    using Files = std::map<std::string, std::string>; // what each holds
    std::filesystem::path projects, into; // where it is, and where each card goes: a folder of its own
    std::string name;
    std::vector<std::filesystem::path> cards;

    static std::vector<File> list(const std::filesystem::path& folder, const std::string& name) {
        std::vector<File> out;
        const auto add = [&](const std::filesystem::directory_entry& e, const std::string& at) {
            struct stat is {};
            if (e.is_directory() || ::stat(e.path().c_str(), &is)) out.push_back({at, {}, 0, 0});
            else out.push_back({at, e.path(), is.st_ino, uintmax_t(is.st_size)});
        };
        for (const auto& e : std::filesystem::directory_iterator(folder)) {
            const auto its = e.path().filename().string();
            if (its.compare(0, name.size(), name) || its.size() == name.size() || (its[name.size()] != '.' && its[name.size()] != ' ')) continue;
            add(e, its);
            if (e.is_directory()) for (const auto& inner : std::filesystem::directory_iterator(e.path())) add(inner, its + "/" + inner.path().filename().string());
        }
        return out;
    }
    static std::string holds(const std::filesystem::path& file) {
        std::ifstream in(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }
    static Files files(const std::filesystem::path& folder, const std::string& name) {
        Files out;
        for (const auto& f : list(folder, name)) if (!f.held.empty()) out[f.at] = holds(f.held);
        return out;
    }

    void look(const CardFault& fault) {
        const auto now = list(projects, name);
        if (fault.waits_for_all != waits) { // each file as it was found then (or as this began), whatever happens to its name
            waits = fault.waits_for_all;
            found.clear();
            for (auto f : now) {
                if (f.at.find('/') == std::string::npos) continue;
                const auto link = into / ("held " + std::to_string(++links));
                std::filesystem::create_directories(into);
                if (!f.held.empty()) { std::filesystem::create_hard_link(f.held, link); f.held = link; }
                found.push_back(f);
            }
        }
        const auto half = [&](std::vector<File> files) {
            for (auto& f : files) if (!f.held.empty() && fault.loose.count(f.is)) f.size /= 2;
            return files;
        };
        keep(now);
        auto naming = now;
        unsigned turn = 0;
        for (auto& f : naming) if (f.at.size() > 8 && !f.at.compare(f.at.size() - 8, 8, ".copying") && ++turn % 2) f.at += ".part";
        if (turn && named == ~0u) named = waits;
        if (turn && named == waits) keep(naming); // until the wait for those names
        keep(half(now));
        auto names = found;
        for (const auto& f : now) if (f.at.find('/') == std::string::npos) names.push_back(f);
        keep(half(names));
    }

private:
    std::vector<File> found;
    std::map<std::pair<ino_t, uintmax_t>, std::filesystem::path> copies; // what each file held at each length, written once: the cards link to it
    std::set<std::string> seen;
    unsigned waits = ~0u, links = 0, named = ~0u;
    void keep(const std::vector<File>& files) {
        std::set<std::string> said;
        for (const auto& f : files) said.insert(f.at + "|" + std::to_string(f.is) + "|" + std::to_string(f.size));
        std::string key;
        for (const auto& s : said) key += s + "\n";
        if (!seen.insert(key).second) return;
        const auto card = into / std::to_string(cards.size());
        std::filesystem::create_directories(card);
        for (const auto& f : files) if (f.held.empty()) std::filesystem::create_directories(card / f.at);
        for (const auto& f : files) {
            if (f.held.empty()) continue;
            auto& copy = copies[{f.is, f.size}];
            if (copy.empty()) {
                const auto number = std::to_string(++links);
                std::filesystem::create_hard_link(f.held, into / ("kept " + number)); // so no other file ever gets its number
                auto bytes = holds(f.held);
                bytes.resize(std::min<size_t>(bytes.size(), size_t(f.size)));
                copy = into / ("copy " + number);
                std::ofstream(copy, std::ios::binary) << bytes;
            }
            std::filesystem::create_directories((card / f.at).parent_path());
            std::filesystem::create_hard_link(copy, card / f.at);
        }
        cards.push_back(card);
    }
};
