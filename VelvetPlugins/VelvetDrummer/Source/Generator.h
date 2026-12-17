#pragma once
// Velvet Drummer – writes a drum part for an analysed song: genre grooves per intensity level,
// fills into the next section (bigger into a chorus), crashes on section starts, swing, humanising,
// optional kick accents that follow the song's low end. Any meter: a genre's hand-written patterns are
// used in its own meter, other meters (3/4, 5/4, 6/8, 7/8, aksak ...) get grooves and fills built from
// the bar's beat groups in the same style. Plain C++17.

#include "Analysis.h"
#include <map>
#include <cstring>
#include <random>

namespace vdr
{
// General MIDI drum notes
enum Drum : int
{
    Kick = 36, SideStick = 37, Snare = 38, Clap = 39, TomFloor = 43, HatClosed = 42, HatPedal = 44, TomLow = 45,
    HatOpen = 46, TomMid = 47, TomHigh = 50, Crash = 49, Ride = 51, China = 52, RideBell = 53, Crash2 = 57, Shaker = 70, Cowbell = 56
};

struct Note
{
    double time = 0;     // seconds from the start of the song
    int pitch = Kick;
    int vel = 100;
    double dur = 0.08;
    int bar = 0;
    float step = 0;      // 16th position in the bar (for display)
};

struct GenOptions
{
    int genre = 0;
    float complexity = 0.5f;   // 0..1: fewer / more notes (ghosts, extra kicks, busier hats)
    float fills = 0.6f;        // 0..1: how often and how big
    float humanize = 0.35f;    // 0..1: timing / velocity looseness
    float follow = 0.4f;       // 0..1: put kicks where the song's low end hits
    float swing = -1.0f;       // -1 = genre default, else 0..1
    uint32_t seed = 1;
    bool introTacet = false;   // no drums during an Intro section
    bool endHit = true;        // final crash + kick
};

// ---- pattern language: one string per lane, one character per 16th step ----
//  .  rest      x  normal      X  accent      g  ghost      f  flam (grace note before)
//  2  two 32nds in the step    3  triplet roll in the step (trap hats)
struct Lane { int pitch; std::string pat; };
struct Groove { std::vector<Lane> lanes; };
struct Fill                                           // fills cover the last `beats` quarter beats of a bar (pattern = whole bar)
{
    std::vector<Lane> lanes; int beats = 1;
    int len = 0;                                      // or the last `len` 16th steps (built fills)
    int stepsLong() const { return len > 0 ? len : beats * 4; }
};

// How a genre is played in a meter it has no hand-written patterns for.
struct Synth
{
    int tk[4] = { HatClosed, HatClosed, HatClosed, HatOpen };   // time keeper per level (0 = none)
    int tkSub[4] = { 2, 2, 2, 2 };     // 1 = 16ths, 2 = 8ths, 4 = beats only
    bool tkGhost16 = false;            // 8ths with ghosted 16ths in between from level 2 (funk, bossa)
    int back = Snare, backLight = Snare;   // backbeat voice; backLight at levels 0-1
    int backFrom = 1;                  // no backbeat below this level
    bool halfTime = false;             // one backbeat in the middle of the bar (trap)
    enum KickStyle { Rock, Pop, HipHop, Jazz, Bossa, Turkish } kick = Pop;
    bool ghosts = false;               // ghost snares around the backbeat (level 2+)
    enum FillStyle { Toms, JazzFill, Sparse, Rolls, Latin } fill = Toms;
    bool jazzRide = false, brushes = false, openHatEnd = false;
    int extra = 0, extraFrom = 4;      // e.g. a shaker on the off-beats from this level
};

//==============================================================================
// The beats of one bar: where they start, which are strong (kick), backbeats (snare) or weak.
//   x/4: every quarter is a beat, groups of 2 (3 at the end of odd groups): 4/4 = K S K S, 3/4 = K W S, 5/4 = K W S K S
//   x/8, x/16: every group is a beat (2 or 3 eighths long), beats paired the same way: 6/8 = K S, 7/8 (2+2+3) = K W S,
//   9/8 (2+2+2+3) = K S K S, 10/8 (3+2+2+3) = K S K S.
struct BarLayout
{
    int steps = 16;
    std::vector<int> pulseStart, pulseLen;           // beats, in 16th steps
    std::vector<std::vector<int>> supers;            // beats grouped: first = strong, last = backbeat, middle = weak
    std::vector<char> role;                          // per step: 'K', 'S', 'W' or '.'
    std::vector<char> isPulse;                       // per step: a beat starts here
    bool quarterPulses = true;                       // every beat is a quarter note on the quarter grid
    int maxPulse = 4;

    int and8 (int p) const { const int l = pulseLen[(size_t) p]; return l >= 4 ? pulseStart[(size_t) p] + l - 2 : -1; }   // last 8th of a beat
    bool pulseAt (double step) const
    {
        const double r = std::round (step);
        if (std::abs (step - r) > 1e-6) return false;
        const int i = (int) r;
        return i >= 0 && i < steps && isPulse[(size_t) i];
    }

    static BarLayout of (const Meter& meter)
    {
        const Meter m = meter.valid() ? meter : Meter();
        BarLayout L; L.steps = m.steps();
        const auto groups = m.groupsOrDefault();
        auto addPulse = [&L] (int len) {
            L.pulseStart.push_back (L.pulseStart.empty() ? 0 : L.pulseStart.back() + L.pulseLen.back());
            L.pulseLen.push_back (len);
        };
        auto chunks = [] (int n) { std::vector<int> c; while (n > 3 || n == 2) { c.push_back (2); n -= 2; } if (n > 0) c.push_back (n); return c; };
        if (m.den <= 4)
        {
            for (int g : groups)
            {
                if (m.den == 2)   // x/2 is felt in quarters: every half note = strong + backbeat
                {
                    for (int k = 0; k < g; ++k) { L.supers.push_back ({ (int) L.pulseStart.size(), (int) L.pulseStart.size() + 1 }); addPulse (4); addPulse (4); }
                    continue;
                }
                for (int c : chunks (g))
                {
                    std::vector<int> sg;
                    for (int j = 0; j < c; ++j) { sg.push_back ((int) L.pulseStart.size()); addPulse (m.unitSteps()); }
                    L.supers.push_back (sg);
                }
            }
        }
        else
        {
            for (int g : groups) addPulse (g * m.unitSteps());
            int i = 0;
            for (int c : chunks ((int) groups.size())) { std::vector<int> sg; for (int j = 0; j < c; ++j) sg.push_back (i++); L.supers.push_back (sg); }
        }
        L.role.assign ((size_t) L.steps, '.');
        L.isPulse.assign ((size_t) L.steps, 0);
        L.maxPulse = 0;
        for (size_t p = 0; p < L.pulseStart.size(); ++p)
        {
            L.isPulse[(size_t) L.pulseStart[p]] = 1;
            L.maxPulse = std::max (L.maxPulse, L.pulseLen[p]);
            L.quarterPulses = L.quarterPulses && L.pulseLen[p] == 4 && L.pulseStart[p] % 4 == 0;
        }
        for (auto& sg : L.supers)
        {
            const int a = L.pulseStart[(size_t) sg.front()];
            L.role[(size_t) a] = 'K';
            if (sg.size() >= 2) L.role[(size_t) L.pulseStart[(size_t) sg.back()]] = 'S';
            if (sg.size() == 3) L.role[(size_t) L.pulseStart[(size_t) sg[1]]] = 'W';
            if (sg.size() == 1 && L.pulseLen[(size_t) sg[0]] >= 4)
            {
                const int mid = a + (L.pulseLen[(size_t) sg[0]] / 2) / 2 * 2;
                L.role[(size_t) mid] = 'S';
            }
        }
        return L;
    }
};

struct Genre
{
    const char* name;
    const char* group;      // for the UI
    int eighthsPerBar;      // length of the hand-written patterns: 8 = 4/4, 9 = 9/8
    float swing8, swing16;  // default swing amounts (0 straight .. 1 full triplet)
    std::vector<Groove> lvl[4];   // 0 = intro / very light, 1 light, 2 medium, 3 full
    std::vector<Fill> smallFills, bigFills;
    int crashPitch = Crash;
    bool jazzComping = false;     // random snare/kick comping instead of fixed backbeat
    bool kickFollow = true;       // "follow the song" allowed
    float layBackMs = 0.0f;       // snare/clap played this much behind the grid (hats half of it)
    int velOffset = 0;            // softer / harder overall
    bool lofi = false;            // preview kit sounds dusty (vinyl) by default
    Meter native;                 // the meter the patterns above are written in
    Synth syn;                    // how to play the style in other meters
};

inline const std::vector<Genre>& genres()
{
    static const std::vector<Genre> g = [] {
        std::vector<Genre> v;
        // ------------------------------------------------------------------ Jazz Swing
        {
            Genre G { "Jazz Swing", "Jazz", 8, 1.0f, 0.0f };
            G.jazzComping = true; G.kickFollow = false; G.crashPitch = Crash;
            G.syn.jazzRide = true; G.syn.kick = Synth::Jazz; G.syn.fill = Synth::JazzFill; G.syn.backFrom = 9;
            for (auto& t : G.syn.tk) t = Ride;
            G.lvl[0] = { { { { Ride, "x...x.x.x...x.x." }, { HatPedal, "....x.......x..." } } } };
            G.lvl[1] = { { { { Ride, "x...x.x.x...x.x." }, { HatPedal, "....x.......x..." }, { Kick, "g...g...g...g..." } } } };
            G.lvl[2] = { { { { Ride, "X...x.x.X...x.x." }, { HatPedal, "....x.......x..." }, { Kick, "g...g...g...g..." } } } };
            G.lvl[3] = { { { { Ride, "X...X.x.X...X.x." }, { HatPedal, "....x.......x..." }, { Kick, "g...g...g...g..." } } } };
            G.smallFills = { { { { Snare, "............x.x." }, { Kick, "..............x." } }, 1 },
                             { { { Snare, "..........g.x.x." }, { TomFloor, "..............x." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x.x." }, { TomMid, "..........x....." }, { TomFloor, "............x.x." }, { Kick, "..............X." } }, 2 },
                           { { { Snare, "x.x.x.x.g.x.x.X." }, { TomFloor, "......x.....x..." }, { Kick, "..............X." } }, 4 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Jazz Ballad (brush-like)
        {
            Genre G { "Jazz Ballad", "Jazz", 8, 1.0f, 0.0f };
            G.jazzComping = false; G.kickFollow = false;
            G.syn.brushes = true; G.syn.kick = Synth::Jazz; G.syn.fill = Synth::JazzFill; G.syn.backFrom = 9;
            G.syn.tk[0] = G.syn.tk[1] = 0; G.syn.tk[2] = G.syn.tk[3] = Ride;
            G.lvl[0] = { { { { Snare, "g...g...g...g..." } } } };
            G.lvl[1] = { { { { Snare, "g.g.g.g.g.g.g.g." }, { HatPedal, "....x.......x..." }, { Kick, "g.......g......." } } } };
            G.lvl[2] = { { { { Snare, "g.g.x.g.g.g.x.g." }, { HatPedal, "....x.......x..." }, { Kick, "g.......g......." }, { Ride, "x...x.x.x...x.x." } } } };
            G.lvl[3] = { { { { Ride, "x...x.x.x...x.x." }, { Snare, "g...x.g.g...x.g." }, { HatPedal, "....x.......x..." }, { Kick, "x.......g......." } } } };
            G.smallFills = { { { { Snare, "............g.x." } }, 1 } };
            G.bigFills = { { { { Snare, "........g.g.x.x." }, { TomFloor, "..............x." } }, 2 } };
            G.crashPitch = Ride;
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Pop
        {
            Genre G { "Pop", "Pop / Rock", 8, 0.0f, 0.0f };
            G.syn.kick = Synth::Pop; G.syn.backLight = SideStick;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x..............." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x......." }, { SideStick, "....x.......x..." } } },
                         { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x.x....." }, { SideStick, "....x.......x..." } } } };
            G.lvl[2] = { { { { HatClosed, "X.x.X.x.X.x.X.x." }, { Kick, "x.....x.x......." }, { Snare, "....X.......X..." } } },
                         { { { HatClosed, "X.x.X.x.X.x.X.x." }, { Kick, "x.....x.x.x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[3] = { { { { HatOpen, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x.....x." }, { Snare, "....X.......X..." } } },
                         { { { HatOpen, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x.x....." }, { Snare, "....X.......X..." } } } };
            G.smallFills = { { { { Snare, "............x.x." }, { Kick, "............x..." } }, 1 },
                             { { { Snare, "..........x.xx.x" } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x.x." }, { TomHigh, "..........x....." }, { TomMid, "............x..." }, { TomFloor, "..............x." }, { Kick, "........x.......", } }, 2 },
                           { { { Snare, "xxxx............" }, { TomHigh, "....xx.........." }, { TomMid, "......xx........" }, { TomFloor, "........x.x.x.x." }, { Kick, "x.......x...x..." } }, 4 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Rock
        {
            Genre G { "Rock", "Pop / Rock", 8, 0.0f, 0.0f };
            G.syn.kick = Synth::Rock; G.syn.tk[3] = Ride;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x......." }, { Snare, "....x.......x..." } } } };
            G.lvl[2] = { { { { HatClosed, "X.x.X.x.X.x.X.x." }, { Kick, "x.......x.x....." }, { Snare, "....X.......X..." } } },
                         { { { HatClosed, "X.x.X.x.X.x.X.x." }, { Kick, "x.x.....x.x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[3] = { { { { Ride, "X.x.X.x.X.x.X.x." }, { Kick, "x.x.....x.x....." }, { Snare, "....X.......X..." } } },
                         { { { HatOpen, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x.xx...." }, { Snare, "....X.......X..." } } } };
            G.smallFills = { { { { Snare, "............xxxx" } }, 1 },
                             { { { Snare, "............x.x." }, { TomFloor, "..............x." } }, 1 } };
            G.bigFills = { { { { Snare, "........xxxx...." }, { TomMid, "............xx.." }, { TomFloor, "..............xx" }, { Kick, "........x...x..." } }, 2 },
                           { { { Snare, "x.x.x.x.........", }, { TomHigh, "........x.x....." }, { TomMid, "...........x.x.." }, { TomFloor, "..............XX" }, { Kick, "x...x...x...x..." } }, 4 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Boom Bap
        {
            Genre G { "Boom Bap", "Hip-hop", 8, 0.0f, 0.55f };
            G.syn.kick = Synth::HipHop; G.syn.ghosts = true; G.syn.fill = Synth::Sparse; G.syn.tk[3] = HatClosed; G.syn.openHatEnd = true;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[2] = { { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x.....x...x....." }, { Snare, "....X.......X..." } } },
                         { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x.x.......x..x.." }, { Snare, "....X.......X..." } } } };
            G.lvl[3] = { { { { HatClosed, "x.xgx.xgx.xgx.xo" }, { Kick, "x.....x...x..x.." }, { Snare, "....X.......X..g" } } },
                         { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x.x...x...x....." }, { Snare, "....X..g....X..." } } } };
            G.smallFills = { { { { Snare, "............X..x" } }, 1 } };
            G.bigFills = { { { { Snare, "........x...X.xx" }, { Kick, "........x.x....." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Trap (half-time)
        {
            Genre G { "Trap", "Hip-hop", 8, 0.0f, 0.0f };
            G.syn.kick = Synth::HipHop; G.syn.back = G.syn.backLight = Clap; G.syn.halfTime = true; G.syn.fill = Synth::Rolls;
            G.syn.tk[3] = HatClosed; G.syn.tkSub[2] = G.syn.tkSub[3] = 1; G.syn.openHatEnd = true;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x....." }, { Clap, "........X......." } } } };
            G.lvl[2] = { { { { HatClosed, "xxxxxxxxxxxxx3xx" }, { Kick, "x.....x...x....." }, { Clap, "........X......." } } },
                         { { { HatClosed, "xxxxxxx2xxxxxxxx" }, { Kick, "x..x......x..x.." }, { Clap, "........X......." } } } };
            G.lvl[3] = { { { { HatClosed, "xxxx3xxxxxxx3x2x" }, { Kick, "x.....x...x..x.." }, { Clap, "........X......." }, { HatOpen, "..............x." } } },
                         { { { HatClosed, "xx2xxxxx3xxxxxx3" }, { Kick, "x..x....x.x....." }, { Clap, "........X......." } } } };
            G.smallFills = { { { { HatClosed, "............3333" }, { Clap, "..............x." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.xxxx" }, { HatClosed, "........3333...." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Trip-Hop (Bristol: slow, laid back, sparse, dusty)
        {
            Genre G { "Trip-Hop", "Hip-hop", 8, 0.0f, 0.3f };
            G.layBackMs = 22.0f; G.velOffset = -14; G.lofi = true;
            G.syn.kick = Synth::HipHop; G.syn.ghosts = true; G.syn.fill = Synth::Sparse; G.syn.tk[3] = HatClosed;
            G.syn.extra = Shaker; G.syn.extraFrom = 3; G.syn.openHatEnd = true;
            G.lvl[0] = { { { { HatClosed, "x...x...x...x..." }, { Kick, "x..............." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x....." }, { Snare, "....x.......x..." } } } };
            G.lvl[2] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x......x..x....." }, { Snare, "....X..g....X..." } } },
                         { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x..x.." }, { Snare, "....X.......X.g." } } } };
            G.lvl[3] = { { { { HatClosed, "x.xgx.xgx.xgx.xo" }, { Kick, "x......x..x....." }, { Snare, "....X..g.g..X..." }, { Shaker, "..x...x...x...x." } } },
                         { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x.x.......x..x.." }, { Snare, "....X..g....X.g." }, { Shaker, "..x...x...x...x." } } } };
            G.smallFills = { { { { Snare, "............g.gx" } }, 1 },
                             { { { Snare, "..............gX" }, { Kick, "............x..." } }, 1 } };
            G.bigFills = { { { { Snare, "........g...x.gX" }, { TomFloor, "..........x....." }, { Kick, "........x......." } }, 2 } };
            G.crashPitch = Crash;
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Funk
        {
            Genre G { "Funk", "Funk / Latin / Türk", 8, 0.0f, 0.2f };
            G.syn.kick = Synth::HipHop; G.syn.ghosts = true; G.syn.tkGhost16 = true; G.syn.tk[3] = HatClosed; G.syn.openHatEnd = true;
            G.lvl[0] = { { { { HatClosed, "xgxgxgxgxgxgxgxg" } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[2] = { { { { HatClosed, "xgxgxgxgxgxgxgxg" }, { Kick, "x.x.......x..x.." }, { Snare, "....X..g.g..X..g" } } },
                         { { { HatClosed, "xgxgxgxgxgxgxgxg" }, { Kick, "x..x......x....." }, { Snare, "....X.g..g..X.g." } } } };
            G.lvl[3] = { { { { HatClosed, "XgxgXgxoXgxgXgxg" }, { Kick, "x.x...x...x..x.." }, { Snare, "....X..g.g..X..g" } } },
                         { { { HatClosed, "XgxgXgxgXgxoXgxg" }, { Kick, "x..x..x...x....." }, { Snare, "....X.g..g..X.gg" } } } };
            G.smallFills = { { { { Snare, "............xgxx" } }, 1 } };
            G.bigFills = { { { { Snare, "........xgxgx..." }, { TomMid, ".............x.." }, { TomFloor, "..............xx" } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Bossa Nova
        {
            Genre G { "Bossa Nova", "Funk / Latin / Türk", 8, 0.0f, 0.0f };
            G.kickFollow = false;
            G.syn.kick = Synth::Bossa; G.syn.back = G.syn.backLight = SideStick; G.syn.backFrom = 0; G.syn.tkGhost16 = true;
            G.syn.tk[3] = Ride; G.syn.fill = Synth::Latin;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { SideStick, "x..x..x...x..x.." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { SideStick, "x..x..x...x..x.." }, { Kick, "x..x....x..x...." } } } };
            G.lvl[2] = { { { { HatClosed, "xgxgxgxgxgxgxgxg" }, { SideStick, "x..x..x...x..x.." }, { Kick, "x..x....x..x...." } } } };
            G.lvl[3] = { { { { Ride, "x.x.x.x.x.x.x.x." }, { SideStick, "x..x..x...x..x.." }, { Kick, "x..x....x..x...." } } } };
            G.smallFills = { { { { SideStick, "............x.x." } }, 1 } };
            G.bigFills = { { { { Snare, "........g.x.g.x." }, { TomFloor, "..............x." } }, 2 } };
            G.crashPitch = Ride;
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Roman 9/8 (2+2+2+3)
        {
            Genre G { "Roman 9/8", "Funk / Latin / Türk", 9, 0.0f, 0.0f };
            G.native.num = 9; G.native.den = 8; G.native.groups = { 2, 2, 2, 3 };
            G.syn.kick = Synth::Turkish; G.syn.ghosts = true; G.syn.backLight = SideStick; G.syn.backFrom = 0; G.syn.tk[0] = 0;
            G.lvl[0] = { { { { Kick, "x.......x........." }, { SideStick, "....x.......x.x..." } } } };
            G.lvl[1] = { { { { Kick, "x.......x........." }, { Snare, "....x.......x.x..." }, { HatClosed, "x.x.x.x.x.x.x.x.x." } } } };
            G.lvl[2] = { { { { Kick, "x.......x........." }, { Snare, "....X.......x.X..." }, { HatClosed, "x.x.x.x.x.x.x.x.x." }, { Snare + 0, "..g...g.........g." } } } };
            G.lvl[3] = { { { { Kick, "x...x...x...x....." }, { Snare, "....X.......X.X..." }, { HatOpen, "x.x.x.x.x.x.x.x.x." }, { Snare + 0, "..g...g.........g." } } } };
            G.smallFills = { { { { Snare, "............x.x.x." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x....." }, { TomMid, "..............x..." }, { TomFloor, "................x." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Çiftetelli (8/8: 3+3+2)
        {
            Genre G { "Çiftetelli", "Funk / Latin / Türk", 8, 0.0f, 0.0f };
            G.native.num = 8; G.native.den = 8; G.native.groups = { 3, 3, 2 };
            G.syn.kick = Synth::Turkish; G.syn.ghosts = true; G.syn.backLight = SideStick; G.syn.backFrom = 0; G.syn.tk[0] = 0;
            G.lvl[0] = { { { { Kick, "x.......x......." }, { SideStick, "......x.....x..." } } } };
            G.lvl[1] = { { { { Kick, "x.......x......." }, { Snare, "......x.....x..." }, { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[2] = { { { { Kick, "x.......x......." }, { Snare, "......X.....X.x." }, { HatClosed, "x.x.x.x.x.x.x.x." }, { Snare + 0, "..g.........g..." } } } };
            G.lvl[3] = { { { { Kick, "x.....x.x......." }, { Snare, "......X.....X.x." }, { HatOpen, "x.x.x.x.x.x.x.x." }, { Snare + 0, "..g.g.......g..." } } } };
            G.smallFills = { { { { Snare, "............xxx." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x..." }, { TomMid, "............x..." }, { TomFloor, "..............x." } }, 2 } };
            v.push_back (G);
        }
        return v;
    }();
    return g;
}

//==============================================================================
// Patterns for a genre in a meter it has no hand-written patterns for.
struct PatternSet { std::vector<Groove> lvl[4]; std::vector<Fill> smallFills, bigFills; };

// true when the genre's own patterns fit the meter (same bar length, same beats)
inline bool usesOwnPatterns (const Genre& G, const Meter& m)
{
    if (m.steps() != G.native.steps()) return false;
    const auto a = BarLayout::of (G.native), b = BarLayout::of (m);
    if (a.pulseStart == b.pulseStart) return true;
    return G.native.steps() == 16 && b.quarterPulses;   // 4/4-length patterns also serve 2/2 and 8/8 (2+2+2+2)
}

inline PatternSet buildPatterns (const Genre& G, const BarLayout& L)
{
    PatternSet out;
    const auto& Y = G.syn;
    const int n = L.steps, P = (int) L.pulseStart.size();
    auto blank = [n] { return std::string ((size_t) n, '.'); };
    auto put = [n] (std::string& s, int st, char c) { if (st >= 0 && st < n) s[(size_t) st] = c; };
    auto putIfFree = [&] (std::string& s, int st, char c) { if (st >= 0 && st < n && s[(size_t) st] == '.' && L.role[(size_t) st] == '.') s[(size_t) st] = c; };
    auto start = [&] (int p) { return L.pulseStart[(size_t) p]; };
    auto len = [&] (int p) { return L.pulseLen[(size_t) p]; };
    auto roleOf = [&] (int p) { return L.role[(size_t) start (p)]; };
    std::vector<int> sSteps;
    for (int st = 0; st < n; ++st) if (L.role[(size_t) st] == 'S') sSteps.push_back (st);

    for (int lv = 0; lv < 4; ++lv)
        for (int v = 0; v < (lv >= 2 ? 2 : 1); ++v)
        {
            Groove gr;
            // ---- time keeper
            if (Y.jazzRide)
            {
                std::string r = blank(), hp = blank();
                for (int p = 0; p < P; ++p)
                {
                    put (r, start (p), lv >= 2 && roleOf (p) == 'K' ? 'X' : 'x');
                    if (roleOf (p) == 'S' || (P == 1)) { put (r, L.and8 (p), 'x'); put (hp, start (p), 'x'); }
                }
                gr.lanes.push_back ({ Ride, r });
                gr.lanes.push_back ({ HatPedal, hp });
            }
            else if (Y.brushes && lv <= 2)
            {
                std::string sn = blank(), hp = blank();
                for (int p = 0; p < P; ++p)
                    for (int k = 0; k < len (p); k += 2)
                        if (k == 0 || lv >= 1) put (sn, start (p) + k, 'g');
                if (lv == 2) for (int st : sSteps) put (sn, st, 'x');
                if (lv >= 1) for (int st : sSteps) put (hp, st, 'x');
                gr.lanes.push_back ({ Snare, sn });
                if (lv >= 1) gr.lanes.push_back ({ HatPedal, hp });
                if (lv == 2) { std::string r = blank(); for (int p = 0; p < P; ++p) { put (r, start (p), 'x'); if (roleOf (p) == 'S') put (r, L.and8 (p), 'x'); } gr.lanes.push_back ({ Ride, r }); }
            }
            else if (Y.tk[lv] != 0)
            {
                std::string h = blank();
                const int sub = Y.tkSub[lv];
                for (int p = 0; p < P; ++p)
                    for (int k = 0; k < len (p); ++k)
                    {
                        const int st = start (p) + k;
                        if (sub >= 4) { if (k % 4 == 0) put (h, st, 'x'); }
                        else if (sub == 2) { if (k % 2 == 0) put (h, st, 'x'); else if (Y.tkGhost16 && lv >= 2) put (h, st, 'g'); }
                        else put (h, st, 'x');
                    }
                if (Y.fill == Synth::Rolls && sub == 1 && lv >= 2)
                {
                    const int p = v == 0 ? P - 1 : std::max (0, P - 2);
                    put (h, start (p) + len (p) - 3, '3');
                    if (lv == 3) put (h, start (0) + len (0) - 1, '2');
                }
                if (Y.brushes && lv == 3) {}   // ride below
                if (Y.openHatEnd && lv == 3 && v == 0 && (Y.tk[lv] == HatClosed)) put (h, L.and8 (P - 1) >= 0 ? L.and8 (P - 1) : n - 1, 'o');
                gr.lanes.push_back ({ Y.tk[lv], h });
                if (Y.brushes && lv == 3)
                {
                    std::string sn = blank(), hp = blank();
                    for (int st : sSteps) { put (sn, st, 'x'); put (hp, st, 'x'); }
                    for (int p = 0; p < P; ++p) if (roleOf (p) == 'K') put (sn, L.and8 (p), 'g');
                    gr.lanes.push_back ({ Snare, sn }); gr.lanes.push_back ({ HatPedal, hp });
                }
            }

            // ---- kick
            std::string k = blank();
            switch (Y.kick)
            {
                case Synth::Jazz:
                    if (lv >= 1) for (int p = 0; p < P; ++p) put (k, start (p), Y.brushes && lv == 3 && p == 0 ? 'x' : 'g');
                    break;
                case Synth::Bossa:
                    if (lv >= 1)
                        for (int p = 0; p < P; ++p)
                            if (roleOf (p) == 'K') { put (k, start (p), 'x'); put (k, start (p) + (int) std::lround (len (p) * 0.75), 'x'); }
                    break;
                case Synth::HipHop:
                    put (k, 0, 'x');
                    if (lv >= 1)
                        for (int p = 1; p < P; ++p)
                            if (roleOf (p) == 'K') put (k, L.and8 (p) >= 0 ? L.and8 (p) : start (p), 'x');   // syncopated: on the "and"
                    if (lv >= 2)
                    {
                        if (v == 0 || lv == 3)
                            for (int p = 1; p < P; ++p) if (roleOf (p) == 'K') putIfFree (k, L.and8 (p - 1), 'x');
                        if (v == 1) { putIfFree (k, L.and8 (0), 'x'); if (! sSteps.empty()) putIfFree (k, sSteps.back() + 1, 'x'); }
                        if (lv == 3 && v == 0 && ! sSteps.empty()) putIfFree (k, sSteps.back() + 1, 'x');
                    }
                    break;
                default:   // Rock, Pop, Turkish
                    if (lv == 0) { if (Y.kick != Synth::Rock) put (k, 0, 'x'); break; }
                    for (int p = 0; p < P; ++p) if (roleOf (p) == 'K') put (k, start (p), 'x');
                    if (Y.kick == Synth::Turkish && lv >= 3) for (int p = 0; p < P; ++p) if (roleOf (p) == 'W') put (k, start (p), 'x');
                    if (lv >= 2)
                    {
                        if (v == 0 || lv == 3)   // push into the next strong beat
                            for (int p = 1; p < P; ++p) if (roleOf (p) == 'K') putIfFree (k, L.and8 (p - 1), 'x');
                        if (v == 1 || lv == 3)   // "1 &"
                            for (int p = 0; p < P; ++p) if (roleOf (p) == 'K') putIfFree (k, L.and8 (p), 'x');
                        if (lv == 3 && v == 0) putIfFree (k, L.and8 (P - 1), 'x');   // into the next bar
                    }
                    break;
            }
            if (k.find_first_not_of ('.') != std::string::npos) gr.lanes.push_back ({ Kick, k });

            // ---- backbeat
            if (lv >= Y.backFrom)
            {
                const int voice = lv <= 1 ? Y.backLight : Y.back;
                std::string b = blank();
                if (Y.kick == Synth::Bossa)
                {
                    // clave-like 3+3+2 inside each strong-weak group
                    for (auto& sg : L.supers)
                    {
                        const int a = start (sg.front()), e = start (sg.back()) + len (sg.back()), sl = e - a;
                        put (b, a, 'x'); put (b, a + (int) std::lround (sl * 3.0 / 8.0), 'x');
                        if (sl >= 8) put (b, a + (int) std::lround (sl * 6.0 / 8.0), 'x');
                    }
                }
                else if (Y.halfTime)
                {
                    int best = -1;
                    for (int p = 1; p < P; ++p) if (best < 0 || std::abs (start (p) * 2 - n) <= std::abs (best * 2 - n)) best = start (p);
                    if (best < 0) best = n / 2 / 2 * 2;
                    put (b, best, 'X');
                }
                else
                {
                    for (int st : sSteps) put (b, st, lv >= 2 ? 'X' : 'x');
                    if (Y.kick == Synth::Turkish)
                        for (int p = 0; p < P; ++p) if (roleOf (p) == 'S' && len (p) == 6) put (b, start (p) + 4, 'x');
                    if (lv == 3 && (Y.kick == Synth::Rock || Y.kick == Synth::Pop))
                        for (int p = 0; p < P; ++p) if (roleOf (p) == 'W') put (b, start (p), 'g');
                }
                if (Y.ghosts && lv >= 2)
                {
                    for (int p = 0; p < P; ++p)
                        if (roleOf (p) == 'S' && len (p) >= 4) putIfFree (b, start (p) + 3, 'g');
                    if (v == 1) for (int st : sSteps) putIfFree (b, st - 1, 'g');
                    if (lv == 3) for (int p = 1; p < P; ++p) if (roleOf (p) == 'K') putIfFree (b, start (p) + 1, 'g');
                }
                if (b.find_first_not_of ('.') != std::string::npos) gr.lanes.push_back ({ voice, b });
            }
            // ---- extra (shaker on the off-beats)
            if (Y.extra != 0 && lv >= Y.extraFrom)
            {
                std::string x = blank();
                for (int p = 0; p < P; ++p) put (x, L.and8 (p), 'x');
                gr.lanes.push_back ({ Y.extra, x });
            }
            out.lvl[lv].push_back (gr);
        }

    // ---- fills: a small one over the last beat, a big one over the last strong-weak group (or the whole bar)
    auto region = [&] (int fromPulse) { return start (std::clamp (fromPulse, 0, P - 1)); };
    int smallFrom = P - 1;
    if (len (smallFrom) < 4 && P >= 2) smallFrom = P - 2;
    const int smallA = region (smallFrom);
    const int bigA = start (L.supers.back().front()) == 0 && P >= 2 ? start (P / 2) : start (L.supers.back().front());

    auto makeFill = [&] (int a, bool big, int variant) -> Fill
    {
        Fill f; f.len = n - a; f.beats = 0;
        const int fl = n - a;
        std::string sn = blank(), t1 = blank(), t2 = blank(), t3 = blank(), kk = blank(), hh = blank(), cl = blank();
        auto pulsesIn = [&] (std::string& s, char c) { for (int p = 0; p < P; ++p) if (start (p) >= a) put (s, start (p), c); };
        switch (Y.fill)
        {
            case Synth::JazzFill:
                for (int st = a; st < n; st += 2) put (sn, st, big || variant == 0 ? 'x' : 'g');
                if (big) { put (t2, a + (fl / 2) / 2 * 2, 'x'); put (t3, n - 2, 'x'); put (t3, n - 4, 'x'); put (kk, n - 2, 'X'); }
                else { put (sn, n - 2, 'x'); if (variant == 1) put (t3, n - 2, 'x'); else put (kk, n - 2, 'x'); }
                f.lanes = { { Snare, sn }, { TomMid, t2 }, { TomFloor, t3 }, { Kick, kk } };
                break;
            case Synth::Sparse:
                if (big) { put (sn, a, 'x'); put (sn, a + (fl / 2) / 2 * 2, 'X'); put (sn, n - 2, 'x'); put (sn, n - 1, 'x'); put (kk, a, 'x'); put (kk, a + 2, 'x'); }
                else { put (sn, a, 'X'); put (sn, n - 1, 'x'); if (variant == 1) { put (sn, a, 'g'); put (sn, n - 2, 'g'); put (sn, n - 1, 'X'); } }
                f.lanes = { { Snare, sn }, { Kick, kk } };
                break;
            case Synth::Rolls:
                if (big)
                {
                    const int mid = a + (fl / 2) / 2 * 2;
                    for (int st = a; st < mid; st += 2) put (sn, st, 'x');
                    for (int st = mid; st < n; ++st) put (sn, st, 'x');
                    for (int st = a; st < mid; ++st) put (hh, st, '3');
                }
                else { for (int st = a; st < n; ++st) put (hh, st, '3'); put (cl, n - 2, 'x'); }
                f.lanes = { { Snare, sn }, { HatClosed, hh }, { Clap, cl } };
                break;
            case Synth::Latin:
                if (big) { for (int st = a; st < n; st += 2) put (sn, st, ((st - a) / 2) % 2 ? 'x' : 'g'); put (t3, n - 2, 'x'); f.lanes = { { Snare, sn }, { TomFloor, t3 } }; }
                else { for (int st = a; st < n; st += 2) put (sn, st, 'x'); f.lanes = { { SideStick, sn } }; }
                break;
            default:   // Toms
                if (! big)
                {
                    if (variant == 0) { for (int st = a; st < n; st += 2) put (sn, st, 'x'); put (kk, a, 'x'); }
                    else for (int st = a; st < n; ++st) put (sn, st, 'x');
                    put (sn, n - 1 - (variant == 0 ? 1 : 0), 'X');
                    f.lanes = { { Snare, sn }, { Kick, kk } };
                }
                else
                {
                    // snare, then down the toms: high, mid, floor
                    std::string* parts[4] = { &sn, &t1, &t2, &t3 };
                    for (int st = a; st < n; ++st)
                    {
                        const int part = std::min (3, (st - a) * 4 / std::max (1, fl));
                        const bool sixteenths = fl <= 8 || (st - a) * 2 >= fl;
                        if (sixteenths || (st - a) % 2 == 0) put (*parts[part], st, 'x');
                    }
                    put (t3, n - 1, 'X');
                    pulsesIn (kk, 'x');
                    f.lanes = { { Snare, sn }, { TomHigh, t1 }, { TomMid, t2 }, { TomFloor, t3 }, { Kick, kk } };
                }
                break;
        }
        // drop empty lanes
        f.lanes.erase (std::remove_if (f.lanes.begin(), f.lanes.end(), [] (const Lane& l) { return l.pat.find_first_not_of ('.') == std::string::npos; }), f.lanes.end());
        return f;
    };
    out.smallFills = { makeFill (smallA, false, 0), makeFill (smallA, false, 1) };
    out.bigFills = { makeFill (bigA, true, 0) };
    if (n <= 24 && bigA > 0 && P >= 3) out.bigFills.push_back (makeFill (start (1), true, 1));   // a longer one
    return out;
}

//==============================================================================
class Generator
{
public:
    std::vector<Note> generate (const Analysis& A, const GenOptions& o)
    {
        notes.clear();
        rng.seed (o.seed * 2654435761u + 17u);
        const auto& G = genres()[(size_t) std::clamp (o.genre, 0, (int) genres().size() - 1)];
        layout = BarLayout::of (A.meter);
        const int steps = layout.steps;
        // the genre's own patterns in its own meter, built ones in any other
        PatternSet built;
        const bool own = usesOwnPatterns (G, A.meter);
        if (! own) built = buildPatterns (G, layout);
        const std::vector<Groove>* lvls = own ? G.lvl : built.lvl;
        const auto& smallFills = own ? G.smallFills : built.smallFills;
        const auto& bigFills = own ? G.bigFills : built.bigFills;
        // 8th swing only where the beats are quarters; 16th swing not in x/16
        float sw8 = o.swing >= 0 ? o.swing : G.swing8;
        float sw16 = o.swing >= 0 ? o.swing * 0.6f : G.swing16;
        if (! layout.quarterPulses) sw8 = 0.0f;
        if (A.meter.den >= 16) sw16 = 0.0f;
        layBack = G.layBackMs; velOffset = G.velOffset;

        for (size_t si = 0; si < A.sections.size(); ++si)
        {
            const auto& S = A.sections[si];
            const Section* next = si + 1 < A.sections.size() ? &A.sections[si + 1] : nullptr;
            const bool lastSection = next == nullptr;
            int level = std::clamp (S.intensity, 0, 3);
            if (S.label == "Intro") level = std::min (level, 1) - (o.introTacet ? 10 : 0);
            for (int b = 0; b < S.numBars; ++b)
            {
                const int bar = S.startBar + b;
                const bool lastBar = b == S.numBars - 1;
                const bool phraseEnd = ! lastBar && ((b + 1) % 8 == 0) && S.numBars > 8;
                if (level < 0) continue;   // tacet intro

                // pick the groove for this bar: alternate variants per 2 bars, keep it steady otherwise
                const auto& pool = lvls[(size_t) level].empty() ? lvls[1] : lvls[(size_t) level];
                const size_t vi = pool.size() > 1 ? (size_t) (((b / 2) + (o.complexity > 0.6f ? b : 0)) % (int) pool.size()) : 0;
                const Groove& gr = pool[vi];

                // fill decision
                const Fill* fill = nullptr;
                if (lastBar && ! lastSection)
                {
                    const bool intoBigger = next->intensity > S.intensity || next->label == "Chorus";
                    const float chanceBig = intoBigger ? 0.35f + 0.65f * o.fills : 0.15f * o.fills;
                    const float chanceSmall = 0.4f + 0.6f * o.fills;
                    if (! bigFills.empty() && uniform() < chanceBig) fill = &pick (bigFills, o.fills > 0.75f && intoBigger);
                    else if (! smallFills.empty() && uniform() < chanceSmall) fill = &pick (smallFills, false);
                }
                else if (phraseEnd && ! smallFills.empty() && uniform() < 0.6f * o.fills)
                    fill = &pick (smallFills, false);
                else if (! lastBar && (b % 4) == 3 && o.fills > 0.85f && ! smallFills.empty() && uniform() < 0.3f)
                    fill = &pick (smallFills, false);

                const int fillFromStep = fill ? std::max (0, steps - fill->stepsLong()) : steps;

                // groove (cut where the fill starts)
                for (const auto& L : gr.lanes)
                {
                    if (L.pitch == Kick && G.jazzComping) { lane (A, bar, steps, L, 0, fillFromStep, o, sw8, sw16, level); continue; }
                    lane (A, bar, steps, L, 0, fillFromStep, o, sw8, sw16, level);
                }
                // keep time-keeping cymbals going through small fills
                if (fill && fill->stepsLong() <= std::max (4, layout.maxPulse))
                    for (const auto& L : gr.lanes)
                        if (L.pitch == Ride || L.pitch == HatClosed || L.pitch == HatOpen || L.pitch == HatPedal)
                            lane (A, bar, steps, L, fillFromStep, steps, o, sw8, sw16, level);
                if (fill)
                    for (const auto& L : fill->lanes) lane (A, bar, steps, L, fillFromStep, steps, o, sw8, sw16, 3, true);

                if (G.jazzComping) jazzComp (A, bar, steps, fillFromStep, level, o, sw8);
                complexityExtras (A, G, bar, steps, fillFromStep, level, o, sw8, sw16);
                if (G.kickFollow && o.follow > 0.01f && level >= 1) followKick (A, bar, steps, fillFromStep, o, sw8, sw16);

                // section start: crash + kick (not on the very first bar of a quiet intro)
                const bool wantCrash = G.lofi ? (si > 0 && S.label == "Chorus")              // understated styles: only into a chorus
                                              : (level >= 2 || (si > 0 && S.label == "Chorus"));
                if (b == 0 && wantCrash)
                {
                    removeAt (bar, 0.0f, { HatClosed, HatOpen, Ride });
                    add (A, bar, 0, G.crashPitch, 112, o, sw8, sw16, steps);
                    if (G.crashPitch != Ride || level >= 2) add (A, bar, 0, Kick, 105, o, sw8, sw16, steps);
                }
            }
        }
        // ending
        if (o.endHit && ! A.sections.empty())
        {
            const auto& L = A.sections.back();
            const int endBar = L.startBar + L.numBars;
            const double t = A.barStart (endBar);
            if (t < A.musicEnd + 0.5)
            {
                Note c { t, G.crashPitch, 118, 1.5, endBar, 0 }; notes.push_back (c);
                Note k { t, Kick, 112, 0.2, endBar, 0 }; notes.push_back (k);
            }
        }
        std::sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.time < b.time || (a.time == b.time && a.pitch < b.pitch); });
        dedupe();
        return notes;
    }

private:
    float uniform() { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng); }
    float gauss() { return std::normal_distribution<float> (0.0f, 1.0f) (rng); }

    const Fill& pick (const std::vector<Fill>& v, bool preferLongest)
    {
        if (preferLongest) { size_t bi = 0; for (size_t i = 1; i < v.size(); ++i) if (v[i].stepsLong() > v[bi].stepsLong()) bi = i; return v[bi]; }
        return v[(size_t) std::uniform_int_distribution<int> (0, (int) v.size() - 1) (rng)];
    }

    // swing: on 8ths, the off-beat 8th moves towards the third triplet; on 16ths the off 16ths move later
    static double swung (double step, float sw8, float sw16)
    {
        const double beat = std::floor (step / 4.0) * 4.0;
        const double in = step - beat;                       // 0..4 sixteenths inside the beat
        // 8th swing: the off-beat 8th (16th #2) moves from 2 towards 8/3 (triplet); the rest is stretched piecewise
        const double mid = 2.0 + sw8 * (8.0 / 3.0 - 2.0);
        double pos = in <= 2.0 ? in * mid / 2.0 : mid + (in - 2.0) * (4.0 - mid) / 2.0;
        // 16th swing: off 16ths later (up to a third of a 16th)
        const double frac = std::fmod (in, 2.0);
        if (sw16 > 0.0f && std::abs (frac - 1.0) < 1e-6) pos += sw16 * 0.333;
        return beat + pos;
    }

    void add (const Analysis& A, int bar, double step, int pitch, int vel, const GenOptions& o, float sw8, float sw16, int /*steps*/)
    {
        const double s = swung (step, sw8, sw16);
        double t = A.stepTime (bar, s);
        const bool cymbal = pitch == HatClosed || pitch == HatOpen || pitch == Ride || pitch == HatPedal || pitch == Shaker;
        t += gauss() * o.humanize * (cymbal ? 0.004 : 0.007);
        // "laid back": the backbeat sits behind the grid, hats a little less
        if (pitch == Snare || pitch == Clap || pitch == SideStick) t += layBack * 0.001;
        else if (cymbal) t += layBack * 0.0005;
        int v = vel + velOffset + (int) std::lround (gauss() * o.humanize * 9.0);
        notes.push_back ({ std::max (0.0, t), pitch, std::clamp (v, 1, 127), pitch == Crash || pitch == Crash2 ? 1.2 : 0.1, bar, (float) step });
    }

    void lane (const Analysis& A, int bar, int steps, const Lane& L, int from, int to, const GenOptions& o, float sw8, float sw16, int level, bool isFill = false)
    {
        const int n = (int) L.pat.size();
        for (int st = from; st < to && st < steps; ++st)
        {
            const char c = L.pat[st % std::max (1, n)];
            if (c == '.') continue;
            int vel = c == 'X' ? 118 : c == 'g' ? 34 : 92;
            if (level <= 1 && c != 'g') vel -= 14;
            if (! isFill && (L.pitch == HatClosed || L.pitch == Ride || L.pitch == HatOpen))
                vel += layout.pulseAt (st) ? 8 : (st % 2 == 0 ? 0 : -14);     // pulse on the beats
            if (L.pitch == Kick && c == 'g') vel = 40;                    // jazz "feathering"
            int pitch = L.pitch;
            if (c == 'o') pitch = HatOpen;
            if (c == 'f') add (A, bar, st - 0.12, pitch, 40, o, sw8, sw16, steps);
            if (c == '2') { add (A, bar, st, pitch, vel - 8, o, sw8, sw16, steps); add (A, bar, st + 0.5, pitch, vel - 16, o, sw8, sw16, steps); continue; }
            if (c == '3') { for (int k = 0; k < 3; ++k) add (A, bar, st + k / 3.0, pitch, vel - 10 - 6 * k, o, sw8, sw16, steps); continue; }
            add (A, bar, st, pitch, vel, o, sw8, sw16, steps);
        }
    }

    // jazz: snare and kick comping on swung 8ths, denser at higher levels
    void jazzComp (const Analysis& A, int bar, int steps, int to, int level, const GenOptions& o, float sw8)
    {
        const float density = (0.08f + 0.12f * (float) level) * (0.5f + o.complexity);
        for (int st = 0; st < std::min (steps, to); st += 2)
        {
            if (uniform() < density) add (A, bar, st, Snare, uniform() < 0.25f ? 88 : 46, o, sw8, 0, steps);
            if (level >= 2 && ! layout.pulseAt (st) && uniform() < density * 0.4f) add (A, bar, st, Kick, 72, o, sw8, 0, steps);
        }
    }

    // more complexity: ghost snares and extra kicks on weak 16ths; less: thin the hats
    void complexityExtras (const Analysis& A, const Genre& G, int bar, int steps, int to, int level, const GenOptions& o, float sw8, float sw16)
    {
        if (G.jazzComping || level < 1) return;
        if (o.complexity > 0.55f)
        {
            const float p = (o.complexity - 0.55f) * 0.5f;
            for (int st = 1; st < std::min (steps, to); st += 2)
                if (uniform() < p && ! hasAt (bar, st, Snare)) add (A, bar, st, Snare, 30, o, sw8, sw16, steps);
            for (int st = 2; st < std::min (steps, to); st += 2)
                if (! layout.pulseAt (st) && uniform() < p * 0.6f && ! hasAt (bar, st, Kick) && ! hasAt (bar, st, Snare)) add (A, bar, st, Kick, 82, o, sw8, sw16, steps);
        }
        if (o.complexity < 0.25f)
        {
            // thin out 8th hats to quarters
            notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) {
                return n.bar == bar && (n.pitch == HatClosed || n.pitch == HatOpen) && ! layout.pulseAt (n.step); }), notes.end());
        }
    }

    // kicks where the song's low end hits (bass notes, existing kicks), on 8th positions, not on the backbeat
    void followKick (const Analysis& A, int bar, int steps, int to, const GenOptions& o, float sw8, float sw16)
    {
        const size_t base = (size_t) bar * (size_t) A.stepsPerBar;
        if (base + (size_t) steps > A.lowAccent.size()) return;
        int added = 0;
        for (int st = 0; st < std::min (steps, to); st += 2)
        {
            if (layout.role[(size_t) st] == 'S') continue;   // keep the backbeats for the snare
            const float acc = A.lowAccent[base + (size_t) st];
            if (acc > 0.75f - 0.35f * o.follow && ! hasAt (bar, st, Kick) && ! hasAt (bar, st, Snare) && ! hasAt (bar, st, Clap) && added < 2)
            {
                add (A, bar, st, Kick, 84, o, sw8, sw16, steps);
                ++added;
            }
        }
    }

    bool hasAt (int bar, float step, int pitch) const
    {
        for (auto it = notes.rbegin(); it != notes.rend() && it->bar >= bar - 1; ++it)
            if (it->bar == bar && it->pitch == pitch && std::abs (it->step - step) < 0.01f) return true;
        return false;
    }
    void removeAt (int bar, float step, std::initializer_list<int> pitches)
    {
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) {
            if (n.bar != bar || std::abs (n.step - step) > 0.01f) return false;
            for (int p : pitches) if (n.pitch == p) return true;
            return false; }), notes.end());
    }
    void dedupe()
    {
        std::vector<Note> out;
        for (auto& n : notes)
        {
            bool dup = false;
            for (auto it = out.rbegin(); it != out.rend() && n.time - it->time < 0.02; ++it)
                if (it->pitch == n.pitch && std::abs (it->time - n.time) < 0.015) { it->vel = std::max (it->vel, n.vel); dup = true; break; }
            if (! dup) out.push_back (n);
        }
        notes.swap (out);
    }

    std::vector<Note> notes;
    BarLayout layout;
    std::mt19937 rng;
    float layBack = 0.0f;
    int velOffset = 0;
};

//==============================================================================
// Standard MIDI file (format 1: tempo track + drum track on channel 10). Times are kept exact in seconds
// at the given tempo, so the part lines up with the song when both start at the same point in the DAW.
inline std::vector<uint8_t> writeMidi (const std::vector<Note>& notes, const Analysis& A, double tempoBpm)
{
    const int ppq = 960;
    auto vlq = [] (std::vector<uint8_t>& o, uint32_t v) {
        uint8_t buf[5]; int n = 0; buf[n++] = v & 0x7F;
        while ((v >>= 7)) buf[n++] = (uint8_t) (0x80 | (v & 0x7F));
        while (n--) o.push_back (buf[n]);
    };
    auto be32 = [] (std::vector<uint8_t>& o, uint32_t v) { for (int i = 3; i >= 0; --i) o.push_back ((uint8_t) (v >> (8 * i))); };
    auto be16 = [] (std::vector<uint8_t>& o, uint16_t v) { o.push_back ((uint8_t) (v >> 8)); o.push_back ((uint8_t) v); };
    auto ticks = [&] (double sec) { return (uint32_t) std::max (0.0, std::round (sec * tempoBpm / 60.0 * ppq)); };

    std::vector<uint8_t> t0;   // tempo / meter / markers
    vlq (t0, 0); t0.insert (t0.end(), { 0xFF, 0x03 }); { const char* nm = "Velvet Drummer"; vlq (t0, (uint32_t) std::strlen (nm)); t0.insert (t0.end(), nm, nm + std::strlen (nm)); }
    const uint32_t us = (uint32_t) std::round (60000000.0 / tempoBpm);
    vlq (t0, 0); t0.insert (t0.end(), { 0xFF, 0x51, 0x03, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    vlq (t0, 0);
    {
        // time signature: numerator, log2(denominator), MIDI clocks per click (a dotted beat in 6/8, 12/8 ...), 32nds per quarter
        const Meter m = A.meter.valid() ? A.meter : Meter();
        const uint8_t dd = (uint8_t) (m.den == 2 ? 1 : m.den == 4 ? 2 : m.den == 8 ? 3 : 4);
        const uint8_t cc = (uint8_t) (96 / m.den * (m.compound() ? 3 : 1));
        t0.insert (t0.end(), { 0xFF, 0x58, 0x04, (uint8_t) m.num, dd, cc, 8 });
    }
    uint32_t last = 0;
    for (auto& S : A.sections)
    {
        const uint32_t tk = ticks (A.barStart (S.startBar));
        vlq (t0, tk - std::min (tk, last)); last = std::max (last, tk);
        t0.insert (t0.end(), { 0xFF, 0x06 }); vlq (t0, (uint32_t) S.label.size()); t0.insert (t0.end(), S.label.begin(), S.label.end());
    }
    vlq (t0, 0); t0.insert (t0.end(), { 0xFF, 0x2F, 0x00 });

    struct Ev { uint32_t t; uint8_t a, b, c; };
    std::vector<Ev> ev;
    for (auto& n : notes)
    {
        const uint32_t on = ticks (n.time), off = std::max (on + 1, ticks (n.time + std::min (n.dur, 0.25)));
        ev.push_back ({ on, 0x99, (uint8_t) n.pitch, (uint8_t) std::clamp (n.vel, 1, 127) });
        ev.push_back ({ off, 0x89, (uint8_t) n.pitch, 0 });
    }
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& x, const Ev& y) { return x.t < y.t || (x.t == y.t && x.a < y.a); });
    std::vector<uint8_t> t1;
    vlq (t1, 0); t1.insert (t1.end(), { 0xFF, 0x03 }); { const char* nm = "Drums"; vlq (t1, 5); t1.insert (t1.end(), nm, nm + 5); }
    last = 0;
    for (auto& e : ev) { vlq (t1, e.t - last); last = e.t; t1.push_back (e.a); t1.push_back (e.b); t1.push_back (e.c); }
    vlq (t1, 0); t1.insert (t1.end(), { 0xFF, 0x2F, 0x00 });

    std::vector<uint8_t> out { 'M', 'T', 'h', 'd' };
    be32 (out, 6); be16 (out, 1); be16 (out, 2); be16 (out, (uint16_t) ppq);
    for (auto* tr : { &t0, &t1 }) { out.insert (out.end(), { 'M', 'T', 'r', 'k' }); be32 (out, (uint32_t) tr->size()); out.insert (out.end(), tr->begin(), tr->end()); }
    return out;
}
} // namespace vdr
