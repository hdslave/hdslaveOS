// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A companion screen (sdk/sample-plugin-sdk/include/sample_companion.h) for one plug-in instance, as the rack's screen
// thread sees any plug-in screen (plugin/screen_source.h). The SDK's CompanionSession does the work (copies of the
// parameters, the helper process, its limits); this reads the plug-in for it through JUCE, on the screen thread. What
// the screen asks for waits in take() for the MIDI thread, which makes the change as a pot turn does
// (shell/plugin_jobs.cpp). A screen that crashes, hangs or misbehaves stops for good: hasScreen() turns false and the
// rack shows the plug-in's pages again.
#pragma once
#include "melodee/plugin/companion_package.h"
#include "melodee/plugin/screen_source.h"
#include <sample_host/companion_host.h>
#include <sample_host/companion_session.h>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace juce {
class AudioPluginInstance;
} // namespace juce

namespace melodee {

using sample_host::CompanionHost;
using sample_host::CompanionPackage;
using sample_host::CompanionRequest;

class CompanionScreen final : public ScreenSource {
public:
    // Rack's thread, the plug-in opened. `session`: a number no other screen in this run has.
    CompanionScreen(juce::AudioPluginInstance& plugin, CompanionHost& host, CompanionPackage package, uint32_t session);
    ~CompanionScreen() override;

    bool hasScreen() const override { return session.running(); }
    bool screenDraw(const sample_screen_frame& frame, bool& changed) override { return session.draw(frame, changed); }
    bool screenInput(const sample_screen_input& input, bool& used) override { return session.input(input, used); }
    bool screenControls(std::array<int, 3>& indices) override { indices = session.controls(); return true; }
    bool takeRedraw() override { return session.take_redraw(); }
    bool wantsProcess() const override { return false; } // its edits reach the plug-in as a pot's do

    // The requests waiting (any thread): the newest value for each parameter, the last program asked for.
    void take(std::vector<CompanionRequest>& out) { session.take(out); }
    const CompanionPackage& package() const { return session.package(); }
    std::string stop_reason() const { return session.stop_reason(); }
    // Its screen destroyed in the helper (the screen thread kept out, as destroy() does).
    void close() { session.close(); }

private:
    class Plugin; // the plug-in's parameters and programs through JUCE
    std::unique_ptr<Plugin> plugin;     // before `session`, which reads it as it is made
    sample_host::CompanionSession session;
};

} // namespace melodee
