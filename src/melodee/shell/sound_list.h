// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/engine/engine_info.h"
#include "melodee/shell/ui_state.h"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

// The sounds the Sounds page lists for the selected track: every factory
// sound of its engine and then the sounds of one's own (numbered after them),
// the starred ones (Shift + Sample Select stars) or the recently loaded ones.
namespace melodee {

constexpr unsigned max_listed = 256;
// `filter`: 0 all, 1 starred, 2 recent; -1 the one in ui.sounds_filter.
inline unsigned sound_list(const Track& track, const UiState& ui, std::array<uint16_t, max_listed>& out, int filter = -1) {
    const auto& info = engine_info(track.engine);
    unsigned n = 0;
    unsigned all = info.sound_count + ui.user_sound_count; // a sound of one's own follows the factory ones
    if (filter < 0) filter = ui.sounds_filter;
    if (filter == 0)
        for (unsigned s = 0; s < all && n < max_listed; ++s) out[n++] = uint16_t(s);
    else if (filter == 1)
        for (unsigned s = 0; s < all && n < max_listed; ++s) { if (ui.settings.favourite(unsigned(track.engine), s)) out[n++] = uint16_t(s); }
    else if (filter == 2)
        for (unsigned r = 0; r < ui.recent_count; ++r) if (ui.recent[r] < all) out[n++] = ui.recent[r];
    return n;
}

// The Sounds page's rows, as the sample browser's (9a3c247): the whole list leads with STARRED and RECENT, which Push
// opens (sounds_filter 1 and 2; B1 BACK comes up to the row it opened), then the sounds. sounds_cursor counts rows.
constexpr unsigned sound_lead_rows = 2;
inline unsigned sound_lead(const UiState& ui) { return ui.sounds_filter == 0 ? sound_lead_rows : 0; }
// The sound on the cursor's row: -1 on a lead row or an empty list.
inline int sound_at_cursor(const Track& track, const UiState& ui) {
    std::array<uint16_t, max_listed> list {};
    const unsigned count = sound_list(track, ui, list), lead = sound_lead(ui);
    if (!count || ui.sounds_cursor < lead) return -1;
    return list[std::min<unsigned>(ui.sounds_cursor - lead, count - 1)];
}

// The name of a listed sound: a factory one's from the engine, one of one's own from `own` (the names of the
// engine's sounds of one's own, in Context::user_sound()'s order). nullptr: `own` does not hold it (yet). The
// engine's table ends at sound_count: a sound of one's own read from it reads past its end.
inline const char* sound_name(const EngineInfo& info, unsigned sound, const std::vector<std::string>& own) {
    if (sound < info.sound_count) return info.sounds[sound].name;
    unsigned k = sound - info.sound_count;
    return k < own.size() ? own[k].c_str() : nullptr;
}

} // namespace melodee
