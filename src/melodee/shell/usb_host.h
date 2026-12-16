// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Markus Sunela
#pragma once
#include "melodee/shell/usb_host_plan.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace melodee {

// The MPC Sample's USB-C port as a USB host (Settings' SYSTEM page, USB HOST row) or a device, as the stock app has
// it. The port has no VBUS output: a device needs a powered hub or its own power. While it is a host the computer
// link is gone: USB audio, MIDI and SSH.
//
// A switch unbinds and binds the gadget and waits for dwc3, up to a few seconds, so it never runs on the MIDI
// thread: any thread asks with want(), the service thread carries it out with service(), once the presses rest
// (shell/usb_host_plan.h). The port is never kept a host across a restart: the constructor and the destructor put a
// port left a host back to a device.
class UsbHost {
public:
    UsbHost();  // a port left a host goes back to a device
    ~UsbHost(); // and at exit

    // How a switch went, from service(): the role the port has after it, and whether it is the one asked for.
    enum Answer : uint8_t { None, HostOn, HostOff, FailedOn, FailedOff };

    // Any thread: the role asked for, carried out by service() on the service thread.
    void want(bool host);
    // Any thread: a role asked for is still to be carried out: its answer comes, and puts the row right.
    bool waiting() const { return plan.waiting(); }
    // Service thread: switches the port when the role asked for is due and not the one it has; None when nothing is
    // due, or when another role was asked for meanwhile (its own answer comes).
    Answer service();
    // Any thread: the port is a USB host now (the last switch made it one).
    bool host() const { return is_host.load(std::memory_order_relaxed); }

    // "OK on" (USB host), "OK off" (device) or "OK otg"; "ERR ..." when the role cannot be read.
    std::string usb_host_status();

    // Changes the role to "on" (USB host) or "off" (device). Blocks up to a few seconds: service thread, or at
    // start and exit. Returns "OK " and the new role, or "ERR " and why.
    std::string usb_host_set(const std::string& mode);

    // Devices on the port's bus that are not hubs: product names, or vendor:product IDs for one without a name.
    std::vector<std::string> connected_devices();

private:
    UsbHostPlan plan;
    std::atomic<bool> is_host {false};
    std::mutex transition;           // one switch at a time
    std::string gadget;              // the configfs gadget bound to the port when it last became a host

    // The active role, "on", "off" or "otg"; "" when the role file cannot be read.
    static std::string read_usb_mode();
    // The port has the role for "on" or "off" already, a device with its gadget bound.
    static bool has_role(const std::string& mode);
    // Writes the role for "on" or "off" to the role file. True when the write went through.
    static bool write_usb_mode(const std::string& mode);
};

} // namespace melodee
