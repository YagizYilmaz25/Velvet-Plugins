#include "PluginProcessor.h"
#include "PluginEditor.h"

// Choice lists: new items are only ever appended (old projects store the index).
const juce::StringArray Velvet808AudioProcessor::glideModeNames   { "Legato", "Always", "Off" };
const juce::StringArray Velvet808AudioProcessor::driveTypeNames   { "Soft", "Tape", "Hard", "Fold", "Tube", "Diode", "Rectify" };
const juce::StringArray Velvet808AudioProcessor::waveNames        { "Sine", "Warm", "Square", "Saw", "Circuit" };
const juce::StringArray Velvet808AudioProcessor::glideCurveNames  { "Linear", "Exponential", "S-Curve" };
const juce::StringArray Velvet808AudioProcessor::glideTimingNames { "Constant Time", "Constant Rate" };
const juce::StringArray Velvet808AudioProcessor::driveModeNames   { "Full", "Keep Sub Clean" };
const juce::StringArray Velvet808AudioProcessor::lowCutNames      { "Off", "20 Hz", "25 Hz", "30 Hz" };

namespace
{
    struct Preset { const char* name; const char* category; std::vector<std::pair<const char*, float>> values; };

    // Values not listed fall back to the parameter's default (the defaults of the 2.0 parameters give the 1.x sound,
    // so presets 0-13 sound as they did in 1.x).
    // drivetype: 0 Soft, 1 Tape, 2 Hard, 3 Fold, 4 Tube, 5 Diode, 6 Rectify   glidemode: 0 Legato, 1 Always, 2 Off
    // wave: 0 Sine, 1 Warm, 2 Square, 3 Saw, 4 Circuit   glidecurve: 0 Linear, 1 Exponential, 2 S-Curve
    // gliderate: 0 constant time, 1 constant rate   drivemode: 0 Full, 1 Keep Sub Clean   lowcut: 0 Off, 1 20, 2 25, 3 30 Hz
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            // ---- 1.x presets: order, index and sound unchanged
            { "Init 808", "Basics", {} },
            { "Trap Slide", "Trap",         { { "glidemode", 0 }, { "glide", 140 }, { "punch", 5 }, { "punchtime", 40 }, { "click", 10 },
                                      { "decay", 4000 }, { "sustain", 70 }, { "release", 300 },
                                      { "drivetype", 0 }, { "drive", 30 }, { "tone", 9000 }, { "sub", 40 }, { "output", -1 } } },
            { "Long Trap 808", "Trap",      { { "glidemode", 0 }, { "glide", 120 }, { "punch", 6 }, { "punchtime", 45 }, { "click", 12 },
                                      { "decay", 6000 }, { "sustain", 0 }, { "release", 400 },
                                      { "drivetype", 0 }, { "drive", 20 }, { "tone", 12000 }, { "sub", 35 } } },
            { "Drill Slide", "Drill",       { { "glidemode", 0 }, { "glide", 220 }, { "punch", 3 }, { "punchtime", 35 }, { "click", 8 },
                                      { "decay", 5000 }, { "sustain", 85 }, { "release", 250 },
                                      { "drivetype", 1 }, { "drive", 45 }, { "tone", 6500 }, { "sub", 45 }, { "output", -1 } } },
            { "Hard Clipped 808", "Trap",   { { "glidemode", 0 }, { "glide", 110 }, { "punch", 9 }, { "punchtime", 35 }, { "click", 20 },
                                      { "decay", 2500 }, { "sustain", 0 }, { "release", 250 },
                                      { "drivetype", 2 }, { "drive", 55 }, { "tone", 8000 }, { "sub", 35 } } },
            { "Rage Distorted 808", "Rage", { { "glidemode", 0 }, { "glide", 100 }, { "punch", 7 }, { "punchtime", 40 }, { "click", 15 },
                                      { "decay", 3500 }, { "sustain", 40 }, { "release", 300 },
                                      { "drivetype", 3 }, { "drive", 60 }, { "tone", 7000 }, { "sub", 50 }, { "output", -1.5 } } },
            { "Clean Sub", "Clean Sub",     { { "glidemode", 0 }, { "glide", 90 }, { "punch", 2 }, { "punchtime", 30 }, { "click", 0 },
                                      { "decay", 3000 }, { "sustain", 80 }, { "release", 200 },
                                      { "drive", 0 }, { "tone", 20000 }, { "sub", 0 }, { "output", 1 } } },
            { "Classic 808 Short", "Classic", { { "glidemode", 2 }, { "punch", 4 }, { "punchtime", 30 }, { "click", 25 },
                                      { "decay", 900 }, { "sustain", 0 }, { "release", 150 },
                                      { "drivetype", 0 }, { "drive", 10 }, { "tone", 14000 }, { "sub", 20 }, { "output", 4 } } },
            { "Boom Bap 808", "Boom Bap",   { { "glidemode", 2 }, { "punch", 5 }, { "punchtime", 40 }, { "click", 30 },
                                      { "decay", 1500 }, { "sustain", 0 }, { "release", 200 },
                                      { "drivetype", 1 }, { "drive", 25 }, { "tone", 5000 }, { "sub", 30 }, { "output", 2 } } },
            { "Punchy Kick 808", "Classic", { { "glidemode", 2 }, { "punch", 24 }, { "punchtime", 25 }, { "click", 45 },
                                      { "decay", 1200 }, { "sustain", 0 }, { "release", 150 },
                                      { "drivetype", 2 }, { "drive", 35 }, { "tone", 12000 }, { "sub", 30 }, { "output", 1.5 } } },
            { "Phonk 808", "Phonk",         { { "glidemode", 1 }, { "glide", 80 }, { "punch", 8 }, { "punchtime", 40 }, { "click", 20 },
                                      { "decay", 2500 }, { "sustain", 0 }, { "release", 250 },
                                      { "drivetype", 4 }, { "drive", 70 }, { "tone", 5500 }, { "sub", 40 } } },
            { "Tape 808", "Lo-Fi",          { { "glidemode", 0 }, { "glide", 120 }, { "punch", 5 }, { "punchtime", 45 }, { "click", 12 },
                                      { "decay", 5000 }, { "sustain", 30 }, { "release", 350 },
                                      { "drivetype", 1 }, { "drive", 40 }, { "tone", 6000 }, { "sub", 35 }, { "output", -0.5 } } },
            { "808 Tail Drop", "Trap",      { { "glidemode", 0 }, { "glide", 120 }, { "punch", 6 }, { "punchtime", 40 }, { "click", 12 },
                                      { "decay", 3000 }, { "sustain", 0 }, { "release", 300 }, { "drop", 5 },
                                      { "drivetype", 0 }, { "drive", 25 }, { "tone", 10000 }, { "sub", 35 }, { "output", 0.5 } } },
            { "Detroit 808", "Trap",        { { "glidemode", 1 }, { "glide", 60 }, { "punch", 7 }, { "punchtime", 35 }, { "click", 15 },
                                      { "decay", 2200 }, { "sustain", 0 }, { "release", 200 },
                                      { "drivetype", 0 }, { "drive", 40 }, { "tone", 9000 }, { "sub", 30 }, { "output", 0.5 } } },

            // ---- 2.0 library
            // Trap
            { "Trap Glide Classic", "Trap", { { "glide", 110 }, { "glidecurve", 1 }, { "punch", 7 }, { "punchtime", 40 }, { "click", 10 },
                                      { "decay", 4500 }, { "sustain", 60 }, { "release", 320 }, { "harmonics", 35 }, { "sigh", 0.5 }, { "sightime", 250 },
                                      { "drivetype", 0 }, { "drive", 35 }, { "drivemode", 1 }, { "xover", 100 }, { "tone", 9000 }, { "sub", 35 },
                                      { "lowcut", 1 }, { "glue", 30 }, { "clip", 30 }, { "output", -3.6 } } },
            { "Trap Long Boom", "Trap",     { { "wave", 4 }, { "glide", 130 }, { "glidecurve", 1 }, { "punch", 5 }, { "punchtime", 45 }, { "click", 8 },
                                      { "decay", 7000 }, { "sustain", 0 }, { "release", 450 }, { "harmonics", 40 }, { "sigh", 0.6 }, { "sightime", 300 },
                                      { "drivetype", 1 }, { "drive", 25 }, { "tone", 10000 }, { "sub", 40 }, { "lowcut", 1 }, { "output", -0.6 } } },
            { "Trap Punchy Short", "Trap",  { { "glidemode", 2 }, { "punch", 12 }, { "punchtime", 30 }, { "click", 25 }, { "velpunch", 40 },
                                      { "decay", 900 }, { "sustain", 0 }, { "release", 160 }, { "harmonics", 30 },
                                      { "drivetype", 2 }, { "drive", 40 }, { "tone", 11000 }, { "sub", 30 }, { "lowcut", 1 }, { "clip", 40 }, { "output", -2.4 } } },
            { "Trap Phone Speaker", "Trap", { { "glide", 120 }, { "glidecurve", 1 }, { "punch", 6 }, { "punchtime", 40 }, { "click", 12 },
                                      { "decay", 4000 }, { "sustain", 50 }, { "release", 300 }, { "harmonics", 100 }, { "octave", 40 },
                                      { "drivetype", 0 }, { "drive", 45 }, { "drivemode", 1 }, { "xover", 110 }, { "tone", 9000 }, { "sub", 30 },
                                      { "lowcut", 1 }, { "glue", 25 }, { "clip", 25 }, { "output", -3.0 } } },
            { "Dark Trap Night", "Trap",    { { "glide", 140 }, { "glidecurve", 2 }, { "punch", 5 }, { "punchtime", 50 }, { "click", 6 },
                                      { "decay", 5000 }, { "sustain", 40 }, { "release", 350 }, { "harmonics", 20 }, { "sigh", 0.4 },
                                      { "drivetype", 4 }, { "drive", 50 }, { "tone", 3000 }, { "sub", 45 }, { "lowcut", 1 }, { "output", -1.0 } } },

            // Drill
            { "UK Drill Slide", "Drill",    { { "wave", 1 }, { "glide", 180 }, { "glidecurve", 1 }, { "punch", 3 }, { "punchtime", 35 }, { "click", 8 },
                                      { "decay", 5000 }, { "sustain", 85 }, { "release", 250 }, { "harmonics", 30 },
                                      { "drivetype", 1 }, { "drive", 45 }, { "drivemode", 1 }, { "xover", 90 }, { "tone", 6500 }, { "sub", 40 },
                                      { "lowcut", 1 }, { "glue", 20 }, { "clip", 30 }, { "output", -4.0 } } },
            { "NY Drill Grit", "Drill",     { { "wave", 2 }, { "glide", 150 }, { "glidecurve", 1 }, { "punch", 4 }, { "punchtime", 35 }, { "click", 12 },
                                      { "decay", 4500 }, { "sustain", 70 }, { "release", 250 }, { "harmonics", 20 },
                                      { "drivetype", 2 }, { "drive", 55 }, { "drivemode", 1 }, { "xover", 90 }, { "tone", 7000 }, { "sub", 40 },
                                      { "width", 25 }, { "lowcut", 1 }, { "clip", 50 }, { "output", -6.9 } } },
            { "Drill Slide Dark", "Drill",  { { "glide", 220 }, { "glidecurve", 1 }, { "punch", 3 }, { "punchtime", 40 }, { "click", 6 },
                                      { "decay", 5500 }, { "sustain", 80 }, { "release", 300 }, { "harmonics", 30 }, { "sigh", 0.5 },
                                      { "drivetype", 4 }, { "drive", 40 }, { "tone", 3500 }, { "sub", 45 }, { "lowcut", 1 }, { "output", -1.3 } } },
            { "Drill Fast Rate Slide", "Drill", { { "glide", 90 }, { "gliderate", 1 }, { "glidecurve", 0 }, { "punch", 4 }, { "punchtime", 35 }, { "click", 10 },
                                      { "decay", 4000 }, { "sustain", 75 }, { "release", 220 }, { "harmonics", 40 },
                                      { "drivetype", 1 }, { "drive", 50 }, { "drivemode", 1 }, { "xover", 100 }, { "tone", 7500 }, { "sub", 40 },
                                      { "lowcut", 1 }, { "clip", 35 }, { "output", -4.7 } } },

            // Phonk
            { "Phonk Overdrive", "Phonk",   { { "wave", 2 }, { "glidemode", 1 }, { "glide", 70 }, { "punch", 8 }, { "punchtime", 40 }, { "click", 20 },
                                      { "decay", 2500 }, { "sustain", 0 }, { "release", 250 },
                                      { "drivetype", 4 }, { "drive", 75 }, { "tone", 6000 }, { "sub", 40 }, { "clip", 60 }, { "output", -7.7 } } },
            { "Phonk Drift Fold", "Phonk",  { { "glidemode", 1 }, { "glide", 90 }, { "glidecurve", 1 }, { "punch", 7 }, { "punchtime", 40 }, { "click", 15 },
                                      { "decay", 3000 }, { "sustain", 20 }, { "release", 250 }, { "octave", 30 },
                                      { "drivetype", 3 }, { "drive", 65 }, { "tone", 6500 }, { "sub", 45 }, { "clip", 40 }, { "output", -5.2 } } },
            { "Phonk Crushed Tape", "Phonk", { { "glidemode", 1 }, { "glide", 80 }, { "punch", 6 }, { "punchtime", 45 }, { "click", 18 },
                                      { "decay", 2500 }, { "sustain", 0 }, { "release", 250 }, { "harmonics", 50 },
                                      { "drivetype", 1 }, { "drive", 80 }, { "tone", 4500 }, { "sub", 40 }, { "clip", 40 }, { "output", -5.1 } } },

            // Rage
            { "Rage Saw Distortion", "Rage", { { "wave", 3 }, { "glide", 90 }, { "glidecurve", 1 }, { "punch", 7 }, { "punchtime", 40 }, { "click", 15 },
                                      { "decay", 3500 }, { "sustain", 50 }, { "release", 300 },
                                      { "drivetype", 5 }, { "drive", 70 }, { "drivemode", 1 }, { "xover", 110 }, { "tone", 8000 }, { "sub", 45 },
                                      { "width", 40 }, { "lowcut", 1 }, { "clip", 70 }, { "output", -8.8 } } },
            { "Rage Fold Scream", "Rage",   { { "glide", 100 }, { "punch", 7 }, { "punchtime", 40 }, { "click", 15 },
                                      { "decay", 3500 }, { "sustain", 50 }, { "release", 300 }, { "harmonics", 60 }, { "octave", 50 },
                                      { "drivetype", 3 }, { "drive", 85 }, { "drivemode", 1 }, { "xover", 120 }, { "tone", 9000 }, { "sub", 50 },
                                      { "width", 35 }, { "lowcut", 1 }, { "clip", 60 }, { "output", -8.5 } } },
            { "Rage Rectified Buzz", "Rage", { { "wave", 1 }, { "glide", 100 }, { "glidecurve", 2 }, { "punch", 6 }, { "punchtime", 40 }, { "click", 12 },
                                      { "decay", 3000 }, { "sustain", 40 }, { "release", 280 }, { "veldrive", 40 },
                                      { "drivetype", 6 }, { "drive", 70 }, { "drivemode", 1 }, { "xover", 120 }, { "drivemix", 80 }, { "tone", 8500 },
                                      { "sub", 45 }, { "width", 30 }, { "lowcut", 1 }, { "clip", 50 }, { "output", -5.6 } } },

            // Boom Bap
            { "Boom Bap Warm Knock", "Boom Bap", { { "wave", 1 }, { "glidemode", 2 }, { "punch", 6 }, { "punchtime", 45 }, { "click", 30 },
                                      { "decay", 1200 }, { "sustain", 0 }, { "release", 200 }, { "velpunch", 30 },
                                      { "drivetype", 1 }, { "drive", 25 }, { "tone", 4000 }, { "sub", 30 }, { "glue", 40 }, { "output", 2.7 } } },
            { "Boom Bap Dusty Sub", "Boom Bap", { { "wave", 4 }, { "glidemode", 2 }, { "punch", 4 }, { "punchtime", 35 }, { "click", 20 },
                                      { "decay", 1600 }, { "sustain", 0 }, { "release", 220 },
                                      { "drivetype", 4 }, { "drive", 20 }, { "tone", 2500 }, { "sub", 35 }, { "lowcut", 2 }, { "output", 2.7 } } },

            // R&B / Pop
            { "R&B Smooth Sub", "R&B / Pop", { { "glide", 80 }, { "glidecurve", 1 }, { "punch", 3 }, { "punchtime", 35 }, { "click", 4 },
                                      { "decay", 3500 }, { "sustain", 70 }, { "release", 250 }, { "harmonics", 25 },
                                      { "drivetype", 0 }, { "drive", 12 }, { "tone", 6000 }, { "sub", 30 }, { "lowcut", 1 }, { "glue", 25 }, { "output", -0.2 } } },
            { "Pop Tight Sub", "R&B / Pop",  { { "glidemode", 2 }, { "punch", 5 }, { "punchtime", 35 }, { "click", 10 },
                                      { "decay", 700 }, { "sustain", 0 }, { "release", 150 }, { "harmonics", 45 },
                                      { "drivetype", 0 }, { "drive", 20 }, { "drivemode", 1 }, { "tone", 9000 }, { "sub", 30 },
                                      { "lowcut", 1 }, { "clip", 25 }, { "output", 4.0 } } },
            { "Bedroom Pop Round", "R&B / Pop", { { "wave", 1 }, { "glide", 90 }, { "glidecurve", 2 }, { "punch", 3 }, { "punchtime", 40 }, { "click", 5 },
                                      { "decay", 2500 }, { "sustain", 40 }, { "release", 300 }, { "octave", 20 },
                                      { "drivetype", 0 }, { "drive", 15 }, { "tone", 3000 }, { "sub", 30 }, { "lowcut", 1 }, { "output", 0.6 } } },

            // Afro / Amapiano
            { "Amapiano Log Drum", "Afro / Amapiano", { { "wave", 2 }, { "glidemode", 1 }, { "glide", 40 }, { "punch", 12 }, { "punchtime", 20 }, { "click", 35 },
                                      { "attack", 0.5 }, { "decay", 450 }, { "sustain", 0 }, { "release", 120 }, { "harmonics", 70 }, { "octave", 40 },
                                      { "drivetype", 1 }, { "drive", 35 }, { "tone", 8000 }, { "sub", 25 }, { "lowcut", 2 }, { "glue", 30 }, { "output", 4.5 } } },
            { "Log Drum Wood Pluck", "Afro / Amapiano", { { "wave", 1 }, { "glidemode", 1 }, { "glide", 30 }, { "punch", 9 }, { "punchtime", 15 }, { "click", 30 },
                                      { "attack", 0.3 }, { "decay", 520 }, { "sustain", 0 }, { "release", 100 }, { "harmonics", 80 }, { "octave", 25 },
                                      { "drivetype", 4 }, { "drive", 30 }, { "tone", 6500 }, { "sub", 20 }, { "lowcut", 2 }, { "output", 7.0 } } },
            { "Afro Bounce Sub", "Afro / Amapiano", { { "glidemode", 2 }, { "punch", 8 }, { "punchtime", 30 }, { "click", 15 },
                                      { "decay", 900 }, { "sustain", 0 }, { "release", 150 }, { "harmonics", 35 },
                                      { "drivetype", 0 }, { "drive", 25 }, { "tone", 9000 }, { "sub", 30 }, { "lowcut", 1 }, { "output", 4.0 } } },

            // Reggaeton
            { "Reggaeton Dembow Sub", "Reggaeton", { { "glidemode", 2 }, { "punch", 9 }, { "punchtime", 30 }, { "click", 20 },
                                      { "decay", 600 }, { "sustain", 0 }, { "release", 140 }, { "harmonics", 40 },
                                      { "drivetype", 0 }, { "drive", 30 }, { "tone", 9000 }, { "sub", 30 }, { "lowcut", 1 }, { "glue", 20 }, { "output", 4.9 } } },
            { "Reggaeton Round Long", "Reggaeton", { { "wave", 4 }, { "glide", 100 }, { "punch", 5 }, { "punchtime", 40 }, { "click", 12 },
                                      { "decay", 2500 }, { "sustain", 30 }, { "release", 250 }, { "harmonics", 20 },
                                      { "drivetype", 1 }, { "drive", 25 }, { "tone", 8000 }, { "sub", 35 }, { "lowcut", 1 }, { "output", 0.4 } } },

            // EDM / Future Bass
            { "Future Bass Wide Sub", "EDM / Future Bass", { { "wave", 3 }, { "glide", 60 }, { "glidecurve", 1 }, { "punch", 5 }, { "punchtime", 35 }, { "click", 10 },
                                      { "decay", 3000 }, { "sustain", 60 }, { "release", 300 },
                                      { "drivetype", 0 }, { "drive", 45 }, { "drivemode", 1 }, { "xover", 120 }, { "tone", 10000 }, { "sub", 40 },
                                      { "width", 60 }, { "lowcut", 1 }, { "glue", 40 }, { "clip", 30 }, { "output", -3.3 } } },
            { "EDM Festival Boom", "EDM / Future Bass", { { "glidemode", 2 }, { "punch", 18 }, { "punchtime", 25 }, { "click", 35 },
                                      { "decay", 1500 }, { "sustain", 0 }, { "release", 200 }, { "harmonics", 30 },
                                      { "drivetype", 2 }, { "drive", 45 }, { "tone", 12000 }, { "sub", 35 }, { "lowcut", 3 }, { "clip", 50 }, { "output", -5.3 } } },
            { "Distorted Kick Boom", "EDM / Future Bass", { { "glidemode", 2 }, { "punch", 24 }, { "punchtime", 20 }, { "click", 50 },
                                      { "decay", 700 }, { "sustain", 0 }, { "release", 150 },
                                      { "drivetype", 6 }, { "drive", 70 }, { "tone", 10000 }, { "sub", 40 }, { "lowcut", 3 }, { "clip", 60 }, { "output", -5.2 } } },

            // Cinematic
            { "Cinematic Sub Drop", "Cinematic", { { "wave", 4 }, { "glidemode", 2 }, { "punch", 3 }, { "punchtime", 60 }, { "click", 5 },
                                      { "decay", 6000 }, { "sustain", 0 }, { "release", 800 }, { "drop", 12 }, { "sigh", 1.5 }, { "sightime", 800 },
                                      { "drivetype", 1 }, { "drive", 20 }, { "tone", 6000 }, { "sub", 40 }, { "output", -0.5 } } },
            { "Cinematic Boom Hit", "Cinematic", { { "glidemode", 2 }, { "punch", 24 }, { "punchtime", 80 }, { "click", 40 },
                                      { "decay", 4000 }, { "sustain", 0 }, { "release", 600 }, { "harmonics", 30 },
                                      { "drivetype", 4 }, { "drive", 35 }, { "tone", 5000 }, { "sub", 40 }, { "lowcut", 1 }, { "glue", 30 }, { "output", -0.2 } } },

            // Clean sub
            { "Pure Sub Mono", "Clean Sub", { { "punch", 1 }, { "punchtime", 30 }, { "click", 0 }, { "glide", 90 }, { "glidecurve", 1 },
                                      { "decay", 3000 }, { "sustain", 100 }, { "release", 200 },
                                      { "drive", 0 }, { "tone", 20000 }, { "sub", 0 }, { "lowcut", 1 }, { "output", 0.8 } } },
            { "Clean Sub Harmonics", "Clean Sub", { { "punch", 2 }, { "punchtime", 30 }, { "click", 2 }, { "glide", 100 }, { "glidecurve", 1 },
                                      { "decay", 3000 }, { "sustain", 80 }, { "release", 220 }, { "harmonics", 60 },
                                      { "drive", 0 }, { "tone", 20000 }, { "sub", 0 }, { "lowcut", 1 }, { "output", 0.8 } } },
            { "Deep Sine Long", "Clean Sub", { { "punch", 2 }, { "punchtime", 40 }, { "click", 0 }, { "glide", 120 },
                                      { "decay", 8000 }, { "sustain", 0 }, { "release", 600 }, { "harmonics", 20 },
                                      { "drive", 0 }, { "tone", 20000 }, { "sub", 0 }, { "lowcut", 1 }, { "output", 1.4 } } },

            // Classic / Lo-Fi / lead
            { "Classic Circuit 808", "Classic", { { "wave", 4 }, { "glidemode", 2 }, { "punch", 10 }, { "punchtime", 12 }, { "click", 20 },
                                      { "decay", 3000 }, { "sustain", 0 }, { "release", 300 }, { "sigh", 0.8 }, { "sightime", 300 },
                                      { "drivetype", 0 }, { "drive", 15 }, { "tone", 12000 }, { "sub", 25 }, { "output", 1.2 } } },
            { "Lo-Fi Tape Sub", "Lo-Fi",    { { "wave", 1 }, { "glide", 110 }, { "punch", 4 }, { "punchtime", 40 }, { "click", 10 },
                                      { "decay", 2000 }, { "sustain", 20 }, { "release", 300 },
                                      { "drivetype", 1 }, { "drive", 30 }, { "tone", 2200 }, { "sub", 40 }, { "lowcut", 2 }, { "glue", 30 }, { "output", 0.7 } } },
            { "Glide Lead 808", "Lo-Fi",    { { "wave", 3 }, { "glide", 200 }, { "gliderate", 1 }, { "glidecurve", 1 }, { "punch", 4 }, { "punchtime", 40 }, { "click", 10 },
                                      { "decay", 4000 }, { "sustain", 70 }, { "release", 300 }, { "harmonics", 50 },
                                      { "drivetype", 1 }, { "drive", 40 }, { "drivemode", 1 }, { "tone", 7000 }, { "sub", 40 },
                                      { "width", 30 }, { "lowcut", 1 }, { "clip", 30 }, { "output", -4.3 } } },
        };
        return p;
    }

    juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
}

//==============================================================================
juce::StringArray Velvet808AudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

juce::String Velvet808AudioProcessor::presetCategory (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].category) : juce::String();
}

int Velvet808AudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String Velvet808AudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void Velvet808AudioProcessor::applyPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            float value = rp->convertFrom0to1 (rp->getDefaultValue());
            for (const auto& [id, v] : presets[(size_t) index].values)
                if (rp->getParameterID() == id) value = v;
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            rp->endChangeGesture();
        }

    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
}

Velvet808AudioProcessor::Velvet808AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout Velvet808AudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };
    auto unit = [] (const char* label, int decimals)
    {
        const juce::String l (label);
        return Attr().withLabel (l).withStringFromValueFunction ([l, decimals] (float v, int)
        {
            return juce::String (v, decimals) + " " + l;
        });
    };
    auto addFloat = [&params] (const char* id, int version, const char* name, Range range, float def, Attr attr)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, version }, name, range, def, attr));
    };
    auto addChoice = [&params] (const char* id, int version, const char* name, const juce::StringArray& items, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, version }, name, items, def));
    };
    const auto pct = Attr().withLabel ("%").withStringFromValueFunction (percentText);

    // ---- 1.x parameters (IDs, ranges and order unchanged)
    // Body
    addFloat ("tune",      1, "Tune",       Range (-24.0f, 24.0f, 1.0f),              0.0f, unit ("st", 0));
    addFloat ("fine",      1, "Fine",       Range (-100.0f, 100.0f, 1.0f),            0.0f, unit ("ct", 0));
    addFloat ("punch",     1, "Punch",      Range (0.0f, 24.0f, 0.1f),                6.0f, unit ("st", 1));
    addFloat ("punchtime", 1, "Punch Time", skewed (5.0f, 300.0f, 1.0f, 50.0f),      45.0f, unit ("ms", 0));
    addFloat ("click",     1, "Click",      Range (0.0f, 100.0f, 0.1f),              12.0f, pct);
    addFloat ("drop",      1, "Tail Drop",  Range (0.0f, 12.0f, 0.1f),                0.0f, unit ("st", 1));
    // Envelope & glide
    addFloat ("attack",    1, "Attack",     skewed (0.0f, 200.0f, 0.1f, 10.0f),       1.0f, unit ("ms", 1));
    addFloat ("decay",     1, "Decay",      skewed (50.0f, 10000.0f, 1.0f, 1500.0f), 3000.0f, unit ("ms", 0));
    addFloat ("sustain",   1, "Sustain",    Range (0.0f, 100.0f, 0.1f),               0.0f, pct);
    addFloat ("release",   1, "Release",    skewed (5.0f, 3000.0f, 1.0f, 300.0f),   250.0f, unit ("ms", 0));
    addChoice ("glidemode", 1, "Glide Mode", glideModeNames, 0);
    addFloat ("glide",     1, "Glide",      skewed (0.0f, 1500.0f, 1.0f, 150.0f),   120.0f, unit ("ms", 0));
    addFloat ("bend",      1, "Bend Range", Range (0.0f, 24.0f, 1.0f),               12.0f, unit ("st", 0));
    // Dirt & output
    addChoice ("drivetype", 1, "Drive Type", driveTypeNames, 0);
    addFloat ("drive",     1, "Drive",      Range (0.0f, 100.0f, 0.1f),              25.0f, pct);
    addFloat ("tone",      1, "Tone",       skewed (200.0f, 20000.0f, 1.0f, 3000.0f), 12000.0f, unit ("Hz", 0));
    addFloat ("sub",       1, "Sub",        Range (0.0f, 100.0f, 0.1f),              30.0f, pct);
    addFloat ("velocity",  1, "Velocity",   Range (0.0f, 100.0f, 0.1f),              30.0f, pct);
    addFloat ("output",    1, "Output",     Range (-24.0f, 12.0f, 0.1f),              0.0f, unit ("dB", 1));

    // ---- 2.0 parameters (appended; their defaults give the 1.x sound)
    addChoice ("wave",      2, "Wave", waveNames, 0);
    addFloat ("harmonics", 2, "Harmonics",    Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("octave",    2, "Octave Layer", Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("sigh",      2, "Sigh",         Range (0.0f, 3.0f, 0.01f),         0.0f, unit ("st", 2));
    addFloat ("sightime",  2, "Sigh Time",    skewed (20.0f, 1000.0f, 1.0f, 250.0f), 250.0f, unit ("ms", 0));
    addChoice ("glidecurve", 2, "Glide Curve", glideCurveNames, 0);
    addChoice ("gliderate",  2, "Glide Timing", glideTimingNames, 0);
    addChoice ("drivemode",  2, "Drive Mode", driveModeNames, 0);
    addFloat ("xover",     2, "Clean Below",  Range (60.0f, 150.0f, 1.0f),     100.0f, unit ("Hz", 0));
    addFloat ("drivemix",  2, "Drive Mix",    Range (0.0f, 100.0f, 0.1f),      100.0f, pct);
    addFloat ("veldrive",  2, "Vel > Drive",  Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("velpunch",  2, "Vel > Punch",  Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("width",     2, "Width",        Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("glue",      2, "Glue",         Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("clip",      2, "Clipper",      Range (0.0f, 100.0f, 0.1f),        0.0f, pct);
    addFloat ("ceiling",   2, "Ceiling",      Range (-6.0f, 0.0f, 0.1f),        -0.3f, unit ("dB", 1));
    addChoice ("lowcut",    2, "Low Cut", lowCutNames, 0);

    return { params.begin(), params.end() };
}

float Velvet808AudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

v808::Params Velvet808AudioProcessor::readParams() const
{
    v808::Params p;
    p.tune      = get ("tune");
    p.fine      = get ("fine");
    p.glideMs   = get ("glide");
    p.glideMode = (v808::GlideMode) juce::jlimit (0, 2, (int) get ("glidemode"));
    p.bendRange = get ("bend");
    p.punch     = get ("punch");
    p.punchMs   = get ("punchtime");
    p.click     = get ("click") / 100.0f;
    p.attackMs  = get ("attack");
    p.decayMs   = get ("decay");
    p.sustain   = get ("sustain") / 100.0f;
    p.releaseMs = get ("release");
    p.drop      = get ("drop");
    p.velocity  = get ("velocity") / 100.0f;
    p.wave      = (v808::Wave) juce::jlimit (0, v808::kNumWaves - 1, (int) get ("wave"));
    p.harmonics = get ("harmonics") / 100.0f;
    p.octave    = get ("octave") / 100.0f;
    p.sigh      = get ("sigh");
    p.sighMs    = get ("sightime");
    p.glideCurve = (v808::GlideCurve) juce::jlimit (0, 2, (int) get ("glidecurve"));
    p.glideConstantRate = (int) get ("gliderate") == 1;
    p.velPunch  = get ("velpunch") / 100.0f;
    return p;
}

v808::FxParams Velvet808AudioProcessor::readFxParams() const
{
    v808::FxParams f;
    f.driveType = (v808::DriveType) juce::jlimit (0, v808::kNumDriveTypes - 1, (int) get ("drivetype"));
    f.drive     = get ("drive") / 100.0f;
    f.toneHz    = get ("tone");
    f.sub       = get ("sub") / 100.0f;
    f.outputDb  = get ("output");
    f.keepSubClean = (int) get ("drivemode") == 1;
    f.xoverHz   = get ("xover");
    f.driveMix  = get ("drivemix") / 100.0f;
    f.velDrive  = get ("veldrive") / 100.0f;
    f.width     = get ("width") / 100.0f;
    f.glue      = get ("glue") / 100.0f;
    f.clip      = get ("clip") / 100.0f;
    f.ceilingDb = get ("ceiling");
    f.lowCut    = juce::jlimit (0, 3, (int) get ("lowcut"));
    return f;
}

bool Velvet808AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void Velvet808AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    engine.setVoiceParams (readParams());
    engine.setFxParams (readFxParams());
    engine.prepare (sampleRate);
    setLatencySamples (v808::Engine::latencySamples());
    prepared = true;
}

void Velvet808AudioProcessor::reset()
{
    if (prepared) engine.reset();
}

void Velvet808AudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    auto& voice = engine.getVoice();
    if (m.isNoteOn())
        voice.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        voice.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        voice.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn())
        voice.setSustainPedal (true);
    else if (m.isSustainPedalOff())
        voice.setSustainPedal (false);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        voice.allNotesOff();
}

void Velvet808AudioProcessor::renderRange (juce::AudioBuffer<float>& buffer, int numOut, int start, int len)
{
    if (numOut > 1)
    {
        engine.render (buffer.getWritePointer (0, start), buffer.getWritePointer (1, start), len);
        return;
    }
    // mono output: the mid signal (the width side cancels)
    float* o = buffer.getWritePointer (0, start);
    for (int done = 0; done < len; done += kScratch)
    {
        const int m = juce::jmin (kScratch, len - done);
        engine.render (scratchL.data(), scratchR.data(), m);
        for (int i = 0; i < m; ++i) o[done + i] = 0.5f * (scratchL[(size_t) i] + scratchR[(size_t) i]);
    }
}

void Velvet808AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOut = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels());
    buffer.clear();

    if (! prepared || numSamples == 0 || numOut == 0)
        return;

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    engine.setVoiceParams (readParams());
    engine.setFxParams (readFxParams());

    // render between MIDI events (sample accurate)
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        if (at > pos)
        {
            renderRange (buffer, numOut, pos, at - pos);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        renderRange (buffer, numOut, pos, numSamples - pos);

    // UI feeds
    const auto& voice = engine.getVoice();
    float peak = 0.0f;
    for (int ch = 0; ch < numOut; ++ch) peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, numSamples));
    uiPitch.store (voice.getPitch());
    uiHz.store (voice.getHz());
    uiEnv.store (voice.getLevel());
    uiOut.store (peak);
    uiGr.store (engine.getGainReductionDb());
    uiNote.store (voice.isActive() ? voice.getHeldNote() : -1);

    int w = scopeWrite.load();
    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getReadPointer (numOut > 1 ? 1 : 0);
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) w] = 0.5f * (l[i] + r[i]);
        w = (w + 1) % kScopeSize;
    }
    scopeWrite.store (w);
}

void Velvet808AudioProcessor::copyScope (float* dest, int n) const
{
    n = juce::jmin (n, kScopeSize);
    int r = (scopeWrite.load() - n + kScopeSize) % kScopeSize;
    for (int i = 0; i < n; ++i)
    {
        dest[i] = scope[(size_t) r];
        r = (r + 1) % kScopeSize;
    }
}

juce::AudioProcessorEditor* Velvet808AudioProcessor::createEditor()
{
    return new Velvet808AudioProcessorEditor (*this);
}

void Velvet808AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void Velvet808AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);

    // Parameters missing from the saved state (e.g. a 1.x project has none of the 2.0 ones) get their defaults,
    // which reproduce the 1.x sound. (APVTS would otherwise keep whatever value they had before.)
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (! tree.getChildWithProperty ("id", rp->getParameterID()).isValid())
            {
                juce::ValueTree child ("PARAM");
                child.setProperty ("id", rp->getParameterID(), nullptr);
                child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
                tree.appendChild (child, nullptr);
            }

    apvts.replaceState (tree);
    currentPreset.store (juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0)));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Velvet808AudioProcessor();
}
