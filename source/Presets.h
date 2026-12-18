// SPDX-License-Identifier: GPL-3.0-or-later
// Presets.h - the factory presets. Their numbers are the host's program numbers and are stored by songs: never renumbered, new ones at
// the end. A preset sets every control: what it does not name is put back to its default, so nothing stays from the one before.
#pragma once

#include <utility>
#include <vector>

namespace presets
{
struct Factory
{
    const char* name;
    std::vector<std::pair<const char*, float>> values; // parameter id, value in the control's own units (list items by number)
};

inline const std::vector<Factory>& factory()
{
    // reverb types: 0 Cathedral, 1 Guitar Hall, 2 Verbity, 3 Wood Room, 4 Plate; plates: 0 Short, 1 Soft, 2 Big
    // modulation: 0 Chorus, 1 Flanger, 2 Phaser, 3 Tremolo, 4 Auto-pan, 5 Wah; delay notes: 0 Free, 3 1/8, 4 1/8 dotted, 6 1/4
    static const std::vector<Factory> list {
        { "Dry", {} }, // 0: everything off, as a new copy
        { "Room", { { "verb_on", 1 }, { "verb_type", 3 }, { "verb_length", 35 }, { "verb_pre_delay", 5 }, { "verb_mix", 18 } } },
        { "Hall", { { "verb_on", 1 }, { "verb_type", 2 }, { "verb_length", 55 }, { "verb_pre_delay", 20 }, { "verb_mix", 22 } } },
        { "Plate Short", { { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 0 }, { "verb_length", 40 }, { "verb_mix", 20 } } },
        { "Plate Long",
            { { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 2 }, { "verb_length", 65 }, { "verb_pre_delay", 15 }, { "verb_mix", 22 } } },
        { "E-Piano Chorus", { { "mod_on", 1 }, { "mod_type", 0 }, { "mod_rate", 0.6f }, { "mod_depth", 45 }, { "mod_mix", 100 }, //
                                { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 0 }, { "verb_length", 40 }, { "verb_mix", 12 } } },
        { "E-Piano Tremolo", { { "mod_on", 1 }, { "mod_type", 3 }, { "mod_rate", 4.5f }, { "mod_depth", 40 }, { "mod_mix", 100 }, //
                                 { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 0 }, { "verb_length", 40 }, { "verb_mix", 12 } } },
        { "E-Piano Auto-pan", { { "mod_on", 1 }, { "mod_type", 4 }, { "mod_rate", 3 }, { "mod_depth", 60 }, { "mod_mix", 70 }, //
                                  { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 0 }, { "verb_length", 40 }, { "verb_mix", 12 } } },
        { "Clav Wah", { { "comp_on", 1 }, { "comp_amount", 30 }, { "mod_on", 1 }, { "mod_type", 5 }, { "mod_depth", 45 }, { "mod_mix", 100 } } },
        { "Guitar Slapback", { { "delay_on", 1 }, { "delay_note", 0 }, { "delay_ms", 110 }, { "delay_feedback", 10 }, { "delay_tone", 4000 },
                                 { "delay_ping_pong", 0 }, { "delay_mix", 25 } } },
        { "Guitar Ping-Pong 1/4", { { "delay_on", 1 }, { "delay_note", 6 }, { "delay_feedback", 30 }, { "delay_mix", 22 }, { "delay_ping_pong", 1 }, //
                                      { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 0 }, { "verb_length", 40 }, { "verb_mix", 12 } } },
        { "Vocal", { { "eq_on", 1 }, { "eq_low_cut", 100 }, { "eq_mid_hz", 3000 }, { "eq_mid_db", 2.5f }, { "eq_mid_q", 0.8f }, { "eq_high_hz", 10000 },
                       { "eq_high_db", 2 }, { "comp_on", 1 }, { "comp_amount", 35 }, //
                       { "verb_on", 1 }, { "verb_type", 4 }, { "verb_plate", 0 }, { "verb_length", 45 }, { "verb_pre_delay", 20 }, { "verb_mix", 18 } } },
        { "Bass", { { "eq_on", 1 }, { "eq_low_cut", 30 }, { "eq_low_hz", 100 }, { "eq_low_db", 1.5f }, { "comp_on", 1 }, { "comp_amount", 40 } } },
        { "Juno Chorus", { { "mod_on", 1 }, { "mod_type", 6 }, { "mod_mix", 100 } } },
        { "Dimension", { { "mod_on", 1 }, { "mod_type", 9 }, { "mod_depth", 40 }, { "mod_mix", 100 } } },
        { "String Ensemble", { { "mod_on", 1 }, { "mod_type", 10 }, { "mod_mix", 100 } } },
    };
    return list;
}
} // namespace presets
