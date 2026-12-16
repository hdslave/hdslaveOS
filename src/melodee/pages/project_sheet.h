// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/snapshot.h"
#include "melodee/ui/widgets.h"
#include <string>
#include <vector>

// The Project page's list and its file sheet as every device's drawing shows them (pages/project_page.cpp, the Move's
// move_screens/page_lists.cpp).
namespace melodee {

ProjectStore::View sorted_projects(const Snapshot& s);            // the folder listed, in the list's order
bool project_sheet(const Snapshot& s, ui::CardSheet& sheet);       // the file sheet's cards; false while it is closed
std::vector<std::string> project_destinations(const Snapshot& s); // Move to folder: where the project in hand can go

} // namespace melodee
