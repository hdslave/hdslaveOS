// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: a card that fails, for the tests that include it: a folder that cannot be read to its end, bytes that do not
// reach it, or only slowly. In one source of a program: it stands in for fsync(), syncfs() and readdir().
#pragma once
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <dirent.h>
#include <dlfcn.h>
#include <map>
#include <mutex>
#include <string>
#include <sys/syscall.h>
#include <unistd.h>

// While one lives: how often the card was waited for, and what fails.
struct CardFault {
    CardFault() { now().store(this); }
    ~CardFault() { now().store(nullptr); }
    std::string folder;             // cannot be read past its first file
    std::atomic<bool> lost {false}; // nothing written reaches the card
    std::atomic<unsigned> slow {0}; // milliseconds each wait takes
    unsigned waits() const { return waited; }
    unsigned hits() const { return failed; }
    static std::atomic<CardFault*>& now() { static std::atomic<CardFault*> fault {nullptr}; return fault; }

    int wait(long call, int fd) {
        ++waited;
        if (slow) ::usleep(slow * 1000);
        if (!lost) return int(::syscall(call, fd));
        errno = EIO;
        return -1;
    }
    bool ends(DIR* dir) { // whether this read of it is past its first file
        if (folder.empty()) return false;
        char name[4096];
        const auto link = "/proc/self/fd/" + std::to_string(dirfd(dir));
        const auto n = ::readlink(link.c_str(), name, sizeof(name));
        if (n < 0 || std::string(name, size_t(n)) != folder) return false;
        std::lock_guard<std::mutex> held(lock);
        if (!read[dir]) return false;
        read.erase(dir);
        ++failed;
        return true;
    }
    void gave(DIR* dir, const dirent* entry) {
        if (folder.empty() || !entry || entry->d_name[0] == '.') return;
        std::lock_guard<std::mutex> held(lock);
        ++read[dir];
    }
private:
    std::atomic<unsigned> waited {0}, failed {0};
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
extern "C" struct dirent* readdir(DIR* dir) {
    static const auto real = reinterpret_cast<dirent* (*)(DIR*)>(::dlsym(RTLD_NEXT, "readdir"));
    auto* fault = CardFault::now().load();
    if (fault && fault->ends(dir)) { errno = EIO; return nullptr; }
    auto* entry = real(dir);
    if (fault) fault->gave(dir, entry);
    return entry;
}
