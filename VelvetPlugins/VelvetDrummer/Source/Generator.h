#pragma once
// Velvet Tokmak (formerly Velvet Drummer) – writes a drum part for an analysed song: genre grooves per intensity level,
// fills into the next section (bigger into a chorus), crashes on section starts, swing, humanising,
// optional kick accents that follow the song's low end. Plain C++17.

#include "Analysis.h"
#include <map>
#include <cstring>
#include <random>
#include <array>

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
    double cut = -1;     // open hi-hat: time a closed / pedal hat chokes it (preview only), -1 = rings out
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
struct Lane { int pitch; const char* pat; };
struct Groove { std::vector<Lane> lanes; };
struct Fill { std::vector<Lane> lanes; int beats; };   // fills cover the last `beats` beats of a bar (pattern = whole bar)

struct Genre
{
    const char* name;
    const char* group;      // for the UI
    int eighthsPerBar;      // 8 = 4/4, 9 = 9/8
    float swing8, swing16;  // default swing amounts (0 straight .. 1 full triplet)
    std::vector<Groove> lvl[4];   // 0 = intro / very light, 1 light, 2 medium, 3 full
    std::vector<Fill> smallFills, bigFills;
    int crashPitch = Crash;
    bool jazzComping = false;     // random snare/kick comping instead of fixed backbeat
    bool kickFollow = true;       // "follow the song" allowed
    float layBackMs = 0.0f;       // snare/clap played this much behind the grid (hats half of it)
    int velOffset = 0;            // softer / harder overall
    bool lofi = false;            // preview kit sounds dusty (vinyl) by default
    bool sparseCrash = false;     // crash only when a chorus starts (understated styles)
    float pushMs = 0.0f;          // hats / ride played this much ahead of the grid (driving styles)
};

inline const std::vector<Genre>& genres()
{
    static const std::vector<Genre> g = [] {
        std::vector<Genre> v;
        // ------------------------------------------------------------------ Jazz Swing
        {
            Genre G { "Jazz Swing", "Jazz", 8, 1.0f, 0.0f };
            G.jazzComping = true; G.kickFollow = false; G.crashPitch = Crash;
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
            G.layBackMs = 22.0f; G.velOffset = -14; G.lofi = true; G.sparseCrash = true;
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
            G.lvl[0] = { { { { Kick, "x.......x......." }, { SideStick, "......x.....x..." } } } };
            G.lvl[1] = { { { { Kick, "x.......x......." }, { Snare, "......x.....x..." }, { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[2] = { { { { Kick, "x.......x......." }, { Snare, "......X.....X.x." }, { HatClosed, "x.x.x.x.x.x.x.x." }, { Snare + 0, "..g.........g..." } } } };
            G.lvl[3] = { { { { Kick, "x.....x.x......." }, { Snare, "......X.....X.x." }, { HatOpen, "x.x.x.x.x.x.x.x." }, { Snare + 0, "..g.g.......g..." } } } };
            G.smallFills = { { { { Snare, "............xxx." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x..." }, { TomMid, "............x..." }, { TomFloor, "..............x." } }, 2 } };
            v.push_back (G);
        }

        // ================================================================== added in 2.0
        // ------------------------------------------------------------------ House (four on the floor)
        {
            Genre G { "House", "Elektronik", 8, 0.0f, 0.15f };
            G.kickFollow = false; G.pushMs = 2.0f;
            G.lvl[0] = { { { { Kick, "x...x...x...x..." } } } };
            G.lvl[1] = { { { { Kick, "x...x...x...x..." }, { HatOpen, "..x...x...x...x." } } } };
            G.lvl[2] = { { { { Kick, "x...x...x...x..." }, { HatOpen, "..x...x...x...x." }, { Clap, "....X.......X..." } } },
                         { { { Kick, "x...x...x...x..." }, { HatOpen, "..x...x...x...x." }, { Clap, "....X.......X..." }, { Shaker, "xgxgxgxgxgxgxgxg" } } } };
            G.lvl[3] = { { { { Kick, "x...x...x...x..." }, { HatOpen, "..x...x...x...x." }, { HatClosed, "x.gxx.gxx.gxx.gx" }, { Clap, "....X.......X..." } } },
                         { { { Kick, "x...x...x...x..." }, { HatOpen, "..x...x...x...x." }, { HatClosed, "xgxgxgxgxgxgxgxg" }, { Clap, "....X.......X..." }, { Shaker, "..g...g...g...g." } } } };
            G.smallFills = { { { { Kick, "x...x...x...x..." }, { Clap, "............xxxx" } }, 1 } };
            G.bigFills = { { { { Kick, "x...x...x...x..." }, { Snare, "........xxxxxxxx" } }, 2 },
                           { { { Kick, "x...x...x...x..." }, { Snare, "x...x...x.x.xxxx" } }, 4 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Drill (half-time, sliding kicks, swung hats)
        {
            Genre G { "Drill", "Hip-hop", 8, 0.0f, 0.45f };
            G.lvl[0] = { { { { HatClosed, "x..x..x.x..x..x." } } } };
            G.lvl[1] = { { { { HatClosed, "x..x..x.x..x..x." }, { Snare, "........X......." }, { Kick, "x..........x...." } } } };
            G.lvl[2] = { { { { HatClosed, "x..x..x.x..x.3x." }, { Snare, "........X.....x." }, { Kick, "x......x...x...." } } },
                         { { { HatClosed, "x..x..x2x..x..x." }, { Snare, "...g....X......x" }, { Kick, "x.x........x..x." } } } };
            G.lvl[3] = { { { { HatClosed, "x..x.3x.x..x.3x." }, { Snare, "...g....X.....x." }, { Kick, "x......x...x..x." }, { HatOpen, "......x........." } } },
                         { { { HatClosed, "x.3x..x2x..x3.x." }, { Snare, "........X..g...x" }, { Kick, "x.x....x...x...." } } } };
            G.smallFills = { { { { HatClosed, "............3333" }, { Snare, "..............xx" } }, 1 } };
            G.bigFills = { { { { Snare, "........x..x..xx" }, { HatClosed, "........3333...." }, { Kick, "........x......." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Reggaeton (dembow: 3 + 3 + 2)
        {
            Genre G { "Reggaeton", "Latin / Afro", 8, 0.0f, 0.0f };
            G.kickFollow = false;
            G.lvl[0] = { { { { Kick, "x...x...x...x..." } } } };
            G.lvl[1] = { { { { Kick, "x...x...x...x..." }, { SideStick, "...x..x....x..x." } } } };
            G.lvl[2] = { { { { Kick, "x...x...x...x..." }, { Snare, "...x..x....x..x." }, { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[3] = { { { { Kick, "x...x...x...x..." }, { Snare, "...X..x....X..x." }, { HatClosed, "x.x.x.x.x.x.x.x." }, { Shaker, "xgxgxgxgxgxgxgxg" } } },
                         { { { Kick, "x...x...x...x..." }, { Snare, "...X..x.x..X..x." }, { HatClosed, "x.x.x.x.x.x.x.x." }, { TomHigh, "..............x." } } } };
            G.smallFills = { { { { Snare, "...........xxx.x" } }, 1 } };
            G.bigFills = { { { { Snare, "........x.xxx.x." }, { TomMid, "............x..." }, { TomFloor, "..............x." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Afrobeats (rim clave on the off-beats, loose 16ths)
        {
            Genre G { "Afrobeats", "Latin / Afro", 8, 0.0f, 0.3f };
            G.layBackMs = 6.0f;
            G.lvl[0] = { { { { Shaker, "xgxgxgxgxgxgxgxg" } } } };
            G.lvl[1] = { { { { Shaker, "xgxgxgxgxgxgxgxg" }, { SideStick, "...x..x...x..x.." }, { Kick, "x.......x......." } } } };
            G.lvl[2] = { { { { Shaker, "xgxgxgxgxgxgxgxg" }, { SideStick, "...x..x...x..x.." }, { Kick, "x..x....x.x....." }, { Clap, "........x......." } } } };
            G.lvl[3] = { { { { Shaker, "xgxgxgxgxgxgxgxg" }, { SideStick, "...x..x...x..x.." }, { Kick, "x..x..x.x.x....." }, { Clap, "....x.......x..." }, { HatOpen, "..x.......x....." } } },
                         { { { Shaker, "xgxgxgxgxgxgxgxg" }, { SideStick, "...x..x...x..x.." }, { Kick, "x..x....x.x..x.." }, { Clap, "....x.......x..." }, { TomHigh, "..............x." } } } };
            G.smallFills = { { { { TomHigh, "............x.x." }, { TomMid, "..............x." } }, 1 } };
            G.bigFills = { { { { TomHigh, "........x.x....." }, { TomMid, "..........x.x..." }, { TomFloor, "..............xx" } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Neo-Soul (lazy 16ths, late snare, ghost notes)
        {
            Genre G { "Neo-Soul", "Funk / Soul", 8, 0.0f, 0.6f };
            G.layBackMs = 18.0f; G.velOffset = -6; G.sparseCrash = true;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x..............." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x......x..x....." }, { SideStick, "....x.......x..." } } } };
            G.lvl[2] = { { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x......x..x..x.." }, { Snare, "....X..g.g..X..g" } } },
                         { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x.....x...x....." }, { Snare, "....X.g.....X.g." } } } };
            G.lvl[3] = { { { { HatClosed, "x.xgx.xgx.xgx.xo" }, { Kick, "x......x..x..x.." }, { Snare, "..g.X..g.g..X.gg" } } },
                         { { { Ride, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x...x..x.." }, { Snare, "..g.X.g..g..X.g." } } } };
            G.smallFills = { { { { Snare, "............g.gX" } }, 1 }, { { { Snare, "..........g.xg.x" }, { Kick, "..............x." } }, 1 } };
            G.bigFills = { { { { Snare, "........g.x.gxg." }, { TomMid, "..........x....." }, { TomFloor, "..............x." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Metal (double kick, china, blast on top)
        {
            Genre G { "Metal", "Pop / Rock", 8, 0.0f, 0.0f };
            G.velOffset = 6; G.crashPitch = China; G.kickFollow = false;
            G.lvl[0] = { { { { Ride, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x......." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.x.....x.x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[2] = { { { { Ride, "X.x.X.x.X.x.X.x." }, { Kick, "xxxxxxxxxxxxxxxx" }, { Snare, "....X.......X..." } } },
                         { { { HatOpen, "x.x.x.x.x.x.x.x." }, { Kick, "x.xxx.xxx.xxx.xx" }, { Snare, "....X.......X..." } } } };
            G.lvl[3] = { { { { China, "x...x...x...x..." }, { Kick, "xxxxxxxxxxxxxxxx" }, { Snare, "....X.......X..." } } },
                         { { { Ride, "x.x.x.x.x.x.x.x." }, { Kick, "x.x.x.x.x.x.x.x." }, { Snare, ".x.x.x.x.x.x.x.x" } } } };
            G.smallFills = { { { { Snare, "............xxxx" }, { Kick, "............xxxx" } }, 1 } };
            G.bigFills = { { { { Snare, "........xxxx...." }, { TomHigh, "............xx.." }, { TomFloor, "..............xx" }, { Kick, "........xxxxxxxx" } }, 2 },
                           { { { Snare, "xxxxxxxx........" }, { TomMid, "........xxxx...." }, { TomFloor, "............xxxx" }, { Kick, "xxxxxxxxxxxxxxxx" } }, 4 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Punk (fast, driving; skank beat when it is loud)
        {
            Genre G { "Punk", "Pop / Rock", 8, 0.0f, 0.0f };
            G.velOffset = 4; G.pushMs = 3.0f;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x......." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.x.....x.x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[2] = { { { { HatOpen, "x.x.x.x.x.x.x.x." }, { Kick, "x.x...x.x.x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[3] = { { { { Crash, "x...x...x...x..." }, { Kick, "x...x...x...x..." }, { Snare, "..X...X...X...X." } } },
                         { { { Ride, "X.x.X.x.X.x.X.x." }, { Kick, "x...x...x...x..." }, { Snare, "..X...X...X...X." } } } };
            G.smallFills = { { { { Snare, "............xxxx" } }, 1 } };
            G.bigFills = { { { { Snare, "........xxxxxxxx" }, { Kick, "........x...x..." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Shuffle (triplet feel, half-time ghosts when full)
        {
            Genre G { "Shuffle", "Funk / Soul", 8, 1.0f, 0.0f };
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.......x......." }, { Snare, "....X.......X..." } } } };
            G.lvl[2] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x......." }, { Snare, "..g.X.g...g.X.g." } } } };
            G.lvl[3] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x.....x." }, { Snare, "..g.g.g.X.g.g.g." } } },
                         { { { Ride, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x......." }, { Snare, "..g.X.g...g.X.g." } } } };
            G.smallFills = { { { { Snare, "............x.x." }, { TomFloor, "..............x." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x.x." }, { TomMid, "..........x....." }, { TomFloor, "............x.x." }, { Kick, "..............X." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Drum & Bass (two-step, fast)
        {
            Genre G { "Drum & Bass", "Elektronik", 8, 0.0f, 0.0f };
            G.kickFollow = false; G.pushMs = 1.5f;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x....." }, { Snare, "....X.......X..." } } } };
            G.lvl[2] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x....." }, { Snare, "....X..g....X..g" } } },
                         { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.x.......x....." }, { Snare, "....X.......X.g." } } } };
            G.lvl[3] = { { { { Ride, "x.x.x.x.x.x.x.x." }, { Kick, "x.........x..x.." }, { Snare, "....X..g.g..X..g" }, { Shaker, "xgxgxgxgxgxgxgxg" } } },
                         { { { HatOpen, "..x...x...x...x." }, { HatClosed, "x...x...x...x..." }, { Kick, "x.x.......x....." }, { Snare, "....X..g....X.g." } } } };
            G.smallFills = { { { { Snare, "............xxxx" } }, 1 } };
            G.bigFills = { { { { Snare, "........x.xxx.xx" }, { Kick, "........x......." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Lo-Fi Hip-Hop (lazy, dusty, soft)
        {
            Genre G { "Lo-Fi Hip-Hop", "Hip-hop", 8, 0.0f, 0.5f };
            G.layBackMs = 15.0f; G.velOffset = -10; G.lofi = true; G.sparseCrash = true;
            G.lvl[0] = { { { { HatClosed, "x...x...x...x..." }, { Kick, "x..............." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x......x..x....." }, { Snare, "....x.......x..." } } } };
            G.lvl[2] = { { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x......x..x....." }, { Snare, "....X.......X..g" } } },
                         { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Kick, "x.x.......x..x.." }, { Snare, "....X..g....X..." } } } };
            G.lvl[3] = { { { { HatClosed, "x.xgx.xgx.xgx.xo" }, { Kick, "x......x..x..x.." }, { Snare, "....X..g....X.g." }, { Shaker, "..g...g...g...g." } } } };
            G.smallFills = { { { { Snare, "............g.gx" } }, 1 } };
            G.bigFills = { { { { Snare, "........g...x.gX" }, { Kick, "........x......." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Phonk (cowbell riff, half-time clap)
        {
            Genre G { "Phonk", "Hip-hop", 8, 0.0f, 0.0f };
            G.lvl[0] = { { { { Cowbell, "x..x..x...x.x..." } } } };
            G.lvl[1] = { { { { Cowbell, "x..x..x...x.x..." }, { Kick, "x.........x....." }, { Clap, "........X......." } } } };
            G.lvl[2] = { { { { Cowbell, "x..x..x...x.x..." }, { HatClosed, "x.x.x.x.x.x.x3x." }, { Kick, "x......x..x....." }, { Clap, "........X......." } } } };
            G.lvl[3] = { { { { Cowbell, "x..x..x.x.x.x..x" }, { HatClosed, "x.x.x3x.x.x.x3x." }, { Kick, "x......x..x..x.." }, { Clap, "........X......." }, { HatOpen, "..............x." } } },
                         { { { Cowbell, "x..x..x...x.x..." }, { HatClosed, "x2x.x.x.x2x.x.x." }, { Kick, "x..x......x....." }, { Clap, "........X......." } } } };
            G.smallFills = { { { { HatClosed, "............3333" }, { Clap, "..............x." } }, 1 } };
            G.bigFills = { { { { Clap, "........x.x.xxxx" }, { HatClosed, "........3333...." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Reggae One Drop (nothing on 1, kick + rim on 3)
        {
            Genre G { "Reggae One Drop", "Latin / Afro", 8, 0.6f, 0.0f };
            G.kickFollow = false; G.layBackMs = 8.0f; G.sparseCrash = true;
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { SideStick, "........x......." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { SideStick, "........x......." }, { Kick, "........x......." } } } };
            G.lvl[2] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { SideStick, "........X......." }, { Kick, "........x......." }, { HatOpen, "..............x." } } } };
            G.lvl[3] = { { { { HatClosed, "x.xgx.xgx.xgx.xg" }, { Snare, "........X......." }, { Kick, "........x......." }, { HatOpen, "......x.......x." } } } };
            G.smallFills = { { { { Snare, "............x.x." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x..." }, { TomMid, "............x..." }, { TomFloor, "..............x." } }, 2 } };
            G.crashPitch = Crash;
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Anadolu Rock (rock backbeat with davul-like floor tom)
        {
            Genre G { "Anadolu Rock", "Funk / Latin / Türk", 8, 0.0f, 0.0f };
            G.lvl[0] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { TomFloor, "x.....x.x......." } } } };
            G.lvl[1] = { { { { HatClosed, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x......." }, { Snare, "....x.......x..." } } } };
            G.lvl[2] = { { { { HatClosed, "X.x.X.x.X.x.X.x." }, { Kick, "x.....x.x......." }, { Snare, "....X.......X..." }, { TomFloor, "......x.......x." } } } };
            G.lvl[3] = { { { { Ride, "X.x.X.x.X.x.X.x." }, { Kick, "x.....x.x.x....." }, { Snare, "....X.......X..." }, { TomFloor, "......x.......x." } } },
                         { { { HatOpen, "x.x.x.x.x.x.x.x." }, { Kick, "x.....x.x......." }, { Snare, "....X.......X.x." }, { TomFloor, "..x...x.......x." } } } };
            G.smallFills = { { { { Snare, "............x.x." }, { TomFloor, "..............xx" } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x....." }, { TomMid, "..........x.x..." }, { TomFloor, "..............XX" }, { Kick, "........x...x..." } }, 2 } };
            v.push_back (G);
        }
        // ------------------------------------------------------------------ Halay (davul: big floor tom "düm", stick "tek")
        {
            Genre G { "Halay", "Funk / Latin / Türk", 8, 0.0f, 0.0f };
            G.kickFollow = false; G.velOffset = 4;
            G.lvl[0] = { { { { TomFloor, "x.......x......." }, { SideStick, "....x.x.....x.x." } } } };
            G.lvl[1] = { { { { TomFloor, "x.......x......." }, { Kick, "x.......x......." }, { SideStick, "....x.x.....x.x." } } } };
            G.lvl[2] = { { { { TomFloor, "x.....x.x......." }, { Kick, "x.......x......." }, { Snare, "....x.x.....x.x." }, { HatClosed, "x.x.x.x.x.x.x.x." } } } };
            G.lvl[3] = { { { { TomFloor, "X.....x.X.....x." }, { Kick, "x.....x.x.....x." }, { Snare, "..g.X.x...g.X.x." }, { HatOpen, "x.x.x.x.x.x.x.x." } } } };
            G.smallFills = { { { { TomFloor, "............x.x." }, { Snare, "............xxx." } }, 1 } };
            G.bigFills = { { { { Snare, "........x.x.x.x." }, { TomFloor, "........x...x.XX" } }, 2 } };
            v.push_back (G);
        }
        return v;
    }();
    return g;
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
        const int steps = A.eighthsPerBar * 2;
        const float sw8 = o.swing >= 0 ? o.swing : G.swing8;
        const float sw16 = o.swing >= 0 ? o.swing * 0.6f : G.swing16;
        layBack = G.layBackMs; velOffset = G.velOffset; push = G.pushMs;
        drift.fill (0.0); velDrift.fill (0.0);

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
                const auto& pool = G.lvl[(size_t) level].empty() ? G.lvl[1] : G.lvl[(size_t) level];
                const size_t vi = pool.size() > 1 ? (size_t) (((b / 2) + (o.complexity > 0.6f ? b : 0)) % (int) pool.size()) : 0;
                const Groove& gr = pool[vi];

                // fill decision
                const Fill* fill = nullptr;
                if (lastBar && ! lastSection)
                {
                    const bool intoBigger = next->intensity > S.intensity || next->label == "Chorus";
                    const float chanceBig = intoBigger ? 0.35f + 0.65f * o.fills : 0.15f * o.fills;
                    const float chanceSmall = 0.4f + 0.6f * o.fills;
                    if (! G.bigFills.empty() && uniform() < chanceBig) fill = &pick (G.bigFills, o.fills > 0.75f && intoBigger);
                    else if (! G.smallFills.empty() && uniform() < chanceSmall) fill = &pick (G.smallFills, false);
                }
                else if (phraseEnd && ! G.smallFills.empty() && uniform() < 0.6f * o.fills)
                    fill = &pick (G.smallFills, false);
                else if (! lastBar && (b % 4) == 3 && o.fills > 0.85f && ! G.smallFills.empty() && uniform() < 0.3f)
                    fill = &pick (G.smallFills, false);

                const int fillFromStep = fill ? steps - fill->beats * 4 : steps;

                // groove (cut where the fill starts)
                for (const auto& L : gr.lanes)
                {
                    if (L.pitch == Kick && G.jazzComping) { lane (A, bar, steps, L, 0, fillFromStep, o, sw8, sw16, level); continue; }
                    lane (A, bar, steps, L, 0, fillFromStep, o, sw8, sw16, level);
                }
                // keep time-keeping cymbals going through small fills
                if (fill && fill->beats <= 1)
                    for (const auto& L : gr.lanes)
                        if (L.pitch == Ride || L.pitch == HatClosed || L.pitch == HatOpen || L.pitch == HatPedal)
                            lane (A, bar, steps, L, fillFromStep, steps, o, sw8, sw16, level);
                if (fill)
                    for (const auto& L : fill->lanes) lane (A, bar, steps, L, fillFromStep, steps, o, sw8, sw16, 3, true);

                if (G.jazzComping) jazzComp (A, bar, steps, fillFromStep, level, o, sw8);
                complexityExtras (A, G, bar, steps, fillFromStep, level, o, sw8, sw16);
                if (G.kickFollow && o.follow > 0.01f && level >= 1) followKick (A, bar, steps, fillFromStep, o, sw8, sw16);

                // section start: crash + kick (not on the very first bar of a quiet intro)
                const bool wantCrash = G.sparseCrash ? (si > 0 && S.label == "Chorus")              // understated styles: only into a chorus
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
        // a closed or pedal hat chokes a ringing open hat (preview kit; MIDI keeps the plain notes)
        for (size_t i = 0; i < notes.size(); ++i)
            if (notes[i].pitch == HatOpen)
                for (size_t j = i + 1; j < notes.size() && notes[j].time < notes[i].time + 3.0; ++j)
                    if ((notes[j].pitch == HatClosed || notes[j].pitch == HatPedal) && notes[j].time > notes[i].time + 0.01) { notes[i].cut = notes[j].time; break; }
        return notes;
    }

private:
    float uniform() { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng); }
    float gauss() { return std::normal_distribution<float> (0.0f, 1.0f) (rng); }

    const Fill& pick (const std::vector<Fill>& v, bool preferLongest)
    {
        if (preferLongest) { size_t bi = 0; for (size_t i = 1; i < v.size(); ++i) if (v[i].beats > v[bi].beats) bi = i; return v[bi]; }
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
        // Players drift slowly rather than jitter at random: each limb keeps its own slowly wandering
        // offset (AR(1), about 1/f-like over a few bars) plus a small independent part. At humanize 100 %
        // that is about +-8 ms, which is where good human drummers sit.
        const int limb = cymbal ? 0 : pitch == Kick ? 1 : (pitch == Snare || pitch == Clap || pitch == SideStick) ? 2 : 3;
        auto& d = drift[(size_t) limb];
        d = 0.88 * d + 0.475 * (double) gauss();
        t += o.humanize * (0.0055 * d + 0.0022 * (double) gauss());
        // "laid back": the backbeat sits behind the grid, hats a little less; driving styles push the hats
        if (limb == 2) t += layBack * 0.001;
        else if (limb == 0) t += layBack * 0.0005 - push * 0.001 * (0.4 + 0.6 * o.humanize);
        auto& vd = velDrift[(size_t) limb];
        vd = 0.8 * vd + 0.6 * (double) gauss();
        int v = vel + velOffset + (int) std::lround ((0.6 * vd + 0.8 * (double) gauss()) * o.humanize * 8.0);
        notes.push_back ({ std::max (0.0, t), pitch, std::clamp (v, 1, 127), pitch == Crash || pitch == Crash2 ? 1.2 : 0.1, bar, (float) step });
    }

    void lane (const Analysis& A, int bar, int steps, const Lane& L, int from, int to, const GenOptions& o, float sw8, float sw16, int level, bool isFill = false)
    {
        const int n = (int) std::strlen (L.pat);
        for (int st = from; st < to && st < steps; ++st)
        {
            const char c = L.pat[st % std::max (1, n)];
            if (c == '.') continue;
            int vel = c == 'X' ? 118 : c == 'g' ? 34 : 92;
            if (level <= 1 && c != 'g') vel -= 14;
            if (! isFill && (L.pitch == HatClosed || L.pitch == Ride || L.pitch == HatOpen))
                vel += (st % 4 == 0) ? 8 : (st % 2 == 0 ? 0 : -14);     // pulse on the beats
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
            if (level >= 2 && st % 4 == 2 && uniform() < density * 0.4f) add (A, bar, st, Kick, 72, o, sw8, 0, steps);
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
            for (int st = 2; st < std::min (steps, to); st += 4)
                if (uniform() < p * 0.6f && ! hasAt (bar, st, Kick) && ! hasAt (bar, st, Snare)) add (A, bar, st, Kick, 82, o, sw8, sw16, steps);
        }
        if (o.complexity < 0.25f)
        {
            // thin out 8th hats to quarters
            notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) {
                return n.bar == bar && (n.pitch == HatClosed || n.pitch == HatOpen) && std::fmod (n.step, 4.0f) != 0.0f; }), notes.end());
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
            if (st % 8 == 4) continue;   // keep 2 and 4 for the snare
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
    std::mt19937 rng;
    float layBack = 0.0f, push = 0.0f;
    int velOffset = 0;
    std::array<double, 4> drift {}, velDrift {};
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
    vlq (t0, 0); t0.insert (t0.end(), { 0xFF, 0x03 }); { const char* nm = "Velvet BeatMaker"; vlq (t0, (uint32_t) std::strlen (nm)); t0.insert (t0.end(), nm, nm + std::strlen (nm)); }
    const uint32_t us = (uint32_t) std::round (60000000.0 / tempoBpm);
    vlq (t0, 0); t0.insert (t0.end(), { 0xFF, 0x51, 0x03, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    vlq (t0, 0);
    if (A.eighthsPerBar == 9) t0.insert (t0.end(), { 0xFF, 0x58, 0x04, 9, 3, 24, 8 });
    else t0.insert (t0.end(), { 0xFF, 0x58, 0x04, 4, 2, 24, 8 });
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
    std::map<int, uint32_t> nextOn;   // per pitch: the next note-on, so a note never overlaps the next one of the same pitch (flams)
    std::vector<uint32_t> offs (notes.size());
    for (size_t i = notes.size(); i-- > 0;)
    {
        const auto& n = notes[i];
        const uint32_t on = ticks (n.time);
        uint32_t off = std::max (on + 1, ticks (n.time + std::min (n.dur, 0.25)));
        auto it = nextOn.find (n.pitch);
        if (it != nextOn.end() && it->second > on) off = std::min (off, it->second);
        offs[i] = std::max (on + 1, off);
        nextOn[n.pitch] = on;
    }
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        const uint32_t on = ticks (n.time), off = offs[i];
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
