// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <fcntl.h>
#include <unistd.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace melodee {

// Waits until a file's bytes, or a folder's names, are on the card itself and not only in the kernel's memory, where
// a hard reboot loses them for half a minute after a write. It can wait on a slow card: never the audio or MIDI thread.
inline bool reach_card(const std::string& path) {
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    const bool ok = ::fsync(fd) == 0;
    ::close(fd);
    return ok;
}

// hdslaveOS: has the card begin with a file's bytes, without waiting for them: a wait later finds less left to write.
inline void begin_write(const std::string& path) {
#if defined(__linux__)
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return;
    ::sync_file_range(fd, 0, 0, SYNC_FILE_RANGE_WRITE);
    ::close(fd);
#endif
}

// hdslaveOS: the same for many files with one wait: all that is written to the card `folder` lies on while this is open.
// wait() says whether every byte of it got there; made before the files are, as it tells of what failed since.
class CardWait {
public:
    explicit CardWait(const std::string& folder) : fd(::open(folder.c_str(), O_RDONLY | O_CLOEXEC)) {}
    CardWait(const CardWait&) = delete;
    CardWait& operator=(const CardWait&) = delete;
    ~CardWait() { if (fd >= 0) ::close(fd); }
    bool wait() const {
#if defined(__linux__)
        return fd >= 0 && ::syncfs(fd) == 0;
#else
        ::sync();
        return fd >= 0;
#endif
    }
private:
    int fd;
};

// Written beside, then put in place: a pulled card or a power cut never leaves half a file. It keeps the permissions
// of the file it replaces (the stock app's are 0644; the app's own umask would make 0600), a new one gets 0644.
// `through`: on the card before this returns, so a reboot right after finds the old file or the new one, never an
// empty one (reach_card()). hdslaveOS: `when`: the date it gets, where that is not now.
inline bool write_whole(const std::string& path, const void* data, size_t size, bool through = false,
                        std::filesystem::file_time_type when = std::filesystem::file_time_type::max()) {
    namespace fs = std::filesystem;
    std::error_code error;
    const auto temporary = path + ".new";
    const auto was = fs::status(path, error);
    const auto mode = error || !fs::exists(was) ? fs::perms(0644) : was.permissions();
    error.clear();
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(static_cast<const char*>(data), std::streamsize(size));
        file.close();
        if (!file) { fs::remove(temporary, error); return false; }
    }
    fs::permissions(temporary, mode, error);
    if (when != fs::file_time_type::max()) fs::last_write_time(temporary, when, error);
    error.clear();
    if (through && !reach_card(temporary)) { fs::remove(temporary, error); return false; }
    fs::rename(temporary, path, error);
    if (error) return false;
    if (through) reach_card(fs::path(path).parent_path().string()); // the name; the bytes are there already
    return true;
}

} // namespace melodee
