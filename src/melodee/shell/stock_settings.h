// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/settings.h"
#include "melodee/shell/xpj_upgrade.h"
#include <string>

// The stock app's settings file, shared by an app that keeps to the stock app (shell/app_profile.h stock_projects):
// /data/Settings/MPC Sample/MPC Sample.settings, JUCE's PropertiesFile XML, one <VALUE name="..." val="..."/> a line.
// The entries both apps have are read into Settings and written back by changing their values in place. Nothing is
// ever added to the file, no entry is removed, and every other byte (the line ends, the order, the other entries)
// stays as the stock app wrote it. Pure, for the store and the tests.
//
// Mapped: MIDI Config's MIDI Port, MIDI In Channel, MIDI Out Channel, Pad MIDI In, Pad MIDI Out (Never, Always), MIDI
// Sync In and Out (Off, MIDI Clock), MIDI Thru, CV/Sync Out, Base and Division (0-based in the file: 0 is 1); Parameter, Knob FX and Fader Takeover (Pickup, Scaled,
// Instant); 16 Levels' scale (SixteenLevelsScale, by name) and the pad of the sample's own pitch
// (SixteenLevelsOriginalPad, read only); Sample Record's source, monitor, threshold, Free or Seq and Rec Input Effects
// (AC5xAudioRecordingProperties). A value the stock app has no choice for (Pad MIDI Out Empty, MTC) is not
// written: its entry stays.
namespace melodee::stock_settings {

constexpr const char* file_path = "/data/Settings/MPC Sample/MPC Sample.settings";

// An entry's value, unescaped; false when the file has no such entry.
bool value(const std::string& xml, const std::string& name, std::string& out);
// An entry's value set in place, escaped as the file writes it; false when the file has no such entry (nothing added)
// or it holds that value already.
bool set_value(std::string& xml, const std::string& name, const std::string& text);

// The mapped entries the file has, read into `settings`; the rest of `settings` stays as it is.
void read(const std::string& xml, Settings& settings);
// The mapped entries written from `settings` where they differ; true when the text changed.
bool write(std::string& xml, const Settings& settings);

// What the stock app writes from these settings into every project it writes (core shell/xpj_upgrade.h
// apply_stock_midi): MIDI Port's device as stock 1.4.0.8 names it on the MPC Sample (External "External MIDI" "20-0",
// USB "USB MIDI Port" "28-0"), the In and Out Channel entries as the file holds them; an entry the file lacks is 0.
xpj::StockMidi project_midi(const std::string& xml);

// The tempo the stock app gives a sequence it makes (ProjectDefaults.defaultTempo, 128.0 from the factory; 1.4.0.8
// made one at 111.0 with that entry at 111.0 and the project's tempo at 133.0). 0 when the file has no such entry.
double new_sequence_bpm(const std::string& xml);

// What the stock app's New Project takes from the file's Project Defaults entries (core shell/xpj_upgrade.h
// apply_new_project_defaults): an entry the file lacks, or one that is not a number, stays at the factory's value.
xpj::NewProjectDefaults new_project_defaults(const std::string& xml);

} // namespace melodee::stock_settings
