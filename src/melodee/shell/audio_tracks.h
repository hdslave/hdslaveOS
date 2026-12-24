// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/engine/audio_player.h"
#include "melodee/engine/sample_data.h"
#include "melodee/model/audio_track.h"
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Freeze plan F3, audio tracks (model/audio_track.h) on a thread of their own:
// each audio track's patterns' takes made into a pack the audio thread plays
// (each take read in place from its WAV file, where it starts pinned), and
// a take drained from the engine host (Command::AudioRecord) into its file as
// it is recorded: "Take NNN.wav.part" while it grows, renamed once whole. The
// card's waits are this thread's, never the MIDI thread's or the audio thread's.
namespace melodee {

class EngineHost;
class StreamPager;

// A track's patterns' takes to make into a pack (pattern, take), and the folder each one's file is in.
struct AudioPackJob {
    unsigned track = 0;
    uint32_t serial = 0;
    std::vector<std::pair<uint8_t, AudioRegion>> takes;
    std::vector<std::string> folders;
};
struct AudioPackMade {
    unsigned track = 0;
    uint32_t serial = 0;
    AudioPack* pack = nullptr; // the MIDI thread's to send or discard
    unsigned missing = 0;      // patterns whose take could not be read
    TakePeaks peaks;           // its takes' overviews (read beside them, or made once from the take)
};

// A take to record: its file's folder and number (at least), the track it is for, the tempo it is recorded at.
// hdslaveOS: `also` another folder whose takes' numbers it leaves alone (a Save As is on its way there), `opening` which
// opening of a project it is for (Context::audio_opening).
struct AudioTakeJob {
    std::string folder;
    unsigned take = 0, track = 0;
    uint16_t tempo = 1200;
    std::string also = {};
    uint32_t opening = 0;
};
struct AudioTakeDone {
    AudioTakeJob job;
    int pattern = -1;    // the pattern it recorded (the engine host's word as it began)
    uint32_t frames = 0; // the file's (device) frames, at `rate`
    unsigned rate = 44100;
    std::string error;   // empty: the file is whole
    std::vector<uint8_t> peaks; // its overview (TakePeaks)
    int loop = -1;       // D13-A: the Looper loop it was written from (write()); -1: recorded
};

class AudioTracks {
public:
    explicit AudioTracks(EngineHost& host);
    ~AudioTracks();
    AudioTracks(const AudioTracks&) = delete;
    AudioTracks& operator=(const AudioTracks&) = delete;
    void set_pager(StreamPager* p) { pager = p; }

    // MIDI thread. A later pack job for the same track replaces one not started yet.
    void build(AudioPackJob job);
    bool take_made(AudioPackMade& out);
    void discard(AudioPack* pack); // freed here once the pager has let go of its streams
    // A take's file opened and drained from the engine host's audio take, until it is done; false when one is
    // still being written.
    bool record(const AudioTakeJob& job);
    // D13-A: a Looper loop's frames (`rate` Hz) written as a take for `pattern` (COMMIT into an audio track); its
    // AudioTakeDone comes as a recorded one's, with `loop` set. False while a take is being written.
    bool write(const AudioTakeJob& job, int pattern, int loop, std::vector<float> left, std::vector<float> right, unsigned rate);
    bool take_recorded(AudioTakeDone& out);
    // Whether a take's file may be open here: a pack alive anywhere, one being made, or the folder being tidied. False
    // once every pack built was given back and freed: the card can then be unmounted (Context::card_tick()).
    bool holding() const;
    bool writing() const { return busy.load(std::memory_order_relaxed); }
    bool begun() const { return begun_.load(); } // hdslaveOS: the take record() asked for last has: some of it may be in its file
    // The take number after every take in `folder` (files left by takes undone count too, so none is written twice).
    static unsigned next_take(const std::string& folder, unsigned at_least);
    // hdslaveOS: the same of two folders at once.
    static unsigned next_take(const std::string& folder, const std::string& also, unsigned at_least);
    // Files in `folder` no pattern of `kept` plays (takes undone, recorded over), removed; how many. prune_later():
    // the same on this thread (asked as a project opens: its history is empty, so no undo can want them back). hdslaveOS:
    // the takes written here since it was asked stay too, and those made since the project's file was last saved.
    static unsigned prune(const std::string& folder, const std::vector<unsigned>& kept);
    void prune_later(std::string folder, std::vector<unsigned> kept);

private:
    void run();
    void make(const AudioPackJob& job);
    void drain();
    void write_loop(); // the take write() asked for
    EngineHost& host;
    StreamPager* pager = nullptr;
    std::thread thread;
    mutable std::mutex lock;
    std::condition_variable wake;
    bool stopping = false;
    std::deque<AudioPackJob> jobs;
    struct Prune { std::string folder; std::vector<unsigned> kept; size_t written; };
    std::deque<Prune> prunes;
    std::vector<unsigned> written; // under `lock`: the number of each take named here, in turn
    std::deque<AudioPackMade> made;
    std::vector<AudioPack*> trash;
    int packs = 0;        // under `lock`: made and not freed yet
    bool working = false; // under `lock`: the thread is on what it took from the queues above
    // The take being written (this thread's once `taking` is set).
    bool taking = false, take_wanted = false;
    AudioTakeJob take_job;
    std::string take_part;
    WavStream take_file;
    unsigned take_rate = 44100;
    std::vector<float> chunk;
    std::vector<uint8_t> take_peaks;
    uint64_t take_peak_at = 0; // device frames taken into take_peaks
    std::deque<AudioTakeDone> recorded;
    // write()'s job (this thread's once `write_wanted` is set, until it is done).
    bool write_wanted = false;
    AudioTakeJob write_job;
    int write_pattern = -1, write_from = -1;
    std::vector<float> write_left, write_right;
    unsigned write_rate = 44100;
    static std::vector<uint8_t> peaks_of(const std::string& folder, unsigned take); // read beside it, else made and kept
    std::atomic<bool> busy {false}, begun_ {false};
};

} // namespace melodee
