// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: a card that fails, for the tests that include it: a folder that cannot be read to its end, bytes that do not
// reach it, or only slowly. In one source of a program: it stands in for fsync(), syncfs(), sync_file_range(), read() and
// readdir().
#pragma once
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <string>
#include <sys/syscall.h>
#include <unistd.h>

// While one lives: how often the card was waited for, how many files it was given before that, and what fails.
struct CardFault {
    CardFault() { now().store(this); }
    ~CardFault() { now().store(nullptr); }
    std::string folder;             // cannot be read past its first file,
    std::atomic<unsigned> times {~0u}; // so many times: then it can
    std::string file;               // cannot be read
    std::atomic<bool> lost {false}; // nothing written reaches the card
    std::atomic<unsigned> slow {0}; // milliseconds each wait takes
    std::string counted;            // how often this file is read
    unsigned reads() const { return seen; }
    unsigned waits() const { return waited; }
    unsigned given() const { return first; } // before the first wait
    unsigned hits() const { return failed; }
    static std::atomic<CardFault*>& now() { static std::atomic<CardFault*> fault {nullptr}; return fault; }

    int wait(long call, int fd) {
        if (!waited++) first.store(begun);
        if (slow) ::usleep(slow * 1000);
        if (!lost) return int(::syscall(call, fd));
        errno = EIO;
        return -1;
    }
    bool ends(DIR* dir) { // whether this read of it is past its first file
        if (folder.empty() || named(dirfd(dir)) != folder) return false;
        std::lock_guard<std::mutex> held(lock);
        if (!times || !read[dir]) return false;
        read.erase(dir);
        --times;
        ++failed;
        return true;
    }
    void begin() { ++begun; }
    bool dead(int fd) { // whether a read of it fails
        if (!counted.empty() && named(fd) == counted) ++seen;
        if (file.empty() || named(fd) != file) return false;
        ++failed;
        return true;
    }
    static std::string named(int fd) {
        char name[4096];
        const auto link = "/proc/self/fd/" + std::to_string(fd);
        const auto n = ::readlink(link.c_str(), name, sizeof(name));
        return {name, size_t(n < 0 ? 0 : n)};
    }
    void gave(DIR* dir, const dirent* entry) {
        if (folder.empty() || !entry || entry->d_name[0] == '.') return;
        std::lock_guard<std::mutex> held(lock);
        ++read[dir];
    }
private:
    std::atomic<unsigned> waited {0}, failed {0}, seen {0}, begun {0}, first {0};
    std::mutex lock;
    std::map<DIR*, unsigned> read;
};

extern "C" int fsync(int fd) {
    auto* fault = CardFault::now().load();
    return fault ? fault->wait(SYS_fsync, fd) : int(::syscall(SYS_fsync, fd));
}
extern "C" int syncfs(int fd) noexcept {
    auto* fault = CardFault::now().load();
    return fault ? fault->wait(SYS_syncfs, fd) : int(::syscall(SYS_syncfs, fd));
}
extern "C" int sync_file_range(int fd, off64_t from, off64_t bytes, unsigned flags) {
    if (auto* fault = CardFault::now().load(); fault && !from && !bytes && flags == SYNC_FILE_RANGE_WRITE) fault->begin();
    return int(::syscall(SYS_sync_file_range, fd, from, bytes, flags));
}
extern "C" ssize_t read(int fd, void* to, size_t bytes) {
    auto* fault = CardFault::now().load();
    if (fault && fault->dead(fd)) { errno = EIO; return -1; }
    return ::syscall(SYS_read, fd, to, bytes);
}
extern "C" struct dirent* readdir(DIR* dir) {
    static const auto real = reinterpret_cast<dirent* (*)(DIR*)>(::dlsym(RTLD_NEXT, "readdir"));
    auto* fault = CardFault::now().load();
    if (fault && fault->ends(dir)) { errno = EIO; return nullptr; }
    auto* entry = real(dir);
    if (fault) fault->gave(dir, entry);
    return entry;
}
