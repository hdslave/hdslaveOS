// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "melodee/model/audio_track.h"
#include "melodee/model/print.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

// hdslaveOS: the takes in "<project> Audio" and the prints in "<project> Prints". A take is the player's only copy of what
// was recorded; a print can be the last of a sound whose sample is gone. The rules for both, whoever touches a folder:
//
// 1. Nothing goes that anything names: a project's file, the open project, its undo, a recording on its way. A take is
//    removed only as its project is opened (one that project does not name; no undo can bring it back then), and only if
//    that project was saved since the take was made (surely_older()): else another project may have been saved with it that
//    could not copy it. It goes too with a project the player deletes (not while the open one has a file nowhere else: "In
//    use"), and where an import's takes waited, as the next import comes. SAVE, SAVE AS and REPLACE remove none. In doubt it
//    stays: a file too many costs room, one too few a recording.
// 2. A file is a project's own by where it is known to be (FilePlaces), never by its name alone: "Take 001.wav" in
//    another folder is another recording. The open project keeps every folder each of its files is whole in: its own, the
//    one it was saved from, both. It plays a take from its own folder when it is there, else from the other. That is asked
//    again when a save ends (a nearer one waits for the transport to stop) and when any project is renamed or deleted.
// 3. A recording goes into the folder of the project as it surely is on the card: while SAVE AS is on its way, the one it
//    was opened from. It is written as "<name>.part" and named once whole. Its number is new to the session and free in both
//    folders. It lands in the project that was open when it began, however the save ends; the next save brings it along.
//    Until it has landed that project is not left, nor may one asked for before it still come in ("Still writing", "Still
//    loading"). Neither outlives its cause: a take armed that has not begun is none yet (it is disarmed as the project is
//    left, or as the one it was to lie beside is renamed, moved or deleted), and every load hands back its end, a refused
//    one too (ProjectStore::hand()).
// 4. A save brings every file its project names that is not known to be in its folder (BroughtFile), from where it is
//    known to be. First all of them are copied beside, under names of their own that end in ".part". Once every one is whole
//    and on the card, each gets the name of a whole copy (copying_name()), and once those are on the card the project's file
//    is written. Only then is each put in its place. So until that file is there the folder is as it was, and a refused save
//    leaves nothing behind. Cut off in between, they are put in place as the project is opened: their names say which file
//    they belong to (what is in the way is set aside then, as in 6, unless it is the same). A ".part" is never put in place.
//    Cut off before the file of a new project was there, its copies go when the project list is read, and the name is free.
//    DUPLICATE goes the same way.
// 5. A needed one that cannot be copied: over another project (REPLACE) the save is refused and that project stays whole.
//    Else the project is saved, the player is told ("1 take not copied") and it stays to be saved; it plays the take from
//    where it is, and each later save tries again. One only an undo needs is tried, not told.
// 6. A copy goes over a file there only when that is a replaced project's, whose own file is gone by then, or a print of
//    ours that no project names. Any other take or print of that name is set aside ("Replaced take 1.wav"), or, if it
//    cannot be, the copy did not come (5). So is a replaced project's take where this one's own did not come: it is never
//    played for it. (A print says itself whose it is, core's model/print.h.)
namespace melodee {

// Where the open project's takes and prints are whole: each file's folders, by its name.
class FilePlaces {
public:
    void clear() { at.clear(); ++changes; }
    void made(const std::string& name, const std::string& folder) { at[name] = {folder}; ++changes; } // a new file
    void add(const std::string& name, const std::string& folder) {
        auto& folders = at[name];
        if (std::find(folders.begin(), folders.end(), folder) == folders.end()) folders.push_back(folder);
        ++changes;
    }
    // The folders it is in; of one never heard of, `own`.
    std::vector<std::string> of(const std::string& name, const std::string& own) const {
        const auto found = at.find(name);
        return found != at.end() && !found->second.empty() ? found->second : own.empty() ? std::vector<std::string> {} : std::vector<std::string> {own};
    }
    // The one to play it from: `own` if it is there.
    std::string from(const std::string& name, const std::string& own) const {
        const auto found = at.find(name);
        if (found == at.end() || found->second.empty() || has(name, own)) return own;
        return found->second.front();
    }
    bool has(const std::string& name, const std::string& folder) const {
        const auto found = at.find(name);
        return found != at.end() && std::find(found->second.begin(), found->second.end(), folder) != found->second.end();
    }
    // A project renamed or moved, and one deleted (its files' places in it forgotten).
    void moved(const std::string& from, const std::string& to) {
        for (auto& [name, folders] : at) for (auto& f : folders) f = follow(f, from, to);
        ++changes;
    }
    void gone(const std::string& project) {
        for (auto& [name, folders] : at)
            folders.erase(std::remove_if(folders.begin(), folders.end(), [&](const std::string& f) { return in(f, project); }), folders.end());
        ++changes;
    }
    // Whether `project`'s folders hold the only one of a file that is `asked` for by its name.
    template <typename F> bool only_in(const std::string& project, F&& asked) const {
        for (const auto& [name, folders] : at)
            if (!folders.empty() && std::all_of(folders.begin(), folders.end(), [&](const std::string& f) { return in(f, project); }) && asked(name)) return true;
        return false;
    }
    const std::map<std::string, std::vector<std::string>>& all() const { return at; }
    uint32_t changes = 0; // counts up with each change

    static bool in(const std::string& folder, const std::string& project) { return folder == audio_folder(project) || folder == prints_folder(project); }
    static std::string follow(const std::string& folder, const std::string& from, const std::string& to) {
        return folder == audio_folder(from) ? audio_folder(to) : folder == prints_folder(from) ? prints_folder(to) : folder;
    }

private:
    std::map<std::string, std::vector<std::string>> at;
};

// A file a save brings into its project's folder, and the folders it is known to be whole in.
struct BroughtFile {
    std::string name;
    bool take = true;   // else a print
    bool needed = true; // the project's file names it: else only an undo does
    std::vector<std::string> from;
};

// The name a save's copy has once it is whole, until it is put in place: "Take 001.wav.1a2b3c4d.copying", the number the
// project file's own (file_mark()), which has them as its own once it is there; and while it is written: ".part" after that.
inline std::string copying_name(const std::string& name, uint32_t mark) {
    char tail[24];
    std::snprintf(tail, sizeof(tail), ".%08x.copying", unsigned(mark));
    return name + tail;
}
// What such a name is of, its number and whether the copy is whole; "" for any other name.
inline std::string copying_of(std::string name, uint32_t& mark, bool& whole) {
    constexpr size_t tail = 17; // ".1a2b3c4d.copying"
    whole = name.size() <= 5 || name.compare(name.size() - 5, 5, ".part");
    if (!whole) name.resize(name.size() - 5);
    if (name.size() <= tail || name.compare(name.size() - 8, 8, ".copying") || name[name.size() - tail] != '.') return {};
    mark = 0;
    for (size_t n = name.size() - tail + 1; n < name.size() - 8; ++n) {
        const char c = name[n];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return {};
        mark = mark * 16 + unsigned(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    return name.substr(0, name.size() - tail);
}
inline uint32_t file_mark(const std::vector<uint8_t>& bytes) { // FNV-1a
    uint32_t mark = 0x811c9dc5u;
    for (uint8_t b : bytes) mark = (mark ^ b) * 0x01000193u;
    return mark;
}

// The date of a take just made, or of one another project needs that could not be copied there: now, or its project's file's
// where that is later (the clock was set back since). So a take is dated before its project's file only if that was saved
// after it.
inline void date_as_new(const std::filesystem::path& take, const std::filesystem::path& project) {
    std::error_code error, none;
    auto now = std::filesystem::file_time_type::clock::now();
    if (const auto saved = std::filesystem::last_write_time(project, none); !none) now = std::max(now, saved);
    std::filesystem::last_write_time(take, now, error);
}
// Whether a take is surely from before `project`'s file was last saved. Not where a date cannot be read, the project's is
// still to come (the clock was set back), or the take's is from a clock that was never set.
inline bool surely_older(const std::filesystem::path& take, const std::filesystem::path& project) {
    constexpr int64_t melodee_began = 1735689600; // 2025: no take is older
    std::error_code a, b;
    const auto made = std::filesystem::last_write_time(take, a), saved = std::filesystem::last_write_time(project, b);
    const auto now = std::filesystem::file_time_type::clock::now();
    const auto since = [&](std::filesystem::file_time_type t) { // in seconds since 1970
        return int64_t(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch() + (t - now)).count());
    };
    return !a && !b && made < saved && saved <= now && since(made) >= melodee_began;
}

} // namespace melodee
