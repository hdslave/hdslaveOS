// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/project_files.h"
#include <cstdint>
#include <string>
#include <vector>

// How a save of the open project ended (task 8F): the store numbers each one (ProjectStore::save()) and says how it
// ended, the app counting the project saved only once its file is written (Context::save_ends()).
namespace melodee {

// Why a save was not written: read from the folder it went to after the write failed (ProjectStore::refusal_of()),
// nothing written to find out.
enum class SaveRefusal : uint8_t { None, Unknown, Full, NoCard, ReadOnly };

struct SaveEnd {
    uint32_t number = 0;
    SaveRefusal refused = SaveRefusal::None; // None: written
    std::string left = {}; // hdslaveOS: written, but these takes and prints it names did not come along (as said); "" all did
    std::string all_left = {}; // hdslaveOS: and with the samples, which leave it saved: it names those where they are
    std::vector<BroughtFile> brought = {}; // hdslaveOS: and these did (`from` not said)
};

} // namespace melodee
