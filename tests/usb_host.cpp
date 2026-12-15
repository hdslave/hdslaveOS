// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Issue 170, the parts that need no port and no card: when a USB host role asked for is carried out
// (shell/usb_host_plan.h), and the settings file written so that a hard reboot leaves it whole (shell/whole_file.h).
#include "melodee/shell/usb_host_plan.h"
#include "melodee/shell/whole_file.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace fs = std::filesystem;
using namespace melodee;

static std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Each fsync(): whether of a folder, and what the settings file and the one beside it held by then.
struct Synced { bool folder; std::string file, beside; };
static std::vector<Synced> synced;
static std::string watched;
static int sync_answer = 0;
extern "C" int fsync(int fd) {
    struct stat info {};
    CHECK(fstat(fd, &info) == 0);
    synced.push_back({S_ISDIR(info.st_mode), read(watched), read(watched + ".new")});
    return S_ISDIR(info.st_mode) ? 0 : sync_answer;
}

// A port the plan drives as UsbHost::service() does, one pass a millisecond.
struct Port {
    UsbHostPlan plan;
    bool host = false, row = false;
    unsigned switches = 0, answers = 0;
    uint64_t now = 1000, last = 0, least = ~uint64_t(0);
    void press() { row = !row; plan.ask(row, now); }
    void pass(uint64_t ms, uint64_t takes = 0) { // `takes`: how long a switch blocks, nothing pressed meanwhile
        for (uint64_t end = now + ms; now < end; ++now) {
            const uint64_t wish = plan.due(now);
            if (!wish) continue;
            if (host != UsbHostPlan::host(wish)) {
                if (switches++) least = std::min(least, now - last);
                host = !host;
                now += takes;
                plan.switched(last = now);
            }
            if (plan.done(wish)) { row = host; ++answers; }
        }
    }
};

static void usb_host_plan() {
    const uint64_t rest = UsbHostPlan::rest_ms, settle = UsbHostPlan::settle_ms;
    { // Nothing asked: nothing due, whatever the time.
        UsbHostPlan plan;
        CHECK(!plan.waiting() && !plan.due(0) && !plan.due(1000000));
    }
    { // Carried out once the wish has rested, not before.
        UsbHostPlan plan;
        plan.ask(true, 5000);
        CHECK(plan.waiting() && !plan.due(5000) && !plan.due(5000 + rest - 1));
        const uint64_t wish = plan.due(5000 + rest);
        CHECK(wish && UsbHostPlan::host(wish));
        CHECK(plan.waiting()); // until it is done: an answer before this one is not the row's
        CHECK(plan.done(wish) && !plan.waiting() && !plan.due(1000000));
    }
    { // Ten presses in a row (the issue's): no switch meanwhile, none after it, and the row is what the port is.
        Port port;
        for (int n = 0; n < 10; ++n) { port.press(); port.pass(250); }
        CHECK(port.switches == 0);
        port.pass(10000);
        CHECK(port.switches == 0 && port.answers == 1 && !port.row && !port.host && !port.plan.waiting());
    }
    { // Nine: one switch, to the last one asked for.
        Port port;
        for (int n = 0; n < 9; ++n) { port.press(); port.pass(250); }
        port.pass(10000, 700);
        CHECK(port.switches == 1 && port.answers == 1 && port.row && port.host);
    }
    { // Presses slow enough to switch each time: the port still gets its time between two switches, from a switch's end.
        Port port;
        for (int n = 0; n < 6; ++n) { port.press(); port.pass(rest + 100, 700); }
        port.pass(20000, 700);
        CHECK(port.switches > 1 && port.least >= settle && port.row == port.host && !port.plan.waiting());
    }
    { // A wish during a switch is kept, and the switch's answer is not the row's any more.
        UsbHostPlan plan;
        plan.ask(true, 1000);
        const uint64_t on = plan.due(1000 + rest);
        CHECK(on);
        const uint64_t pressed = 1000 + rest + 300, ends = pressed + 400;
        plan.ask(false, pressed);
        plan.switched(ends);
        CHECK(!plan.done(on) && plan.waiting());
        CHECK(!plan.due(ends) && !plan.due(ends + settle - 1));
        const uint64_t off = plan.due(ends + settle);
        CHECK(off && !UsbHostPlan::host(off) && plan.done(off) && !plan.waiting());
    }
    { // The same role asked again during its switch: still a wish of its own, answered by itself.
        UsbHostPlan plan;
        plan.ask(true, 1000);
        const uint64_t first = plan.due(1000 + rest);
        plan.ask(true, 1000 + rest + 10);
        CHECK(first && !plan.done(first) && plan.waiting());
    }
}

static void whole_file(const fs::path& dir) {
    const fs::path path = dir / "settings";
    watched = path.string();
    const std::string before = "palette=3\n", after = "palette=4\nscreensaver=2\n";
    std::ofstream(path) << before;
    // Through to the card: the new text while the old file still stands, then the folder once the new one is in place.
    CHECK(write_whole(path.string(), after.data(), after.size(), true));
    CHECK(read(path) == after && !fs::exists(path.string() + ".new"));
    CHECK(synced.size() == 2);
    CHECK(!synced[0].folder && synced[0].file == before && synced[0].beside == after);
    CHECK(synced[1].folder && synced[1].file == after);
    // The card refuses it: the old file stays.
    synced.clear();
    sync_answer = -1;
    CHECK(!write_whole(path.string(), before.data(), before.size(), true));
    CHECK(read(path) == after && !fs::exists(path.string() + ".new"));
    sync_answer = 0;
    // A file left beside it by a reboot is written over, longer or not.
    std::ofstream(path.string() + ".new") << std::string(5000, 'x');
    CHECK(write_whole(path.string(), before.data(), before.size(), true) && read(path) == before);
    // Not asked to: no wait for the card.
    synced.clear();
    CHECK(write_whole(path.string(), after.data(), after.size()) && read(path) == after && synced.empty());
}

int main(int argc, char** argv) {
    CHECK(argc == 2);
    usb_host_plan();
    whole_file(argv[1]);
    std::puts("usb host ok");
}
