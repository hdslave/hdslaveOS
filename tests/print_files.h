// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: for the prints- modes of user_presets.cpp. A print's file and a project's as an older build writes them, what
// a print's file sounds like.
#pragma once
#include "card_fault.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

inline uint32_t word_at(const std::string& bytes, size_t at) {
    return uint32_t(uint8_t(bytes[at])) | uint32_t(uint8_t(bytes[at + 1])) << 8 | uint32_t(uint8_t(bytes[at + 2])) << 16 | uint32_t(uint8_t(bytes[at + 3])) << 24;
}

// Where chunk `id` of a WAV file starts, 0: none, or the file is cut short.
inline size_t wav_chunk(const std::string& wav, const char* id) {
    for (size_t at = 12; at + 8 <= wav.size();) {
        const size_t size = word_at(wav, at + 4);
        if (!wav.compare(at, 4, id)) return at + 8 + size <= wav.size() ? at : 0;
        at += 8 + size + (size & 1);
    }
    return 0;
}

// Its frames; empty: none.
inline std::string sound_of(const std::string& wav) {
    const size_t at = wav_chunk(wav, "data");
    return at ? wav.substr(at + 8, word_at(wav, at + 4)) : std::string();
}

// The same print without this build's mark: an older one leaves that room empty.
inline std::string written_by_older(std::string wav) {
    if (const size_t at = wav_chunk(wav, "LIST")) {
        const size_t size = word_at(wav, at + 4);
        wav.replace(at, 4, "JUNK");
        wav.replace(at + 8, size, size, '\0');
    }
    return wav;
}

// The files a project's prints are in, whatever this build makes of their records.
inline std::vector<std::string> prints_named_by(const std::string& project) {
    std::vector<std::string> out;
    for (size_t at = 8; at + 8 <= project.size(); at += 8 + word_at(project, at + 4))
        if (!project.compare(at, 4, "PRNT")) out.push_back(project.substr(at + 8 + 22, uint8_t(project[at + 8 + 21])));
    return out;
}

// The same project without what older builds do not write of a print: they end its record after its samples' sound, the
// oldest before it.
inline std::string saved_by_older(const std::string& project, bool sound = true) {
    std::string out = project.substr(0, 8);
    for (size_t at = 8; at + 8 <= project.size();) {
        const size_t size = word_at(project, at + 4);
        std::string section = project.substr(at + 8, size);
        if (!project.compare(at, 4, "PRNT")) section.resize(1 + 4 + 4 * 4 + 1 + size_t(uint8_t(section[21])) + 4 + 1 + (sound ? 8 : 0));
        out += project.substr(at, 4);
        for (unsigned k = 0; k < 4; ++k) out += char(section.size() >> (8 * k));
        out += section;
        at += 8 + size;
    }
    return out;
}
