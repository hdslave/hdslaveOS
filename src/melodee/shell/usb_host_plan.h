// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <atomic>
#include <cstdint>

namespace melodee {

// When a USB host role asked for is carried out (shell/usb_host.h), apart from the port so that the tests can follow
// it. Times are milliseconds of one clock that never goes back. A role is carried out once the presses rest, and the
// port is left alone for a while after each switch: switches back to back rebooted the MPC (issue 170).
class UsbHostPlan {
public:
    static constexpr uint64_t rest_ms = 1000;   // the last press this long ago: longer than between presses in a row
    static constexpr uint64_t settle_ms = 2000; // from a switch's end to the next: the kernel goes on with it after it is done

    // Any thread: the role asked for; it takes the place of one still waiting.
    void ask(bool host, uint64_t now) { wish.store(now << 2 | (host ? 2u : 0u) | 1u); }
    // Any thread: a role was asked for and is not done yet. Its answer comes, so one from before it is out of date.
    bool waiting() const { return wish.load() != 0; }

    // Service thread: the wish to carry out at `now`, 0 when there is none or it still waits.
    uint64_t due(uint64_t now) const {
        const uint64_t w = wish.load();
        return w && now >= (w >> 2) + rest_ms && now >= settled_at ? w : 0;
    }
    static bool host(uint64_t w) { return w & 2u; }
    // Service thread: the port was switched, until `now`.
    void switched(uint64_t now) { settled_at = now + settle_ms; }
    // Service thread: `w` is carried out. False when another was asked for meanwhile: that one waits its turn.
    bool done(uint64_t w) { return wish.compare_exchange_strong(w, 0); }

private:
    std::atomic<uint64_t> wish {0}; // 0 none, else when it was asked for, the role and a 1
    uint64_t settled_at = 0;        // service thread
};

} // namespace melodee
