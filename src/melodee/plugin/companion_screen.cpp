// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/plugin/companion_screen.h"
#include <juce_audio_processors_headless/juce_audio_processors_headless.h>

namespace melodee {

class CompanionScreen::Plugin final : public sample_host::CompanionPlugin {
public:
    explicit Plugin(juce::AudioPluginInstance& p) : instance(p) {}
    int param_count() const override { return instance.getParameters().size(); }
    std::string param_name(int index) const override { return param(index)->getName(31).toStdString(); }
    float param_default(int index) const override { return param(index)->getDefaultValue(); }
    // A plug-in that counts its own positions says so; JUCE's "continuous" is a huge count.
    int param_positions(int index) const override {
        const int steps = param(index)->getNumSteps();
        return steps > 1 && steps < 100000 ? steps : 0;
    }
    float param_value(int index) const override { return param(index)->getValue(); }
    std::string param_text(int index, float value) const override { return param(index)->getText(value, 31).trim().toStdString(); }
    int program_count() const override { return instance.getNumPrograms(); }
    int current_program() const override { return instance.getCurrentProgram(); }
    std::string program_name(int program) const override { return instance.getProgramName(program).trim().toStdString(); }

private:
    juce::AudioProcessorParameter* param(int index) const { return instance.getParameters()[index]; }
    juce::AudioPluginInstance& instance;
};

CompanionScreen::CompanionScreen(juce::AudioPluginInstance& instance, CompanionHost& helper, CompanionPackage package, uint32_t id)
    : plugin(std::make_unique<Plugin>(instance)), session(*plugin, helper, std::move(package), id) {}

CompanionScreen::~CompanionScreen() = default;

} // namespace melodee
