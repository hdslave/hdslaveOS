// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: a card that fails, for the tests that include it: a folder that cannot be read to its end, bytes that do not
// reach it, or only slowly, one with no room left, one that comes to a stop wherever it is asked to, and one looked at
// between any two steps. In one source of a program: it stands in for fsync(), syncfs(), sync_file_range(), read(),
// readdir(), write(), writev(), sendfile(), copy_file_range(), remove() and lstat().
#pragma once
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

// While one lives: how often the card was waited for, how many files it was given before that, and what fails.
struct CardFault {
    CardFault() { now().store(this); }
    ~CardFault() {
        release();
        now().store(nullptr);
        while (users()) ::usleep(100); // another thread is still at it
    }
    std::string folder;             // cannot be read past its first file,
    std::atomic<unsigned> times {~0u}; // so many times: then it can
    std::string file;               // cannot be read
    std::atomic<bool> lost {false}; // nothing written reaches the card
    std::atomic<unsigned> slow {0}; // milliseconds each wait takes
    std::string counted;            // how often this file is read
    std::string under;              // in this folder only
    std::atomic<int64_t> room {-1}; // so many bytes can be written yet (a file removed gives its own back), -1: as many as the card takes
    // The thread that does the card's work (card()) stops before its (n + 1)th flush, copy or look into a folder of takes
    // from now on, until release().
    void hold(int n) { left = n; armed = true; }
    bool holding() const { return held; }
    void release() { armed = false; while (held) ::usleep(100); }
    static std::atomic<int>& card() { static std::atomic<int> thread {0}; return thread; }
    void work() {
        if (!armed || int(::syscall(SYS_gettid)) != card() || left-- > 0) return;
        held = true;
        while (armed) ::usleep(100);
        held = false;
    }
    // Called before each thing the thread that does the card's work (card()) asks of it from now on; a file is copied in two
    // halves then. `loose`: the files with bytes that no wait has seen to the card yet; `waits_for_all`: the syncfs() so far.
    // Its waits are answered at once: what they are for is in these.
    std::function<void()> each;
    std::set<ino_t> loose;
    unsigned waits_for_all = 0;
    bool looks() const { return each && !looking && int(::syscall(SYS_gettid)) == card(); }
    void step() {
        if (!looks()) return;
        looking = true;
        each();
        looking = false;
    }
    void wrote(int fd) { struct stat is {}; if (looks() && !::fstat(fd, &is)) loose.insert(is.st_ino); }
    void reached(int fd) { struct stat is {}; if (looks() && !::fstat(fd, &is)) loose.erase(is.st_ino); }
    void all_reached() { if (looks()) { loose.clear(); ++waits_for_all; } }
    ssize_t takes(int fd, size_t bytes) { // how many of them there is room for, -1: none
        if (room < 0 || under.empty() || named(fd).compare(0, under.size(), under)) return ssize_t(bytes);
        const int64_t some = std::min<int64_t>(room, int64_t(bytes));
        room -= some;
        if (some || !bytes) return ssize_t(some);
        ++failed;
        errno = ENOSPC;
        return -1;
    }
    unsigned reads() const { return seen; }
    unsigned waits() const { return waited; }
    unsigned given() const { return first; } // before the first wait
    unsigned hits() const { return failed; }
    static std::atomic<CardFault*>& now() { static std::atomic<CardFault*> fault {nullptr}; return fault; }
    static std::atomic<int>& users() { static std::atomic<int> count {0}; return count; }
    struct Use { // the one that lives, if any, until this goes
        Use() { ++users(); fault = now().load(); }
        ~Use() { --users(); }
        Use(const Use&) = delete;
        Use& operator=(const Use&) = delete;
        explicit operator bool() const { return fault; }
        CardFault* operator->() const { return fault; }
        CardFault* fault;
    };

    int wait(long call, int fd) {
        if (!waited++) first.store(begun);
        if (slow) ::usleep(slow * 1000);
        if (!lost) return looks() ? 0 : int(::syscall(call, fd));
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
    bool looking = false;
    std::atomic<bool> armed {false}, held {false};
    std::atomic<int> left {0};
    std::atomic<unsigned> waited {0}, failed {0}, seen {0}, begun {0}, first {0};
    std::mutex lock;
    std::map<DIR*, unsigned> read;
};

extern "C" int fsync(int fd) {
    CardFault::Use fault;
    if (fault) { fault->step(); fault->work(); }
    const int done = fault ? fault->wait(SYS_fsync, fd) : int(::syscall(SYS_fsync, fd));
    if (fault && !done) fault->reached(fd);
    return done;
}
extern "C" int syncfs(int fd) noexcept {
    CardFault::Use fault;
    if (fault) { fault->step(); fault->work(); }
    const int done = fault ? fault->wait(SYS_syncfs, fd) : int(::syscall(SYS_syncfs, fd));
    if (fault && !done) fault->all_reached();
    return done;
}
extern "C" int sync_file_range(int fd, off64_t from, off64_t bytes, unsigned flags) {
    if (CardFault::Use fault; fault && !from && !bytes && flags == SYNC_FILE_RANGE_WRITE) fault->begin();
    return int(::syscall(SYS_sync_file_range, fd, from, bytes, flags));
}
extern "C" ssize_t read(int fd, void* to, size_t bytes) {
    if (CardFault::Use fault; fault && fault->dead(fd)) { errno = EIO; return -1; }
    return ::syscall(SYS_read, fd, to, bytes);
}
extern "C" struct dirent* readdir(DIR* dir) {
    static const auto real = reinterpret_cast<dirent* (*)(DIR*)>(::dlsym(RTLD_NEXT, "readdir"));
    CardFault::Use fault;
    if (fault && !fault->under.empty() && CardFault::named(dirfd(dir)).find(" Audio") != std::string::npos) fault->work();
    if (fault && fault->ends(dir)) { errno = EIO; return nullptr; }
    auto* entry = real(dir);
    if (fault) fault->gave(dir, entry);
    return entry;
}
extern "C" ssize_t write(int fd, const void* from, size_t bytes) {
    CardFault::Use fault;
    if (fault) { fault->step(); fault->wrote(fd); }
    const ssize_t n = fault ? fault->takes(fd, bytes) : ssize_t(bytes);
    return n < 0 ? n : ::syscall(SYS_write, fd, from, size_t(n));
}
extern "C" ssize_t writev(int fd, const struct iovec* from, int count) {
    CardFault::Use fault;
    if (fault) { fault->step(); fault->wrote(fd); }
    size_t bytes = 0;
    for (int n = 0; n < count; ++n) bytes += from[n].iov_len;
    if (fault && fault->takes(fd, bytes) < ssize_t(bytes)) { errno = ENOSPC; return -1; }
    return ::syscall(SYS_writev, fd, from, count);
}
extern "C" ssize_t sendfile(int to, int from, off_t* at, size_t bytes) noexcept {
    CardFault::Use fault;
    if (fault) { fault->step(); fault->wrote(to); fault->work(); }
    if (fault && fault->looks() && at && !*at) bytes = (bytes + 1) / 2;
    if (fault && fault->dead(from)) { errno = EIO; return -1; }
    const ssize_t n = fault ? fault->takes(to, bytes) : ssize_t(bytes);
    return n < 0 ? n : ::syscall(SYS_sendfile, to, from, at, size_t(n));
}
extern "C" ssize_t copy_file_range(int from, off64_t* at, int to, off64_t* into, size_t bytes, unsigned flags) {
    CardFault::Use fault;
    if (fault) { fault->step(); fault->wrote(to); fault->work(); }
    if (fault && fault->dead(from)) { errno = EIO; return -1; }
    const ssize_t n = fault ? fault->takes(to, bytes) : ssize_t(bytes);
    return n < 0 ? n : ::syscall(SYS_copy_file_range, from, at, to, into, size_t(n), flags);
}
extern "C" int remove(const char* path) noexcept {
    static const auto real = reinterpret_cast<int (*)(const char*)>(::dlsym(RTLD_NEXT, "remove"));
    CardFault::Use fault;
    if (fault) fault->step();
    struct stat was {};
    const bool gives = fault && fault->room >= 0 && !fault->under.empty() && !std::string(path).compare(0, fault->under.size(), fault->under) && !::lstat(path, &was) && S_ISREG(was.st_mode);
    const int done = real(path);
    if (!done && gives) fault->room += was.st_size;
    return done;
}
extern "C" int lstat(const char* path, struct stat* is) noexcept {
    if (CardFault::Use fault; fault) fault->step();
    return ::fstatat(AT_FDCWD, path, is, AT_SYMLINK_NOFOLLOW);
}
