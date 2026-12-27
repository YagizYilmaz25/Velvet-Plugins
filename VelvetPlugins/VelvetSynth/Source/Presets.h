#pragma once

// Velvet Yakamoz (formerly Velvet Synth) – factory presets (all original Velvet sounds).
// The order is fixed: a saved project stores the program number, so new presets only go at the end.
// Each preset lists only what differs from the default patch; values are in the parameters' own units.

#include <utility>
#include <vector>
#include "PresetSearch.h"

namespace vsynth
{

using PresetValues = std::vector<std::pair<const char*, float>>;

// category: the sound's role (an id from presetCategories() in PresetSearch.h), tags: space-separated genre and
// character ids, desc: one Turkish sentence (the browser's tooltip). 2.0 entries get their metadata from
// detail::legacyMeta() below, so their text stays exactly as it was.
struct FactoryPreset
{
    const char* category;
    const char* name;
    PresetValues values;
    const char* tags = "";
    const char* desc = "";
};

// Choice indexes used below
//  mode:   0 Poly, 1 Mono, 2 Unison, 3 Para
//  wave:   0 Tri, 1 Shark, 2 Saw, 3 Square, 4 Wide pulse, 5 Narrow pulse
//  range:  0 LO, 1 32', 2 16', 3 8', 4 4', 5 2'
//  lfowave: 0 Tri, 1 Square, 2 Saw, 3 Ramp, 4 S&H, 5 Smooth
//  chorus: 0 Off, 1 I, 2 II, 3 I+II
//  arpmode: 0 Up, 1 Down, 2 Up-Down, 3 Random, 4 Played;  arprate: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32

namespace detail
{
// the 128 presets of 2.0 (program numbers 0-127), values unchanged
inline std::vector<FactoryPreset> legacyPresets()
{
    return
    {
        { "Init", "Init", {} },

        // ---------------- BASS
        { "Bass", "Kadife Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 70 }, { "o2tune", 0.05f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 55 }, { "o3tune", -0.06f },
            { "cutoff", 260 }, { "reso", 28 }, { "envamt", 48 }, { "keytrack", 50 },
            { "fa", 0.002f }, { "fd", 0.32f }, { "fs", 0.12f }, { "fr", 0.12f },
            { "aa", 0.002f }, { "ad", 0.6f }, { "as", 0.85f }, { "ar", 0.08f },
            { "mixdrive", 35 }, { "glide", 0.03f }, { "legato", 1 }, { "volume", 1.3f } } },

        { "Bass", "Gece Treni", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 80 }, { "o2tune", 7.0f },
            { "cutoff", 180 }, { "reso", 55 }, { "envamt", 62 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.22f }, { "fs", 0.0f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.7f }, { "ar", 0.1f },
            { "mixdrive", 60 }, { "volume", 1.7f } } },

        { "Bass", "Alt Kat", {
            { "mode", 1 }, { "o1wave", 0 }, { "o1range", 1 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 35 },
            { "cutoff", 420 }, { "reso", 10 }, { "envamt", 20 }, { "keytrack", 70 },
            { "fa", 0.003f }, { "fd", 0.5f }, { "fs", 0.4f }, { "fr", 0.2f },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.12f },
            { "mixdrive", 20 }, { "glide", 0.06f }, { "legato", 1 }, { "volume", 5.9f } } },

        { "Bass", "Lastik Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 100 }, { "o2tune", -0.12f },
            { "cutoff", 140 }, { "reso", 72 }, { "envamt", 70 }, { "keytrack", 30 },
            { "fa", 0.001f }, { "fd", 0.16f }, { "fs", 0.05f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.8f }, { "ar", 0.06f },
            { "mixdrive", 45 }, { "glide", 0.08f }, { "legato", 1 }, { "volume", 0.2f } } },

        // ---------------- LEAD
        { "Lead", "Bakır Lead", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 3 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 3 }, { "o2level", 90 }, { "o2tune", 0.1f },
            { "o3wave", 3 }, { "o3range", 2 }, { "o3level", 60 },
            { "cutoff", 900 }, { "reso", 35 }, { "envamt", 40 }, { "keytrack", 70 },
            { "fa", 0.01f }, { "fd", 0.6f }, { "fs", 0.45f }, { "fr", 0.3f },
            { "aa", 0.005f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.25f },
            { "lfopitch", 18 }, { "lforate", 5.5f }, { "wheel", 100 },
            { "glide", 0.09f }, { "legato", 1 }, { "mixdrive", 40 }, { "volume", -5.0f } } },

        { "Lead", "Islık", {
            { "mode", 1 }, { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 },
            { "o2level", 0 }, { "noise", 8 },
            { "cutoff", 2400 }, { "reso", 82 }, { "envamt", 10 }, { "keytrack", 100 },
            { "aa", 0.06f }, { "ad", 0.3f }, { "as", 0.9f }, { "ar", 0.4f },
            { "lfopitch", 25 }, { "lforate", 5.0f }, { "wheel", 60 },
            { "glide", 0.12f }, { "legato", 1 }, { "chorus", 1 }, { "chorusmix", 35 }, { "volume", -4.1f } } },

        { "Lead", "Kızgın Kurşun", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 80 }, { "o2tune", 12.0f },
            { "cutoff", 1500 }, { "reso", 40 }, { "envamt", 30 }, { "keytrack", 60 },
            { "fa", 0.005f }, { "fd", 0.5f }, { "fs", 0.5f }, { "fr", 0.3f },
            { "aa", 0.003f }, { "as", 1.0f }, { "ar", 0.2f },
            { "unidetune", 35 }, { "width", 80 },
            { "dist", 1 }, { "distdrive", 55 }, { "disttone", 55 }, { "distlevel", 45 },
            { "glide", 0.05f }, { "volume", -16.9f } } },

        { "Lead", "Sync Hissi", {
            { "mode", 1 }, { "o1wave", 4 }, { "o1level", 100 }, { "o2wave", 5 }, { "o2level", 70 }, { "o2tune", 5.0f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 50 },
            { "cutoff", 1800 }, { "reso", 45 }, { "envamt", 35 }, { "keytrack", 80 },
            { "lfopw", 60 }, { "lforate", 0.6f }, { "wheel", 0 },
            { "aa", 0.004f }, { "as", 0.9f }, { "ar", 0.2f }, { "glide", 0.04f }, { "volume", -6.1f } } },

        // ---------------- PAD
        { "Pad", "Cam Bulut", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.11f },
            { "o3wave", 4 }, { "o3range", 4 }, { "o3level", 40 },
            { "cutoff", 1100 }, { "reso", 18 }, { "envamt", 22 }, { "keytrack", 40 },
            { "fa", 1.2f }, { "fd", 2.0f }, { "fs", 0.6f }, { "fr", 2.2f },
            { "aa", 0.9f }, { "ad", 1.5f }, { "as", 0.85f }, { "ar", 2.5f },
            { "lfofilter", 12 }, { "lforate", 0.25f }, { "wheel", 0 },
            { "chorus", 2 }, { "chorusmix", 70 }, { "analog", 55 }, { "width", 90 }, { "volume", -9.1f } } },

        { "Pad", "Sıcak Halı", {
            { "mode", 0 }, { "o1wave", 1 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 2 }, { "o2level", 70 },
            { "o3wave", 2 }, { "o3level", 50 }, { "o3tune", -0.09f },
            { "cutoff", 700 }, { "reso", 12 }, { "envamt", 18 },
            { "fa", 0.8f }, { "fd", 1.0f }, { "fs", 0.7f }, { "fr", 1.6f },
            { "aa", 0.6f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.8f },
            { "chorus", 1 }, { "chorusmix", 60 }, { "analog", 45 }, { "volume", -9.8f } } },

        { "Pad", "Kuzey Işığı", {
            { "mode", 0 }, { "o1wave", 5 }, { "o1level", 80 }, { "o2wave", 4 }, { "o2level", 80 }, { "o2tune", 7.0f },
            { "o3wave", 2 }, { "o3range", 4 }, { "o3level", 45 }, { "o3tune", 0.08f },
            { "cutoff", 1600 }, { "reso", 38 }, { "envamt", 25 },
            { "fa", 2.5f }, { "fd", 3.0f }, { "fs", 0.4f }, { "fr", 3.0f },
            { "aa", 1.5f }, { "as", 0.9f }, { "ar", 3.5f },
            { "lfopw", 45 }, { "lfofilter", 20 }, { "lforate", 0.18f }, { "lfowave", 5 }, { "wheel", 0 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "width", 100 }, { "volume", -7.0f } } },

        { "Pad", "Yavaş Nefes", {
            { "mode", 3 }, { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 2 }, { "o2level", 90 },
            { "o3wave", 3 }, { "o3level", 70 }, { "o4wave", 2 }, { "o4level", 70 }, { "o4tune", 0.1f },
            { "cutoff", 500 }, { "reso", 30 }, { "envamt", 45 },
            { "fa", 2.0f }, { "fd", 2.5f }, { "fs", 0.35f }, { "fr", 2.5f },
            { "aa", 1.2f }, { "as", 0.9f }, { "ar", 2.0f },
            { "chorus", 2 }, { "chorusmix", 55 }, { "analog", 50 }, { "volume", -2.1f } } },

        // ---------------- KEYS / POLY
        { "Keys", "Fildişi Brass", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 85 }, { "o2tune", 0.08f },
            { "cutoff", 600 }, { "reso", 15 }, { "envamt", 48 }, { "keytrack", 50 },
            { "fa", 0.07f }, { "fd", 0.5f }, { "fs", 0.45f }, { "fr", 0.35f },
            { "aa", 0.03f }, { "ad", 0.5f }, { "as", 0.85f }, { "ar", 0.35f },
            { "velfilter", 45 }, { "chorus", 1 }, { "chorusmix", 40 }, { "volume", -10.5f } } },

        { "Keys", "Tahta Pluck", {
            { "mode", 0 }, { "o1wave", 3 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 50 },
            { "cutoff", 380 }, { "reso", 30 }, { "envamt", 55 }, { "keytrack", 80 },
            { "fa", 0.001f }, { "fd", 0.28f }, { "fs", 0.0f }, { "fr", 0.25f },
            { "aa", 0.001f }, { "ad", 0.9f }, { "as", 0.0f }, { "ar", 0.35f },
            { "velfilter", 50 }, { "chorus", 2 }, { "chorusmix", 45 }, { "volume", -5.5f } } },

        { "Keys", "Akor Makinesi", {
            { "mode", 3 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 100 },
            { "o3wave", 2 }, { "o3level", 100 }, { "o4wave", 2 }, { "o4level", 100 },
            { "cutoff", 300 }, { "reso", 40 }, { "envamt", 60 },
            { "fa", 0.001f }, { "fd", 0.35f }, { "fs", 0.15f }, { "fr", 0.3f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.7f }, { "ar", 0.3f },
            { "mixdrive", 50 }, { "chorus", 1 }, { "chorusmix", 50 }, { "volume", -0.2f } } },

        { "Keys", "Eski Org", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 70 },
            { "o3wave", 0 }, { "o3range", 5 }, { "o3level", 45 }, { "o4wave", 0 }, { "o4range", 2 }, { "o4level", 55 },
            { "cutoff", 5000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.004f }, { "ad", 0.1f }, { "as", 1.0f }, { "ar", 0.05f },
            { "lfoamp", 15 }, { "lforate", 6.5f }, { "wheel", 0 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "volume", -11.8f } } },

        // ---------------- ARP / SEQ
        { "Arp", "Neon Merdiven", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 45 },
            { "cutoff", 700 }, { "reso", 52 }, { "envamt", 45 },
            { "fa", 0.001f }, { "fd", 0.2f }, { "fs", 0.1f }, { "fr", 0.2f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.6f }, { "ar", 0.2f },
            { "arp", 1 }, { "arpmode", 2 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 55 },
            { "chorus", 2 }, { "chorusmix", 40 }, { "volume", -2.3f } } },

        { "Arp", "Damla Arp", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 35 },
            { "cutoff", 1500 }, { "reso", 60 }, { "envamt", 30 }, { "keytrack", 80 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.0f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.25f }, { "as", 0.0f }, { "ar", 0.25f },
            { "arp", 1 }, { "arpmode", 3 }, { "arpoct", 3 }, { "arprate", 4 }, { "arpgate", 40 },
            { "chorus", 3 }, { "chorusmix", 50 }, { "volume", -1.7f } } },

        { "Arp", "Taksi Bas Arp", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 60 },
            { "cutoff", 220 }, { "reso", 50 }, { "envamt", 55 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.05f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.7f }, { "ar", 0.05f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 1 }, { "arprate", 3 }, { "arpgate", 70 },
            { "mixdrive", 45 }, { "volume", -1.2f } } },

        // ---------------- FX / TEXTURE
        { "FX", "Rüzgar", {
            { "mode", 0 }, { "o1level", 0 }, { "o2level", 0 }, { "noise", 100 }, { "noisecolor", 1 },
            { "cutoff", 900 }, { "reso", 75 }, { "envamt", 0 }, { "keytrack", 100 },
            { "aa", 1.5f }, { "as", 1.0f }, { "ar", 3.0f },
            { "lfofilter", 45 }, { "lforate", 0.12f }, { "lfowave", 5 }, { "wheel", 0 },
            { "chorus", 3 }, { "chorusmix", 70 }, { "volume", -6.3f } } },

        { "FX", "Robot Damla", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 0 }, { "o2level", 0 },
            { "cutoff", 600 }, { "reso", 80 }, { "envamt", 20 },
            { "lfofilter", 60 }, { "lforate", 7.0f }, { "lfowave", 4 }, { "wheel", 0 },
            { "aa", 0.002f }, { "as", 1.0f }, { "ar", 0.3f }, { "volume", -6.0f } } },

        { "FX", "Uzay İstasyonu", {
            { "mode", 0 }, { "o1wave", 5 }, { "o1level", 80 }, { "o2wave", 1 }, { "o2range", 4 }, { "o2level", 70 }, { "o2tune", -5.0f },
            { "o3wave", 2 }, { "o3range", 5 }, { "o3level", 40 }, { "o3tune", 0.3f },
            { "cutoff", 2000 }, { "reso", 65 }, { "envamt", -35 },
            { "fa", 3.0f }, { "fd", 4.0f }, { "fs", 0.5f }, { "fr", 4.0f },
            { "aa", 2.0f }, { "as", 1.0f }, { "ar", 4.0f },
            { "lfopitch", 4 }, { "lfofilter", 25 }, { "lforate", 0.3f }, { "lfowave", 5 }, { "wheel", 0 },
            { "analog", 80 }, { "chorus", 3 }, { "chorusmix", 80 }, { "width", 100 }, { "volume", -4.5f } } },

        // ================================================================================================
        // 1.1.0: 80s synth-pop and synthwave sounds (our own programming; Juno / OB / Prophet-style patches).
        // hpf, echo* and verb* are the 1.1.0 space effects.

        // ---------------- 80s SYNTH-POP
        { "80s Synth-Pop", "Synthwave Lead Bright", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 58 }, { "o2tune", 0.04f },
            { "o3level", 0 },
            { "cutoff", 3400 }, { "reso", 14 }, { "envamt", 16 }, { "keytrack", 60 }, { "velfilter", 20 },
            { "fa", 0.002f }, { "fd", 0.22f }, { "fs", 0.75f }, { "fr", 0.35f },
            { "aa", 0.008f }, { "ad", 0.9f }, { "as", 0.6f }, { "ar", 0.38f },
            { "mixdrive", 32 }, { "analog", 40 }, { "width", 70 },
            { "chorus", 1 }, { "chorusmix", 55 }, { "hpf", 140 },
            { "echodiv", 3 }, { "echofb", 28 }, { "echotone", 45 }, { "echomix", 24 },
            { "verbtype", 0 }, { "verbdecay", 2.2f }, { "verbmix", 34 }, { "volume", -4.9f } } },

        { "80s Synth-Pop", "Synthwave Lead Wide", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 55 },
            { "cutoff", 3000 }, { "reso", 12 }, { "envamt", 18 }, { "keytrack", 60 },
            { "fa", 0.002f }, { "fd", 0.25f }, { "fs", 0.7f }, { "fr", 0.35f },
            { "aa", 0.008f }, { "ad", 0.9f }, { "as", 0.65f }, { "ar", 0.35f },
            { "unidetune", 16 }, { "width", 90 }, { "mixdrive", 28 }, { "analog", 35 },
            { "chorus", 2 }, { "chorusmix", 40 }, { "hpf", 150 }, { "glide", 0.03f },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 45 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 2.4f }, { "verbmix", 32 }, { "volume", -10.5f } } },

        { "80s Synth-Pop", "Gece Sürüşü Lead", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2level", 70 }, { "o2tune", -0.08f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 40 },
            { "cutoff", 1900 }, { "reso", 22 }, { "envamt", 24 }, { "keytrack", 70 },
            { "fa", 0.01f }, { "fd", 0.5f }, { "fs", 0.55f }, { "fr", 0.4f },
            { "aa", 0.012f }, { "ad", 0.6f }, { "as", 0.9f }, { "ar", 0.45f },
            { "lfopitch", 10 }, { "lforate", 5.4f }, { "wheel", 0 },
            { "glide", 0.07f }, { "legato", 1 }, { "mixdrive", 35 },
            { "chorus", 1 }, { "chorusmix", 35 }, { "hpf", 90 },
            { "echodiv", 4 }, { "echofb", 38 }, { "echotone", 40 }, { "echomix", 26 },
            { "verbtype", 2 }, { "verbdecay", 3.8f }, { "verbmix", 34 }, { "volume", -4.8f } } },

        { "80s Synth-Pop", "Neon Kare Lead", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 38 }, { "o2tune", 0.06f },
            { "cutoff", 2600 }, { "reso", 18 }, { "envamt", 20 }, { "keytrack", 70 },
            { "fa", 0.003f }, { "fd", 0.3f }, { "fs", 0.6f }, { "fr", 0.3f },
            { "aa", 0.006f }, { "ad", 0.5f }, { "as", 0.85f }, { "ar", 0.35f },
            { "lfopitch", 9 }, { "lforate", 5.8f }, { "wheel", 0 },
            { "glide", 0.04f }, { "legato", 1 }, { "mixdrive", 25 },
            { "chorus", 1 }, { "chorusmix", 45 }, { "hpf", 120 },
            { "echodiv", 3 }, { "echofb", 32 }, { "echotone", 50 }, { "echomix", 25 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 30 }, { "volume", -7.4f } } },

        { "80s Synth-Pop", "Night Drive Pluck", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 50 },
            { "cutoff", 700 }, { "reso", 22 }, { "envamt", 50 }, { "keytrack", 80 }, { "velfilter", 40 },
            { "fa", 0.001f }, { "fd", 0.28f }, { "fs", 0.05f }, { "fr", 0.3f },
            { "aa", 0.001f }, { "ad", 0.7f }, { "as", 0.0f }, { "ar", 0.4f },
            { "mixdrive", 25 }, { "analog", 30 },
            { "chorus", 1 }, { "chorusmix", 55 }, { "hpf", 160 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 55 }, { "echomix", 26 },
            { "verbtype", 0 }, { "verbdecay", 1.8f }, { "verbmix", 28 }, { "volume", -1.4f } } },

        { "80s Synth-Pop", "Kristal Hook", {
            { "mode", 0 }, { "o1wave", 5 }, { "o1range", 4 }, { "o1level", 100 },
            { "o2wave", 0 }, { "o2range", 5 }, { "o2level", 55 },
            { "o3wave", 2 }, { "o3range", 3 }, { "o3level", 45 },
            { "cutoff", 1800 }, { "reso", 20 }, { "envamt", 40 }, { "keytrack", 90 },
            { "fa", 0.001f }, { "fd", 0.4f }, { "fs", 0.15f }, { "fr", 0.5f },
            { "aa", 0.001f }, { "ad", 1.2f }, { "as", 0.0f }, { "ar", 0.7f },
            { "chorus", 2 }, { "chorusmix", 50 }, { "hpf", 220 },
            { "echodiv", 5 }, { "echofb", 35 }, { "echotone", 60 }, { "echomix", 24 },
            { "verbtype", 0 }, { "verbdecay", 2.6f }, { "verbmix", 36 }, { "volume", -1.6f } } },

        { "80s Synth-Pop", "Neon Brass", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.1f },
            { "cutoff", 500 }, { "reso", 10 }, { "envamt", 50 }, { "keytrack", 55 }, { "velfilter", 45 },
            { "fa", 0.07f }, { "fd", 0.6f }, { "fs", 0.45f }, { "fr", 0.35f },
            { "aa", 0.02f }, { "ad", 0.6f }, { "as", 0.85f }, { "ar", 0.35f },
            { "mixdrive", 30 }, { "analog", 45 },
            { "chorus", 1 }, { "chorusmix", 40 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 25 }, { "volume", -10.5f } } },

        { "80s Synth-Pop", "Midnight Velvet Pad", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 },
            { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.12f },
            { "o3wave", 5 }, { "o3range", 4 }, { "o3level", 35 },
            { "cutoff", 750 }, { "reso", 16 }, { "envamt", 20 }, { "keytrack", 40 },
            { "fa", 1.4f }, { "fd", 2.5f }, { "fs", 0.6f }, { "fr", 2.5f },
            { "aa", 1.1f }, { "ad", 1.5f }, { "as", 0.9f }, { "ar", 2.8f },
            { "lfopw", 35 }, { "lfofilter", 8 }, { "lforate", 0.3f }, { "wheel", 0 },
            { "analog", 55 }, { "width", 95 },
            { "chorus", 2 }, { "chorusmix", 65 }, { "hpf", 120 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 42 }, { "volume", -7.4f } } },

        { "80s Synth-Pop", "Retro Pop Strings Wide", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 },
            { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 60 }, { "o2tune", 0.08f },
            { "o3wave", 4 }, { "o3level", 50 }, { "o3tune", -0.06f },
            { "cutoff", 2300 }, { "reso", 8 }, { "envamt", 12 }, { "keytrack", 50 },
            { "fa", 0.5f }, { "fd", 1.0f }, { "fs", 0.8f }, { "fr", 1.2f },
            { "aa", 0.35f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.4f },
            { "lfopw", 40 }, { "lforate", 0.5f }, { "wheel", 0 },
            { "analog", 45 }, { "width", 100 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "hpf", 250 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 36 }, { "volume", -6.7f } } },

        { "80s Synth-Pop", "Retro Pop Bass", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 85 }, { "o2tune", 0.09f },
            { "o3wave", 3 }, { "o3range", 1 }, { "o3level", 45 },
            { "cutoff", 320 }, { "reso", 22 }, { "envamt", 42 }, { "keytrack", 50 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.25f }, { "fr", 0.12f },
            { "aa", 0.001f }, { "ad", 0.35f }, { "as", 0.85f }, { "ar", 0.07f },
            { "mixdrive", 45 }, { "volume", -0.6f } } },

        { "80s Synth-Pop", "Dark Pop Bass", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 1 }, { "o2level", 70 },
            { "cutoff", 220 }, { "reso", 35 }, { "envamt", 48 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.24f }, { "fs", 0.2f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.08f },
            { "glide", 0.04f }, { "legato", 1 }, { "mixdrive", 55 }, { "volume", -0.6f } } },

        { "80s Synth-Pop", "Disco Pulse Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 45 },
            { "cutoff", 900 }, { "reso", 30 }, { "envamt", 40 }, { "keytrack", 70 },
            { "fa", 0.001f }, { "fd", 0.16f }, { "fs", 0.1f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.5f }, { "ar", 0.15f },
            { "arp", 1 }, { "arpmode", 2 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 50 },
            { "chorus", 1 }, { "chorusmix", 45 }, { "hpf", 150 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 50 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 1.8f }, { "verbmix", 25 }, { "volume", -1.1f } } },

        { "80s Synth-Pop", "City Pop Keys", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 35 },
            { "o3wave", 2 }, { "o3level", 30 }, { "o3tune", 0.05f },
            { "cutoff", 1100 }, { "reso", 10 }, { "envamt", 30 }, { "keytrack", 70 }, { "velfilter", 45 },
            { "fa", 0.001f }, { "fd", 0.6f }, { "fs", 0.25f }, { "fr", 0.6f },
            { "aa", 0.002f }, { "ad", 1.6f }, { "as", 0.3f }, { "ar", 0.6f },
            { "lfoamp", 6 }, { "lforate", 4.5f }, { "wheel", 0 },
            { "chorus", 1 }, { "chorusmix", 55 },
            { "verbtype", 1 }, { "verbdecay", 1.4f }, { "verbmix", 28 }, { "volume", -7.5f } } },

        // ---------------- SYNTHWAVE
        { "Synthwave", "Dark Synthwave Lead", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2level", 0 },
            { "cutoff", 1300 }, { "reso", 45 }, { "envamt", 14 }, { "keytrack", 80 },
            { "fa", 0.001f }, { "fd", 0.57f }, { "fs", 0.06f }, { "fr", 0.6f },
            { "aa", 0.012f }, { "ad", 0.45f }, { "as", 0.76f }, { "ar", 0.85f },
            { "unidetune", 8 }, { "width", 100 }, { "mixdrive", 26 },
            { "chorus", 2 }, { "chorusmix", 30 }, { "hpf", 450 },
            { "echodiv", 4 }, { "echofb", 25 }, { "echotone", 40 }, { "echomix", 16 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 26 }, { "volume", -5.0f } } },

        { "Synthwave", "Dark Synthwave Bass", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 3 }, { "o2level", 75 },
            { "cutoff", 727 }, { "reso", 40 }, { "envamt", 18 }, { "keytrack", 30 },
            { "fa", 0.001f }, { "fd", 2.5f }, { "fs", 0.0f }, { "fr", 0.3f },
            { "aa", 0.002f }, { "ad", 2.0f }, { "as", 0.8f }, { "ar", 0.12f },
            { "lfopitch", 8 }, { "lfofilter", 4 }, { "lforate", 5.3f }, { "wheel", 0 },
            { "mixdrive", 30 }, { "volume", -2.0f } } },

        { "Synthwave", "Synthwave Drive Bass", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 1 }, { "o2level", 80 }, { "o2tune", 0.05f },
            { "cutoff", 1077 }, { "reso", 15 }, { "envamt", 22 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.3f }, { "fs", 0.4f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.08f },
            { "mixdrive", 60 }, { "volume", -0.3f } } },

        { "Synthwave", "Midnight Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 30 },
            { "cutoff", 1500 }, { "reso", 18 }, { "envamt", 18 }, { "keytrack", 60 },
            { "fa", 0.001f }, { "fd", 0.3f }, { "fs", 0.0f }, { "fr", 0.3f },
            { "aa", 0.004f }, { "ad", 0.3f }, { "as", 0.6f }, { "ar", 0.5f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 1 }, { "arprate", 1 }, { "arpgate", 70 },
            { "chorus", 1 }, { "chorusmix", 60 }, { "hpf", 300 },
            { "echodiv", 3 }, { "echofb", 25 }, { "echotone", 40 }, { "echomix", 16 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 25 }, { "volume", 3.5f } } },

        { "Synthwave", "Dark Synthwave Strings", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 95 },
            { "o2wave", 5 }, { "o2level", 85 }, { "o2tune", 0.12f },
            { "cutoff", 650 }, { "reso", 12 }, { "envamt", 22 }, { "keytrack", 50 },
            { "fa", 0.044f }, { "fd", 5.4f }, { "fs", 0.5f }, { "fr", 1.5f },
            { "aa", 0.25f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.5f },
            { "analog", 45 }, { "width", 100 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "hpf", 180 },
            { "verbtype", 2 }, { "verbdecay", 3.5f }, { "verbmix", 32 }, { "volume", -6.0f } } },

        { "Synthwave", "Highway Lead", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 60 },
            { "cutoff", 2400 }, { "reso", 25 }, { "envamt", 25 }, { "keytrack", 60 },
            { "fa", 0.002f }, { "fd", 0.4f }, { "fs", 0.6f }, { "fr", 0.35f },
            { "aa", 0.004f }, { "ad", 0.5f }, { "as", 0.95f }, { "ar", 0.35f },
            { "unidetune", 22 }, { "width", 85 }, { "glide", 0.05f }, { "mixdrive", 40 },
            { "dist", 1 }, { "distdrive", 35 }, { "disttone", 55 }, { "distlevel", 45 },
            { "hpf", 110 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 45 }, { "echomix", 20 },
            { "verbtype", 2 }, { "verbdecay", 2.8f }, { "verbmix", 30 }, { "volume", -16.3f } } },

        { "Synthwave", "Sunset Chase Lead", {
            { "mode", 1 }, { "o1wave", 4 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2level", 65 }, { "o2tune", 0.07f },
            { "cutoff", 2000 }, { "reso", 20 }, { "envamt", 22 }, { "keytrack", 70 },
            { "fa", 0.005f }, { "fd", 0.45f }, { "fs", 0.6f }, { "fr", 0.4f },
            { "aa", 0.01f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.5f },
            { "lfopitch", 11 }, { "lforate", 5.2f }, { "lfopw", 20 }, { "wheel", 0 },
            { "glide", 0.06f }, { "legato", 1 }, { "mixdrive", 30 },
            { "chorus", 1 }, { "chorusmix", 35 }, { "hpf", 100 },
            { "echodiv", 4 }, { "echofb", 45 }, { "echotone", 40 }, { "echomix", 28 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 34 }, { "volume", -6.5f } } },

        { "Synthwave", "Kızıl Far Lead", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 },
            { "o2wave", 5 }, { "o2range", 4 }, { "o2level", 45 },
            { "cutoff", 1600 }, { "reso", 38 }, { "envamt", 30 }, { "keytrack", 75 },
            { "fa", 0.002f }, { "fd", 0.35f }, { "fs", 0.45f }, { "fr", 0.3f },
            { "aa", 0.004f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.35f },
            { "lfopw", 35 }, { "lforate", 0.8f }, { "wheel", 0 },
            { "glide", 0.03f }, { "legato", 1 }, { "mixdrive", 35 },
            { "hpf", 130 },
            { "echodiv", 3 }, { "echofb", 35 }, { "echotone", 45 }, { "echomix", 24 },
            { "verbtype", 0 }, { "verbdecay", 2.4f }, { "verbmix", 30 }, { "volume", -7.0f } } },

        { "Synthwave", "Retro Brass Stab", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2level", 95 }, { "o2tune", -0.12f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 40 },
            { "cutoff", 420 }, { "reso", 14 }, { "envamt", 55 }, { "keytrack", 55 }, { "velfilter", 40 },
            { "fa", 0.08f }, { "fd", 0.7f }, { "fs", 0.5f }, { "fr", 0.4f },
            { "aa", 0.015f }, { "ad", 0.7f }, { "as", 0.85f }, { "ar", 0.4f },
            { "mixdrive", 45 }, { "analog", 50 }, { "width", 80 },
            { "hpf", 90 },
            { "verbtype", 3 }, { "verbdecay", 1.8f }, { "verbmix", 28 }, { "volume", -10.1f } } },

        { "Synthwave", "Neon Haze Pad", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 },
            { "o2wave", 4 }, { "o2level", 70 }, { "o2tune", 0.1f },
            { "o3wave", 3 }, { "o3range", 2 }, { "o3level", 30 },
            { "cutoff", 900 }, { "reso", 14 }, { "envamt", 18 }, { "keytrack", 40 },
            { "fa", 0.9f }, { "fd", 2.0f }, { "fs", 0.65f }, { "fr", 2.0f },
            { "aa", 0.7f }, { "ad", 1.5f }, { "as", 0.9f }, { "ar", 2.2f },
            { "lfopw", 30 }, { "lforate", 0.4f }, { "wheel", 0 },
            { "analog", 50 }, { "width", 95 },
            { "chorus", 2 }, { "chorusmix", 70 }, { "hpf", 140 },
            { "verbtype", 2 }, { "verbdecay", 4.5f }, { "verbmix", 38 }, { "volume", -8.2f } } },

        { "Synthwave", "Neon Grid Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 3 }, { "o2level", 55 },
            { "cutoff", 420 }, { "reso", 48 }, { "envamt", 45 }, { "keytrack", 60 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.08f }, { "fr", 0.12f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.6f }, { "ar", 0.1f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 60 },
            { "mixdrive", 40 },
            { "echodiv", 3 }, { "echofb", 25 }, { "echotone", 35 }, { "echomix", 14 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 18 }, { "volume", -1.9f } } },

        { "Synthwave", "Turbo Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 55 },
            { "cutoff", 260 }, { "reso", 45 }, { "envamt", 55 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.1f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.8f }, { "ar", 0.06f },
            { "mixdrive", 55 }, { "dist", 1 }, { "distdrive", 25 }, { "disttone", 45 }, { "distlevel", 50 },
            { "volume", -4.3f } } },

        // ================================================================================================
        // 2.0 library, organised by style (all our own patches). New parameters: unicount / uniblend (super unison),
        // filtertype / filtermorph / prehpf, sync, fm, lfodelay, lfo2*, ma..mr (mod envelope), m1..m8 (mod matrix),
        // macro1..4, chorus 4-6 (vintage), chorushiss, polyphony.
        // Mod matrix sources: 1 LFO1, 2 LFO2, 3 FiltEnv, 4 AmpEnv, 5 ModEnv, 6 Vel, 7 Wheel, 8 AT, 9 Key, 10 Random,
        //   11 Bend, 12 UniIdx, 13-16 Macro 1-4.   Destinations: 1 Pitch, 2-5 Osc pitch, 6-9 Osc level, 10 PW, 11 Cutoff,
        //   12 Reso, 13 Morph, 14 Amp, 15 Pan, 16 LFO1 rate, 17 LFO2 rate, 18 Drive, 19 Noise, 20 Uni detune, 21 FM,
        //   22 Echo, 23 Reverb.   Filter types: 0 Ladder 24, 1 Ladder 18, 2 Ladder 12, 3 SEM 12, 4 SEM band-pass.

        // ---------------- SYNTHWAVE
        { "Synthwave", "Synthwave Lead Soft", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.06f },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 60 }, { "o2tune", -0.06f },
            { "cutoff", 1600 }, { "reso", 18 }, { "envamt", 22 }, { "keytrack", 70 },
            { "fa", 0.005f }, { "fd", 0.5f }, { "fs", 0.5f }, { "fr", 0.4f },
            { "aa", 0.015f }, { "ad", 0.6f }, { "as", 0.9f }, { "ar", 0.45f },
            { "lfopitch", 10 }, { "lforate", 5.2f }, { "lfodelay", 0.45f }, { "wheel", 0 },
            { "mixdrive", 30 }, { "chorus", 4 }, { "chorusmix", 45 }, { "hpf", 100 },
            { "echodiv", 4 }, { "echofb", 35 }, { "echotone", 40 }, { "echomix", 22 },
            { "verbtype", 2 }, { "verbdecay", 3.2f }, { "verbmix", 28 }, { "volume", -4.9f } } },

        { "Synthwave", "Retro Drive Bass Pulse", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 55 }, { "o2tune", 0.0f },
            { "cutoff", 380 }, { "reso", 30 }, { "envamt", 40 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.16f }, { "fs", 0.1f }, { "fr", 0.08f },
            { "aa", 0.001f }, { "ad", 0.2f }, { "as", 0.85f }, { "ar", 0.05f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 1 }, { "arprate", 3 }, { "arpgate", 55 },
            { "mixdrive", 45 }, { "oscphase", 3 }, { "volume", -1.6f } } },

        { "Synthwave", "Neon Sunset Pad", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 3 }, { "unidetune", 30 }, { "uniblend", 60 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 45 }, { "o2tune", 0.05f },
            { "cutoff", 900 }, { "reso", 15 }, { "envamt", 20 }, { "keytrack", 40 },
            { "fa", 1.2f }, { "fd", 2.0f }, { "fs", 0.6f }, { "fr", 2.5f },
            { "aa", 0.8f }, { "ad", 1.5f }, { "as", 0.9f }, { "ar", 2.8f },
            { "lfofilter", 8 }, { "lforate", 0.25f }, { "wheel", 0 },
            { "analog", 50 }, { "width", 90 }, { "chorus", 5 }, { "chorusmix", 60 }, { "hpf", 140 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 40 }, { "volume", -9.3f } } },

        { "Synthwave", "Chrome Arp 16th", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 40 },
            { "cutoff", 800 }, { "reso", 40 }, { "envamt", 45 }, { "keytrack", 70 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.05f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.25f }, { "as", 0.2f }, { "ar", 0.15f },
            { "arp", 1 }, { "arpmode", 2 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 45 },
            { "chorus", 4 }, { "chorusmix", 40 },
            { "echodiv", 3 }, { "echofb", 35 }, { "echotone", 45 }, { "echomix", 25 },
            { "verbtype", 0 }, { "verbdecay", 1.8f }, { "verbmix", 20 }, { "volume", -0.6f } } },

        { "Synthwave", "Night Drive Brass", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 95 }, { "o2tune", 0.1f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 35 },
            { "cutoff", 450 }, { "reso", 12 }, { "envamt", 50 }, { "keytrack", 55 }, { "velfilter", 45 },
            { "fa", 0.09f }, { "fd", 0.7f }, { "fs", 0.45f }, { "fr", 0.35f },
            { "aa", 0.02f }, { "ad", 0.6f }, { "as", 0.85f }, { "ar", 0.35f },
            { "lfopitch", 6 }, { "lforate", 5.0f }, { "lfodelay", 0.6f }, { "wheel", 0 },
            { "mixdrive", 40 }, { "analog", 45 }, { "chorus", 4 }, { "chorusmix", 35 },
            { "verbtype", 2 }, { "verbdecay", 2.5f }, { "verbmix", 28 }, { "volume", -10.0f } } },

        { "Synthwave", "Synthwave Sync Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.04f },
            { "o1wave", 2 }, { "o1level", 0 }, { "o2wave", 2 }, { "o2level", 100 }, { "o2tune", 7.0f }, { "sync", 1 },
            { "o3wave", 3 }, { "o3range", 2 }, { "o3level", 40 },
            { "m1src", 5 }, { "m1dst", 3 }, { "m1amt", 40 }, { "m2src", 7 }, { "m2dst", 3 }, { "m2amt", 20 },
            { "ma", 0.001f }, { "md", 0.35f }, { "ms", 0.0f }, { "mr", 0.3f },
            { "cutoff", 3500 }, { "reso", 10 }, { "envamt", 10 }, { "keytrack", 60 },
            { "aa", 0.005f }, { "as", 0.95f }, { "ar", 0.3f },
            { "mixdrive", 35 }, { "chorus", 1 }, { "chorusmix", 30 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echomix", 20 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 22 }, { "volume", -6.4f } } },

        { "Synthwave", "Sunrise Strings", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 55 }, { "o2tune", 0.07f },
            { "o3wave", 4 }, { "o3level", 50 }, { "o3tune", -0.05f },
            { "cutoff", 2600 }, { "reso", 8 }, { "envamt", 10 }, { "keytrack", 50 },
            { "fa", 0.6f }, { "fd", 1.0f }, { "fs", 0.8f }, { "fr", 1.4f },
            { "aa", 0.45f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.6f },
            { "lfopw", 40 }, { "lforate", 0.5f }, { "wheel", 0 },
            { "analog", 45 }, { "width", 100 }, { "chorus", 6 }, { "chorusmix", 55 }, { "hpf", 260 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 36 }, { "volume", -6.3f } } },

        { "Synthwave", "Midnight Highway Bass", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.03f },
            { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 90 }, { "o2tune", -0.1f },
            { "o3wave", 3 }, { "o3range", 1 }, { "o3level", 40 },
            { "cutoff", 300 }, { "reso", 25 }, { "envamt", 35 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.3f }, { "fs", 0.15f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.1f },
            { "mixdrive", 50 }, { "dist", 1 }, { "distdrive", 20 }, { "disttone", 40 }, { "distlevel", 50 }, { "volume", -5.1f } } },

        // ---------------- 80s SYNTH-POP
        { "80s Synth-Pop", "Synth-Pop Bell Keys", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1wave", 0 }, { "o1range", 5 }, { "o1level", 0 }, { "o2wave", 0 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "o3wave", 0 }, { "o3range", 2 }, { "o3level", 30 },
            { "fm", 8 }, { "m1src", 5 }, { "m1dst", 21 }, { "m1amt", 40 }, { "m2src", 6 }, { "m2dst", 21 }, { "m2amt", 25 },
            { "ma", 0.001f }, { "md", 0.6f }, { "ms", 0.1f }, { "mr", 0.6f },
            { "cutoff", 6000 }, { "reso", 0 }, { "envamt", 0 }, { "keytrack", 30 },
            { "aa", 0.001f }, { "ad", 1.8f }, { "as", 0.0f }, { "ar", 0.8f }, { "velamp", 60 },
            { "chorus", 4 }, { "chorusmix", 40 },
            { "verbtype", 0 }, { "verbdecay", 2.2f }, { "verbmix", 25 }, { "volume", -7.8f } } },

        { "80s Synth-Pop", "Poly Stab 84", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 60 }, { "o2tune", 0.05f },
            { "cutoff", 700 }, { "reso", 25 }, { "envamt", 45 }, { "velfilter", 40 },
            { "fa", 0.001f }, { "fd", 0.25f }, { "fs", 0.2f }, { "fr", 0.2f },
            { "aa", 0.001f }, { "ad", 0.35f }, { "as", 0.3f }, { "ar", 0.22f },
            { "chorus", 4 }, { "chorusmix", 45 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 22 }, { "volume", -3.1f } } },

        { "80s Synth-Pop", "Synth-Pop Octave Bass", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 50 },
            { "cutoff", 500 }, { "reso", 30 }, { "envamt", 35 },
            { "fa", 0.001f }, { "fd", 0.14f }, { "fs", 0.1f }, { "fr", 0.08f },
            { "aa", 0.001f }, { "ad", 0.2f }, { "as", 0.8f }, { "ar", 0.05f },
            { "mixdrive", 30 }, { "volume", -4.6f } } },

        { "80s Synth-Pop", "New Wave Lead", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 45 }, { "o2tune", 0.08f },
            { "cutoff", 2200 }, { "reso", 15 }, { "envamt", 15 }, { "keytrack", 70 },
            { "aa", 0.01f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.3f },
            { "lfopitch", 8 }, { "lforate", 5.6f }, { "lfodelay", 0.35f }, { "wheel", 0 },
            { "chorus", 4 }, { "chorusmix", 50 },
            { "echodiv", 4 }, { "echofb", 30 }, { "echomix", 20 }, { "volume", -8.3f } } },

        { "80s Synth-Pop", "Ensemble Strings 80s", {
            { "mode", 0 }, { "polyphony", 12 }, { "filtertype", 3 }, { "prehpf", 150 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 50 }, { "o2tune", 0.06f },
            { "cutoff", 3000 }, { "reso", 5 }, { "envamt", 0 }, { "keytrack", 50 },
            { "aa", 0.35f }, { "ad", 1.0f }, { "as", 1.0f }, { "ar", 1.2f },
            { "chorus", 6 }, { "chorusmix", 70 }, { "hpf", 300 },
            { "verbtype", 2 }, { "verbdecay", 3.5f }, { "verbmix", 30 }, { "volume", -7.5f } } },

        { "80s Synth-Pop", "Gated Pad 80s", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.1f },
            { "cutoff", 1200 }, { "reso", 10 }, { "envamt", 0 },
            { "aa", 0.01f }, { "as", 1.0f }, { "ar", 0.3f },
            { "lfo2wave", 1 }, { "lfo2sync", 1 }, { "lfo2div", 6 }, { "m1src", 2 }, { "m1dst", 14 }, { "m1amt", 100 },
            { "chorus", 5 }, { "chorusmix", 50 },
            { "verbtype", 0 }, { "verbdecay", 2.5f }, { "verbmix", 30 }, { "volume", -13.8f } } },

        // ---------------- MODERN POP
        { "Modern Pop", "Pop Pluck Clean", {
            { "mode", 0 }, { "unicount", 3 }, { "unidetune", 20 }, { "width", 70 }, { "prehpf", 150 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 35 }, { "o2tune", 0.0f },
            { "cutoff", 900 }, { "reso", 15 }, { "envamt", 50 }, { "keytrack", 80 }, { "velfilter", 40 },
            { "fa", 0.001f }, { "fd", 0.22f }, { "fs", 0.0f }, { "fr", 0.25f },
            { "aa", 0.001f }, { "ad", 0.5f }, { "as", 0.2f }, { "ar", 0.35f },
            { "echodiv", 3 }, { "echofb", 30 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 1.6f }, { "verbmix", 22 }, { "volume", -3.4f } } },

        { "Modern Pop", "Pop Supersaw Chords", {
            { "mode", 0 }, { "polyphony", 10 }, { "unicount", 7 }, { "unidetune", 45 }, { "uniblend", 70 }, { "width", 100 }, { "prehpf", 200 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 30 }, { "o2tune", 0.0f },
            { "cutoff", 4000 }, { "reso", 5 }, { "envamt", 8 },
            { "aa", 0.005f }, { "ad", 0.8f }, { "as", 0.85f }, { "ar", 0.4f },
            { "verbtype", 2 }, { "verbdecay", 2.5f }, { "verbmix", 25 }, { "volume", -10.8f } } },

        { "Modern Pop", "Pop Sub Bass", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.02f }, { "oscphase", 3 },
            { "o1wave", 0 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 12 }, { "o2tune", 0.0f },
            { "cutoff", 600 }, { "reso", 0 }, { "envamt", 10 }, { "keytrack", 50 },
            { "aa", 0.002f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.08f },
            { "mixdrive", 25 }, { "volume", -2.4f } } },

        { "Modern Pop", "Pop Lead Bright", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.03f }, { "unicount", 3 }, { "unidetune", 18 }, { "prehpf", 180 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 30 }, { "o2tune", 0.0f },
            { "cutoff", 4200 }, { "reso", 12 }, { "envamt", 10 },
            { "aa", 0.005f }, { "ad", 0.5f }, { "as", 0.95f }, { "ar", 0.25f },
            { "lfopitch", 6 }, { "lforate", 5.4f }, { "lfodelay", 0.3f }, { "wheel", 0 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echomix", 18 },
            { "verbtype", 0 }, { "verbdecay", 1.8f }, { "verbmix", 20 }, { "volume", -7.4f } } },

        { "Modern Pop", "Airy Pop Pad", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 3 }, { "unidetune", 25 }, { "width", 100 }, { "prehpf", 250 },
            { "o1wave", 2 }, { "o1level", 70 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 60 }, { "o2tune", 0.0f },
            { "noise", 18 }, { "noisecolor", 1 },
            { "cutoff", 2600 }, { "reso", 10 }, { "envamt", 0 },
            { "aa", 0.9f }, { "ad", 2.0f }, { "as", 0.85f }, { "ar", 2.5f },
            { "lfo2wave", 5 }, { "lfo2rate", 0.2f }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 10 },
            { "chorus", 5 }, { "chorusmix", 40 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 40 }, { "volume", -5.3f } } },

        { "Modern Pop", "Pop Arp Glass", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 5 }, { "o2level", 25 }, { "o2tune", 0.0f },
            { "cutoff", 5000 }, { "reso", 10 }, { "envamt", 20 }, { "keytrack", 60 },
            { "fa", 0.001f }, { "fd", 0.25f }, { "fs", 0.0f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.0f }, { "ar", 0.3f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 40 },
            { "echodiv", 3 }, { "echofb", 40 }, { "echotone", 60 }, { "echomix", 28 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 26 }, { "volume", -3.2f } } },

        // ---------------- R&B / NEO-SOUL
        { "R&B", "Neo-Soul Keys", {
            { "mode", 0 }, { "polyphony", 12 }, { "velamp", 70 },
            { "o1wave", 0 }, { "o1level", 15 }, { "o2wave", 0 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "o3wave", 0 }, { "o3range", 2 }, { "o3level", 25 },
            { "fm", 12 }, { "m1src", 6 }, { "m1dst", 21 }, { "m1amt", 25 }, { "m2src", 5 }, { "m2dst", 21 }, { "m2amt", 20 },
            { "ma", 0.001f }, { "md", 0.5f }, { "ms", 0.0f }, { "mr", 0.5f },
            { "cutoff", 3500 }, { "reso", 0 }, { "envamt", 0 }, { "keytrack", 40 },
            { "aa", 0.002f }, { "ad", 2.2f }, { "as", 0.25f }, { "ar", 0.5f },
            { "lfoamp", 6 }, { "lforate", 4.5f }, { "wheel", 0 },
            { "chorus", 4 }, { "chorusmix", 35 },
            { "verbtype", 1 }, { "verbdecay", 1.4f }, { "verbmix", 22 }, { "volume", -7.7f } } },

        { "R&B", "Silk Pad Dark", {
            { "mode", 0 }, { "polyphony", 12 }, { "prehpf", 140 },
            { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 4 }, { "o2level", 70 }, { "o2tune", 0.1f },
            { "cutoff", 600 }, { "reso", 14 }, { "envamt", 15 }, { "keytrack", 40 },
            { "fa", 1.0f }, { "fd", 2.0f }, { "fs", 0.6f }, { "fr", 2.5f },
            { "aa", 1.0f }, { "ad", 2.0f }, { "as", 0.9f }, { "ar", 2.6f },
            { "lfopw", 30 }, { "lforate", 0.35f }, { "wheel", 0 },
            { "analog", 55 }, { "width", 90 }, { "chorus", 5 }, { "chorusmix", 55 },
            { "verbtype", 2 }, { "verbdecay", 4.5f }, { "verbmix", 38 }, { "volume", -5.4f } } },

        { "R&B", "R&B Bass Round", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.05f },
            { "o1wave", 0 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 25 }, { "o2tune", 0.0f },
            { "cutoff", 450 }, { "reso", 10 }, { "envamt", 15 },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 0.8f }, { "ar", 0.12f },
            { "mixdrive", 30 }, { "volume", -0.3f } } },

        { "R&B", "Velvet Whistle Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.1f },
            { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 }, { "o2level", 0 }, { "noise", 6 },
            { "cutoff", 3000 }, { "reso", 70 }, { "envamt", 5 }, { "keytrack", 100 },
            { "aa", 0.05f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.4f },
            { "lfopitch", 14 }, { "lforate", 5.4f }, { "lfodelay", 0.5f }, { "wheel", 0 },
            { "chorus", 4 }, { "chorusmix", 30 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 30 }, { "volume", -4.4f } } },

        { "R&B", "Soft Tine Keys", {
            { "mode", 0 }, { "polyphony", 12 }, { "velamp", 75 },
            { "o1wave", 0 }, { "o1level", 0 }, { "o2wave", 0 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "o3wave", 0 }, { "o3range", 4 }, { "o3level", 15 }, { "o3tune", 0.07f },
            { "fm", 18 }, { "m1src", 5 }, { "m1dst", 21 }, { "m1amt", 30 }, { "m2src", 6 }, { "m2dst", 21 }, { "m2amt", 20 },
            { "ma", 0.001f }, { "md", 0.25f }, { "ms", 0.0f }, { "mr", 0.3f },
            { "cutoff", 5000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.001f }, { "ad", 2.5f }, { "as", 0.15f }, { "ar", 0.6f },
            { "lfoamp", 8 }, { "lforate", 5.0f }, { "wheel", 0 },
            { "chorus", 4 }, { "chorusmix", 30 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 20 }, { "volume", -7.6f } } },

        { "R&B", "Late Night Pluck", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2level", 50 }, { "o2tune", 0.0f },
            { "cutoff", 500 }, { "reso", 22 }, { "envamt", 40 }, { "velfilter", 45 },
            { "fa", 0.001f }, { "fd", 0.35f }, { "fs", 0.0f }, { "fr", 0.4f },
            { "aa", 0.001f }, { "ad", 0.9f }, { "as", 0.0f }, { "ar", 0.5f },
            { "analog", 40 }, { "chorus", 5 }, { "chorusmix", 40 },
            { "echodiv", 5 }, { "echofb", 35 }, { "echotone", 35 }, { "echomix", 25 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 30 }, { "volume", -2.3f } } },

        // ---------------- TRAP / DRILL
        { "Trap", "Trap Bell", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1wave", 0 }, { "o1range", 4 }, { "o1tune", 5.0f }, { "o1level", 0 }, { "o2wave", 0 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "o3wave", 0 }, { "o3range", 5 }, { "o3level", 15 },
            { "fm", 25 }, { "m1src", 5 }, { "m1dst", 21 }, { "m1amt", 25 },
            { "ma", 0.001f }, { "md", 0.8f }, { "ms", 0.0f }, { "mr", 0.8f },
            { "cutoff", 8000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.001f }, { "ad", 1.6f }, { "as", 0.0f }, { "ar", 1.2f },
            { "echodiv", 2 }, { "echofb", 30 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 2.5f }, { "verbmix", 30 }, { "volume", -9.0f } } },

        { "Trap", "Dark Trap Pluck", {
            { "mode", 0 }, { "prehpf", 120 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "cutoff", 400 }, { "reso", 30 }, { "envamt", 45 },
            { "fa", 0.001f }, { "fd", 0.25f }, { "fs", 0.0f }, { "fr", 0.3f },
            { "aa", 0.001f }, { "ad", 0.6f }, { "as", 0.25f }, { "ar", 0.4f },
            { "analog", 30 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 30 }, { "echomix", 20 },
            { "verbtype", 2 }, { "verbdecay", 2.5f }, { "verbmix", 25 }, { "volume", -1.8f } } },

        { "Trap", "Drill Glide Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.08f }, { "unicount", 4 }, { "unidetune", 35 }, { "width", 90 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 60 }, { "o2tune", 0.0f },
            { "m1src", 5 }, { "m1dst", 1 }, { "m1amt", 6 }, { "ma", 0.001f }, { "md", 0.06f }, { "ms", 0.0f }, { "mr", 0.1f },
            { "cutoff", 3000 }, { "reso", 10 }, { "envamt", 0 },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.3f },
            { "echodiv", 4 }, { "echofb", 25 }, { "echomix", 15 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 35 }, { "volume", -7.6f } } },

        { "Trap", "Trap Lead Saw Octave", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.04f }, { "unicount", 5 }, { "unidetune", 40 }, { "prehpf", 200 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 70 }, { "o2tune", 0.0f },
            { "cutoff", 5000 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 0.003f }, { "as", 1.0f }, { "ar", 0.2f },
            { "dist", 1 }, { "distdrive", 15 }, { "disttone", 60 }, { "distlevel", 45 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 28 }, { "volume", -11.2f } } },

        { "Trap", "Haunted Choir Pad", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 3 }, { "unidetune", 30 }, { "width", 100 }, { "filtertype", 4 },
            { "o1wave", 2 }, { "o1level", 70 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 50 }, { "o2tune", 0.0f },
            { "cutoff", 900 }, { "reso", 35 }, { "envamt", 0 }, { "keytrack", 50 },
            { "lfo2wave", 5 }, { "lfo2rate", 0.3f }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 15 },
            { "lfopitch", 6 }, { "lforate", 4.8f }, { "wheel", 0 },
            { "aa", 1.2f }, { "ad", 2.0f }, { "as", 0.9f }, { "ar", 2.5f },
            { "analog", 60 }, { "chorus", 5 }, { "chorusmix", 50 },
            { "verbtype", 2 }, { "verbdecay", 6.0f }, { "verbmix", 45 }, { "volume", -3.0f } } },

        { "Trap", "Drill Dark Keys", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 20 }, { "o2tune", 0.0f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 20 },
            { "cutoff", 1400 }, { "reso", 10 }, { "envamt", 20 }, { "velfilter", 40 },
            { "aa", 0.002f }, { "ad", 1.2f }, { "as", 0.2f }, { "ar", 0.5f },
            { "lfopitch", 3 }, { "lforate", 0.7f }, { "wheel", 0 },
            { "chorus", 4 }, { "chorusmix", 35 },
            { "echodiv", 5 }, { "echofb", 30 }, { "echomix", 18 },
            { "verbtype", 2 }, { "verbdecay", 3.5f }, { "verbmix", 35 }, { "volume", -7.2f } } },

        { "Trap", "Trap Sub Glide", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.09f }, { "bend", 12 }, { "oscphase", 3 },
            { "o1wave", 0 }, { "o1range", 2 }, { "o1level", 100 }, { "o2level", 0 },
            { "cutoff", 1200 }, { "reso", 0 }, { "envamt", 0 }, { "keytrack", 50 },
            { "aa", 0.002f }, { "ad", 1.2f }, { "as", 0.6f }, { "ar", 0.3f },
            { "mixdrive", 45 }, { "volume", -6.3f } } },

        // ---------------- HIP-HOP
        { "Hip-Hop", "Boom Bap Keys", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 18 }, { "o2tune", 0.0f },
            { "cutoff", 2000 }, { "reso", 5 }, { "envamt", 15 },
            { "aa", 0.001f }, { "ad", 1.4f }, { "as", 0.2f }, { "ar", 0.4f },
            { "mixdrive", 40 }, { "analog", 40 }, { "chorus", 1 }, { "chorusmix", 25 },
            { "verbtype", 1 }, { "verbdecay", 1.0f }, { "verbmix", 20 }, { "volume", -7.7f } } },

        { "Hip-Hop", "Hip-Hop Whine Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.15f },
            { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 }, { "o2level", 0 },
            { "cutoff", 2500 }, { "reso", 10 }, { "envamt", 0 }, { "keytrack", 60 },
            { "aa", 0.02f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.35f },
            { "lfopitch", 12 }, { "lforate", 5.5f }, { "lfodelay", 0.4f }, { "wheel", 0 },
            { "echodiv", 4 }, { "echofb", 35 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 25 }, { "volume", -7.7f } } },

        { "Hip-Hop", "Dusty Strings", {
            { "mode", 0 }, { "polyphony", 12 }, { "filtertype", 3 }, { "prehpf", 200 },
            { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 40 }, { "o2tune", 0.08f },
            { "cutoff", 1500 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 0.5f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.2f },
            { "lfo2wave", 5 }, { "lfo2rate", 1.5f }, { "m1src", 2 }, { "m1dst", 1 }, { "m1amt", 0.4f },
            { "analog", 60 }, { "chorus", 4 }, { "chorusmix", 50 }, { "chorushiss", 30 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 30 }, { "volume", -7.7f } } },

        { "Hip-Hop", "Hip-Hop Organ", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 70 }, { "o2tune", 0.0f },
            { "o3wave", 0 }, { "o3range", 5 }, { "o3level", 40 }, { "o4wave", 0 }, { "o4range", 2 }, { "o4level", 60 },
            { "cutoff", 6000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.004f }, { "ad", 0.1f }, { "as", 1.0f }, { "ar", 0.06f },
            { "lfoamp", 10 }, { "lforate", 6.2f }, { "wheel", 0 },
            { "mixdrive", 30 }, { "chorus", 6 }, { "chorusmix", 55 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 18 }, { "volume", -11.3f } } },

        { "Hip-Hop", "Soul Stab", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 70 }, { "o2tune", 0.07f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 30 },
            { "cutoff", 900 }, { "reso", 15 }, { "envamt", 40 }, { "velfilter", 50 },
            { "fa", 0.01f }, { "fd", 0.3f }, { "fs", 0.25f }, { "fr", 0.25f },
            { "aa", 0.005f }, { "ad", 0.4f }, { "as", 0.4f }, { "ar", 0.25f },
            { "chorus", 1 }, { "chorusmix", 30 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 22 }, { "volume", -4.6f } } },

        // ---------------- EDM / FUTURE BASS / HOUSE
        { "EDM", "Supersaw Lead Big", {
            { "mode", 0 }, { "unicount", 8 }, { "unidetune", 60 }, { "uniblend", 80 }, { "width", 100 }, { "prehpf", 250 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 35 }, { "o2tune", 0.0f },
            { "cutoff", 7000 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.35f },
            { "echodiv", 3 }, { "echofb", 30 }, { "echomix", 18 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 30 }, { "volume", -8.0f } } },

        { "EDM", "Future Bass Chords", {
            { "mode", 0 }, { "unicount", 6 }, { "unidetune", 45 }, { "width", 100 }, { "prehpf", 220 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 30 }, { "o2tune", 0.0f },
            { "cutoff", 1500 }, { "reso", 15 }, { "envamt", 25 },
            { "aa", 0.02f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.3f },
            { "lfo2wave", 6 }, { "lfo2sync", 1 }, { "lfo2div", 4 },
            { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 20 }, { "m2src", 2 }, { "m2dst", 14 }, { "m2amt", 35 },
            { "verbtype", 2 }, { "verbdecay", 2.5f }, { "verbmix", 25 }, { "volume", -10.2f } } },

        { "EDM", "Deep House Stab", {
            { "mode", 0 }, { "filtertype", 3 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 70 }, { "o2tune", -0.05f },
            { "cutoff", 700 }, { "reso", 25 }, { "envamt", 40 },
            { "fa", 0.001f }, { "fd", 0.22f }, { "fs", 0.1f }, { "fr", 0.2f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.2f }, { "ar", 0.25f },
            { "chorus", 5 }, { "chorusmix", 35 },
            { "echodiv", 3 }, { "echofb", 35 }, { "echomix", 22 },
            { "verbtype", 1 }, { "verbdecay", 1.5f }, { "verbmix", 22 }, { "volume", -4.8f } } },

        { "EDM", "Big Room Pluck", {
            { "mode", 0 }, { "unicount", 5 }, { "unidetune", 50 }, { "width", 90 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "cutoff", 600 }, { "reso", 20 }, { "envamt", 55 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.0f }, { "fr", 0.2f },
            { "aa", 0.001f }, { "ad", 0.35f }, { "as", 0.0f }, { "ar", 0.25f },
            { "dist", 1 }, { "distdrive", 25 }, { "disttone", 60 }, { "distlevel", 45 },
            { "verbtype", 2 }, { "verbdecay", 2.0f }, { "verbmix", 22 }, { "volume", -7.6f } } },

        { "EDM", "Trance Pad Super", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 7 }, { "unidetune", 40 }, { "width", 100 }, { "prehpf", 200 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2level", 0 },
            { "cutoff", 2500 }, { "reso", 10 }, { "envamt", 0 },
            { "aa", 0.8f }, { "ad", 1.0f }, { "as", 1.0f }, { "ar", 2.0f },
            { "chorus", 5 }, { "chorusmix", 35 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 40 }, { "volume", -9.0f } } },

        { "EDM", "Progressive Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "cutoff", 700 }, { "reso", 45 }, { "envamt", 40 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.05f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.2f }, { "as", 0.1f }, { "ar", 0.15f },
            { "arp", 1 }, { "arpmode", 2 }, { "arpoct", 3 }, { "arprate", 3 }, { "arpgate", 45 },
            { "m1src", 13 }, { "m1dst", 11 }, { "m1amt", 40 },
            { "echodiv", 3 }, { "echofb", 40 }, { "echomix", 25 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 20 }, { "volume", -0.1f } } },

        { "EDM", "House Bass Pluck", {
            { "mode", 1 }, { "oscphase", 3 },
            { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 50 }, { "o2tune", 0.0f },
            { "cutoff", 260 }, { "reso", 35 }, { "envamt", 50 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.1f }, { "fr", 0.08f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.6f }, { "ar", 0.08f },
            { "mixdrive", 40 }, { "volume", 1.3f } } },

        { "EDM", "Festival Saw Stack", {
            { "mode", 0 }, { "unicount", 8 }, { "unidetune", 70 }, { "uniblend", 90 }, { "width", 100 }, { "prehpf", 150 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "o3wave", 2 }, { "o3range", 4 }, { "o3level", 25 },
            { "cutoff", 9000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.3f },
            { "mixdrive", 40 }, { "dist", 1 }, { "distdrive", 20 }, { "disttone", 70 }, { "distlevel", 45 },
            { "verbtype", 2 }, { "verbdecay", 2.5f }, { "verbmix", 22 }, { "volume", -15.9f } } },

        // ---------------- TECHNO / ACID
        { "Techno", "Acid Line Squelch", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.05f },
            { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2level", 0 },
            { "cutoff", 380 }, { "reso", 78 }, { "envamt", 55 }, { "keytrack", 30 }, { "velfilter", 60 },
            { "fa", 0.001f }, { "fd", 0.22f }, { "fs", 0.0f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.8f }, { "ar", 0.05f },
            { "mixdrive", 55 }, { "dist", 1 }, { "distdrive", 30 }, { "disttone", 50 }, { "distlevel", 45 },
            { "echodiv", 3 }, { "echofb", 35 }, { "echomix", 18 }, { "volume", -12.5f } } },

        { "Techno", "Acid Square Bite", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.04f }, { "filtertype", 1 },
            { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 }, { "o2level", 0 },
            { "cutoff", 500 }, { "reso", 72 }, { "envamt", 50 }, { "keytrack", 30 }, { "velfilter", 55 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.05f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.85f }, { "ar", 0.05f },
            { "mixdrive", 50 }, { "volume", -5.1f } } },

        { "Techno", "Dark Techno Stab", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 45 }, { "o2tune", 0.0f },
            { "cutoff", 500 }, { "reso", 30 }, { "envamt", 45 },
            { "fa", 0.001f }, { "fd", 0.2f }, { "fs", 0.0f }, { "fr", 0.25f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.0f }, { "ar", 0.3f },
            { "dist", 1 }, { "distdrive", 35 }, { "disttone", 40 }, { "distlevel", 40 },
            { "echodiv", 3 }, { "echofb", 45 }, { "echotone", 30 }, { "echomix", 28 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 30 }, { "volume", -7.7f } } },

        { "Techno", "Hypnotic Echo Pluck", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 25 }, { "o2tune", 0.0f },
            { "cutoff", 1200 }, { "reso", 25 }, { "envamt", 35 },
            { "fa", 0.001f }, { "fd", 0.2f }, { "fs", 0.0f },
            { "aa", 0.001f }, { "ad", 0.25f }, { "as", 0.0f }, { "ar", 0.2f },
            { "lfo2wave", 0 }, { "lfo2rate", 0.13f }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 15 },
            { "echodiv", 3 }, { "echofb", 55 }, { "echotone", 40 }, { "echomix", 35 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 20 }, { "volume", -1.1f } } },

        { "Techno", "Techno Rumble Bass", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 1 }, { "o1level", 100 }, { "o2level", 0 }, { "noise", 15 },
            { "cutoff", 180 }, { "reso", 20 }, { "envamt", 20 },
            { "aa", 0.005f }, { "ad", 1.2f }, { "as", 0.6f }, { "ar", 0.4f },
            { "mixdrive", 60 }, { "dist", 1 }, { "distdrive", 25 }, { "disttone", 20 }, { "distlevel", 45 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 30 }, { "volume", 1.1f } } },

        { "Techno", "Industrial Sync", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 0 }, { "o2wave", 2 }, { "o2level", 100 }, { "o2tune", 0.0f }, { "sync", 1 },
            { "lfowave", 4 }, { "lfosync", 1 }, { "lfodiv", 6 }, { "m1src", 1 }, { "m1dst", 3 }, { "m1amt", 25 },
            { "cutoff", 3000 }, { "reso", 20 }, { "envamt", 0 },
            { "aa", 0.002f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.2f },
            { "dist", 1 }, { "distdrive", 45 }, { "disttone", 55 }, { "distlevel", 40 },
            { "echodiv", 2 }, { "echofb", 30 }, { "echomix", 15 }, { "volume", -16.0f } } },

        // ---------------- CINEMATIC
        { "Cinematic", "Cinematic Braam", {
            { "mode", 0 }, { "unicount", 5 }, { "unidetune", 40 }, { "width", 100 },
            { "o1wave", 2 }, { "o1range", 1 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 100 }, { "o2tune", 0.1f },
            { "o3wave", 3 }, { "o3range", 3 }, { "o3level", 40 },
            { "cutoff", 200 }, { "reso", 20 }, { "envamt", 55 },
            { "fa", 0.8f }, { "fd", 2.5f }, { "fs", 0.3f }, { "fr", 1.5f },
            { "aa", 0.15f }, { "ad", 3.0f }, { "as", 0.8f }, { "ar", 2.0f },
            { "mixdrive", 70 }, { "dist", 1 }, { "distdrive", 30 }, { "disttone", 35 }, { "distlevel", 45 },
            { "verbtype", 2 }, { "verbdecay", 6.0f }, { "verbmix", 40 }, { "volume", -14.1f } } },

        { "Cinematic", "Epic Strings Wide", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 4 }, { "unidetune", 30 }, { "width", 100 }, { "prehpf", 180 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "cutoff", 2200 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 0.6f }, { "ad", 1.0f }, { "as", 0.95f }, { "ar", 2.0f },
            { "m1src", 7 }, { "m1dst", 11 }, { "m1amt", 30 },
            { "lfopitch", 5 }, { "lforate", 5.2f }, { "lfodelay", 0.8f }, { "wheel", 0 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 38 }, { "volume", -9.8f } } },

        { "Cinematic", "Rising Tension", {
            { "mode", 0 }, { "unicount", 3 }, { "unidetune", 35 }, { "width", 100 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 80 }, { "o2tune", 0.2f },
            { "noise", 60 },
            { "cutoff", 300 }, { "reso", 30 }, { "envamt", 0 },
            { "m1src", 5 }, { "m1dst", 11 }, { "m1amt", 60 }, { "m2src", 5 }, { "m2dst", 1 }, { "m2amt", 25 },
            { "ma", 6.0f }, { "md", 0.1f }, { "ms", 1.0f }, { "mr", 1.0f },
            { "aa", 2.0f }, { "as", 1.0f }, { "ar", 1.5f },
            { "echodiv", 4 }, { "echofb", 50 }, { "echomix", 25 },
            { "verbtype", 2 }, { "verbdecay", 6.0f }, { "verbmix", 45 }, { "volume", -7.3f } } },

        { "Cinematic", "Low Drone", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1wave", 2 }, { "o1range", 1 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 70 }, { "o2tune", 0.07f },
            { "noise", 10 }, { "noisecolor", 1 },
            { "cutoff", 400 }, { "reso", 30 }, { "envamt", 0 },
            { "lfo2wave", 5 }, { "lfo2rate", 0.08f }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 25 },
            { "lfofilter", 10 }, { "lforate", 0.05f }, { "wheel", 0 },
            { "aa", 3.0f }, { "as", 1.0f }, { "ar", 5.0f },
            { "analog", 70 },
            { "verbtype", 2 }, { "verbdecay", 8.0f }, { "verbmix", 45 }, { "volume", -4.2f } } },

        { "Cinematic", "Tension Pulse", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 70 }, { "o2tune", 0.0f },
            { "cutoff", 900 }, { "reso", 30 }, { "envamt", 0 },
            { "lfo2wave", 1 }, { "lfo2sync", 1 }, { "lfo2div", 6 }, { "m1src", 2 }, { "m1dst", 14 }, { "m1amt", 100 },
            { "lforate", 0.1f }, { "m2src", 1 }, { "m2dst", 11 }, { "m2amt", 25 },
            { "aa", 0.01f }, { "as", 1.0f }, { "ar", 1.0f },
            { "echodiv", 3 }, { "echofb", 35 }, { "echomix", 20 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 35 }, { "volume", -16.1f } } },

        { "Cinematic", "Dark Choir Pad", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 3 }, { "unidetune", 30 }, { "width", 100 },
            { "filtertype", 3 }, { "filtermorph", 35 },
            { "o1wave", 2 }, { "o1level", 70 }, { "o2wave", 5 }, { "o2range", 4 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "cutoff", 800 }, { "reso", 40 }, { "envamt", 0 },
            { "lfo2wave", 0 }, { "lfo2rate", 0.2f }, { "m1src", 2 }, { "m1dst", 13 }, { "m1amt", 20 },
            { "aa", 1.5f }, { "ad", 2.0f }, { "as", 0.9f }, { "ar", 3.0f },
            { "verbtype", 2 }, { "verbdecay", 7.0f }, { "verbmix", 45 }, { "volume", -8.9f } } },

        { "Cinematic", "Impact Downer", {
            { "mode", 1 },
            { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 80 }, { "o2tune", 0.0f },
            { "noise", 30 },
            { "m1src", 5 }, { "m1dst", 1 }, { "m1amt", -60 }, { "ma", 1.5f }, { "md", 0.1f }, { "ms", 1.0f }, { "mr", 1.0f },
            { "cutoff", 2000 }, { "reso", 15 }, { "envamt", -20 },
            { "fa", 0.001f }, { "fd", 1.5f }, { "fs", 0.0f },
            { "aa", 0.001f }, { "ad", 2.0f }, { "as", 0.0f }, { "ar", 1.0f },
            { "dist", 1 }, { "distdrive", 40 }, { "disttone", 40 }, { "distlevel", 45 },
            { "verbtype", 2 }, { "verbdecay", 6.0f }, { "verbmix", 40 }, { "volume", -13.7f } } },

        // ---------------- AMBIENT
        { "Ambient", "Glass Atmosphere", {
            { "mode", 0 }, { "polyphony", 16 },
            { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 5 }, { "o2level", 40 }, { "o2tune", 0.05f },
            { "cutoff", 6000 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 1.2f }, { "ad", 3.0f }, { "as", 0.8f }, { "ar", 4.0f },
            { "lfo2wave", 5 }, { "lfo2rate", 0.15f }, { "m1src", 2 }, { "m1dst", 15 }, { "m1amt", 40 },
            { "chorus", 5 }, { "chorusmix", 40 },
            { "echodiv", 5 }, { "echofb", 50 }, { "echotone", 60 }, { "echomix", 30 },
            { "verbtype", 2 }, { "verbdecay", 8.0f }, { "verbmix", 50 }, { "volume", -11.9f } } },

        { "Ambient", "Slow Motion Pad", {
            { "mode", 0 }, { "polyphony", 16 }, { "unicount", 3 }, { "unidetune", 30 }, { "width", 100 }, { "filtertype", 3 },
            { "o1wave", 2 }, { "o1level", 80 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 50 }, { "o2tune", 0.07f },
            { "cutoff", 700 }, { "reso", 15 }, { "envamt", 0 },
            { "lfo2wave", 0 }, { "lfo2rate", 0.07f }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 30 },
            { "aa", 2.5f }, { "ad", 3.0f }, { "as", 0.9f }, { "ar", 5.0f },
            { "verbtype", 2 }, { "verbdecay", 8.0f }, { "verbmix", 50 }, { "volume", -10.1f } } },

        { "Ambient", "Drifting Bells", {
            { "mode", 0 }, { "polyphony", 16 },
            { "o1wave", 0 }, { "o1range", 5 }, { "o1tune", 3.0f }, { "o1level", 0 }, { "o2wave", 0 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "fm", 20 }, { "m1src", 5 }, { "m1dst", 21 }, { "m1amt", 20 },
            { "ma", 0.001f }, { "md", 1.5f }, { "ms", 0.0f }, { "mr", 1.5f },
            { "cutoff", 7000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.001f }, { "ad", 3.0f }, { "as", 0.0f }, { "ar", 3.0f },
            { "echodiv", 5 }, { "echofb", 55 }, { "echomix", 35 },
            { "verbtype", 2 }, { "verbdecay", 7.0f }, { "verbmix", 45 }, { "volume", -11.2f } } },

        { "Ambient", "Ocean Noise Pad", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1level", 0 }, { "o2level", 0 }, { "noise", 100 }, { "noisecolor", 1 },
            { "cutoff", 600 }, { "reso", 55 }, { "envamt", 0 }, { "keytrack", 100 },
            { "lfofilter", 40 }, { "lforate", 0.08f }, { "lfowave", 5 }, { "wheel", 0 },
            { "aa", 2.0f }, { "as", 1.0f }, { "ar", 4.0f },
            { "chorus", 6 }, { "chorusmix", 70 },
            { "verbtype", 2 }, { "verbdecay", 8.0f }, { "verbmix", 45 }, { "volume", -5.4f } } },

        { "Ambient", "Ambient Pulse Swell", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 25 }, { "o2tune", 0.0f },
            { "cutoff", 1500 }, { "reso", 10 }, { "envamt", 0 },
            { "lfo2wave", 6 }, { "lfo2sync", 1 }, { "lfo2div", 2 }, { "m1src", 2 }, { "m1dst", 14 }, { "m1amt", 60 },
            { "aa", 1.5f }, { "as", 1.0f }, { "ar", 3.0f },
            { "echodiv", 4 }, { "echofb", 45 }, { "echomix", 30 },
            { "verbtype", 2 }, { "verbdecay", 6.0f }, { "verbmix", 40 }, { "volume", -12.5f } } },

        // ---------------- LO-FI
        { "Lo-Fi", "Lo-Fi Keys Warm", {
            { "mode", 0 }, { "prehpf", 120 },
            { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 15 }, { "o2tune", 0.1f },
            { "cutoff", 1600 }, { "reso", 0 }, { "envamt", 10 },
            { "aa", 0.002f }, { "ad", 1.5f }, { "as", 0.3f }, { "ar", 0.4f },
            { "lfo2wave", 5 }, { "lfo2rate", 0.8f }, { "m1src", 2 }, { "m1dst", 1 }, { "m1amt", 0.25f },
            { "mixdrive", 35 }, { "analog", 70 }, { "chorus", 4 }, { "chorusmix", 40 }, { "chorushiss", 60 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 18 }, { "volume", -6.7f } } },

        { "Lo-Fi", "Lo-Fi Tape Pad", {
            { "mode", 0 }, { "polyphony", 12 }, { "filtertype", 3 },
            { "o1wave", 2 }, { "o1level", 80 }, { "o2wave", 2 }, { "o2level", 80 }, { "o2tune", 0.1f },
            { "cutoff", 900 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 0.7f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.5f },
            { "lfopitch", 8 }, { "lforate", 0.6f }, { "lfowave", 5 }, { "wheel", 0 },
            { "mixdrive", 40 }, { "chorus", 5 }, { "chorusmix", 55 }, { "chorushiss", 70 },
            { "verbtype", 2 }, { "verbdecay", 3.0f }, { "verbmix", 30 }, { "volume", -10.1f } } },

        { "Lo-Fi", "Lo-Fi Soft Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.06f },
            { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 10 }, { "o2tune", 0.0f },
            { "cutoff", 1800 }, { "reso", 10 }, { "envamt", 0 },
            { "aa", 0.02f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.3f },
            { "lfopitch", 8 }, { "lforate", 5.0f }, { "lfodelay", 0.3f }, { "wheel", 0 },
            { "chorus", 4 }, { "chorusmix", 35 }, { "chorushiss", 40 },
            { "echodiv", 4 }, { "echofb", 30 }, { "echotone", 20 }, { "echomix", 20 }, { "volume", -6.3f } } },

        { "Lo-Fi", "Lo-Fi Mellow Bass", {
            { "mode", 1 },
            { "o1wave", 0 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 15 }, { "o2tune", 0.0f },
            { "cutoff", 500 }, { "reso", 0 }, { "envamt", 10 },
            { "aa", 0.005f }, { "ad", 0.6f }, { "as", 0.5f }, { "ar", 0.15f },
            { "mixdrive", 30 }, { "volume", 0.5f } } },

        // ---------------- BASS
        { "Bass", "Rolling Detune Bass", {
            { "mode", 1 }, { "unicount", 3 }, { "unidetune", 40 }, { "width", 30 }, { "prehpf", 30 },
            { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 100 }, { "o2tune", 0.18f },
            { "cutoff", 800 }, { "reso", 15 }, { "envamt", 0 },
            { "lfo2wave", 0 }, { "lfo2rate", 0.3f }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 15 },
            { "aa", 0.005f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.15f },
            { "mixdrive", 50 }, { "dist", 1 }, { "distdrive", 20 }, { "disttone", 40 }, { "distlevel", 45 }, { "volume", -8.1f } } },

        { "Bass", "Wobble Bass", {
            { "mode", 1 },
            { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 70 }, { "o2tune", 0.0f },
            { "cutoff", 300 }, { "reso", 45 }, { "envamt", 0 },
            { "lfo2wave", 6 }, { "lfo2sync", 1 }, { "lfo2div", 4 }, { "m1src", 2 }, { "m1dst", 11 }, { "m1amt", 45 },
            { "m2src", 13 }, { "m2dst", 17 }, { "m2amt", 25 },
            { "aa", 0.005f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.1f },
            { "mixdrive", 55 }, { "dist", 1 }, { "distdrive", 30 }, { "disttone", 50 }, { "distlevel", 45 }, { "volume", -7.3f } } },

        { "Bass", "Sub Bass Pure", {
            { "mode", 1 }, { "oscphase", 3 },
            { "o1wave", 0 }, { "o1range", 2 }, { "o1level", 100 }, { "o2level", 0 },
            { "cutoff", 300 }, { "reso", 0 }, { "envamt", 0 }, { "keytrack", 100 },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.1f },
            { "mixdrive", 0 }, { "analog", 10 }, { "volume", 0.6f } } },

        { "Bass", "Punch Sync Bass", {
            { "mode", 1 },
            { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 0 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 100 }, { "o2tune", 0.0f }, { "sync", 1 },
            { "o3wave", 3 }, { "o3range", 1 }, { "o3level", 50 },
            { "m1src", 5 }, { "m1dst", 3 }, { "m1amt", 30 }, { "ma", 0.001f }, { "md", 0.12f }, { "ms", 0.0f }, { "mr", 0.1f },
            { "cutoff", 1200 }, { "reso", 20 }, { "envamt", 20 },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.8f }, { "ar", 0.08f },
            { "mixdrive", 45 }, { "volume", 0.3f } } },

        { "Bass", "FM Growl Bass", {
            { "mode", 1 },
            { "o1wave", 0 }, { "o1range", 2 }, { "o1level", 30 }, { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "fm", 25 }, { "lfo2wave", 0 }, { "lfo2sync", 1 }, { "lfo2div", 4 }, { "m1src", 2 }, { "m1dst", 21 }, { "m1amt", 20 },
            { "cutoff", 1200 }, { "reso", 25 }, { "envamt", 0 },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.12f },
            { "mixdrive", 50 }, { "dist", 1 }, { "distdrive", 25 }, { "disttone", 45 }, { "distlevel", 45 }, { "volume", -6.5f } } },

        // ---------------- LEAD
        { "Lead", "Sync Scream Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.05f },
            { "o1wave", 2 }, { "o1level", 0 }, { "o2wave", 2 }, { "o2level", 100 }, { "o2tune", 0.0f }, { "sync", 1 },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 35 },
            { "m1src", 7 }, { "m1dst", 3 }, { "m1amt", 50 }, { "m2src", 5 }, { "m2dst", 3 }, { "m2amt", 25 },
            { "ma", 0.001f }, { "md", 0.4f }, { "ms", 0.2f }, { "mr", 0.3f },
            { "cutoff", 5000 }, { "reso", 15 }, { "envamt", 0 },
            { "aa", 0.004f }, { "ad", 0.5f }, { "as", 0.95f }, { "ar", 0.25f },
            { "dist", 1 }, { "distdrive", 40 }, { "disttone", 55 }, { "distlevel", 45 },
            { "echodiv", 3 }, { "echofb", 35 }, { "echomix", 20 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 20 }, { "volume", -16.8f } } },

        { "Lead", "Classic Mono Saw Lead", {
            { "mode", 1 }, { "legato", 1 }, { "glide", 0.06f },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.12f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 40 },
            { "cutoff", 1400 }, { "reso", 30 }, { "envamt", 30 }, { "keytrack", 70 },
            { "fa", 0.01f }, { "fd", 0.6f }, { "fs", 0.4f }, { "fr", 0.3f },
            { "aa", 0.005f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.25f },
            { "lfopitch", 10 }, { "lforate", 5.5f }, { "wheel", 100 },
            { "mixdrive", 45 }, { "volume", -5.2f } } },

        { "Lead", "Hollow Square Lead", {
            { "mode", 1 }, { "filtertype", 3 }, { "filtermorph", 45 },
            { "o1wave", 3 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 30 }, { "o2tune", 0.0f },
            { "cutoff", 1800 }, { "reso", 30 }, { "envamt", 0 }, { "keytrack", 70 },
            { "aa", 0.01f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.3f },
            { "lfopitch", 8 }, { "lforate", 5.3f }, { "lfodelay", 0.4f }, { "wheel", 0 },
            { "echodiv", 4 }, { "echofb", 30 }, { "echomix", 18 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 22 }, { "volume", -11.7f } } },

        // ---------------- KEYS / BRASS / STRINGS
        { "Brass & Strings", "Poly Brass Classic", {
            { "mode", 0 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 95 }, { "o2tune", -0.08f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 30 },
            { "cutoff", 500 }, { "reso", 10 }, { "envamt", 55 }, { "velfilter", 50 },
            { "fa", 0.08f }, { "fd", 0.6f }, { "fs", 0.5f }, { "fr", 0.3f },
            { "aa", 0.025f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.3f },
            { "lfopitch", 5 }, { "lforate", 5.0f }, { "lfodelay", 0.6f }, { "wheel", 0 },
            { "analog", 50 }, { "chorus", 1 }, { "chorusmix", 25 },
            { "verbtype", 2 }, { "verbdecay", 2.5f }, { "verbmix", 25 }, { "volume", -11.7f } } },

        { "Brass & Strings", "Analog Strings Lush", {
            { "mode", 0 }, { "polyphony", 12 }, { "unicount", 3 }, { "unidetune", 25 }, { "width", 100 },
            { "filtertype", 3 }, { "prehpf", 220 },
            { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 40 }, { "o2tune", 0.0f },
            { "cutoff", 2800 }, { "reso", 5 }, { "envamt", 0 },
            { "aa", 0.5f }, { "ad", 1.0f }, { "as", 1.0f }, { "ar", 1.8f },
            { "lfopitch", 3 }, { "lforate", 5.5f }, { "lfodelay", 0.5f }, { "wheel", 0 },
            { "chorus", 6 }, { "chorusmix", 55 },
            { "verbtype", 2 }, { "verbdecay", 4.5f }, { "verbmix", 35 }, { "volume", -10.1f } } },

        { "Keys", "Clavi Pulse", {
            { "mode", 0 }, { "filtertype", 2 },
            { "o1wave", 5 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 25 }, { "o2tune", 0.0f },
            { "cutoff", 2200 }, { "reso", 20 }, { "envamt", 40 }, { "velfilter", 50 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.0f }, { "fr", 0.08f },
            { "aa", 0.001f }, { "ad", 0.25f }, { "as", 0.45f }, { "ar", 0.08f }, { "volume", -4.6f } } },

        { "Pad", "Bell Pad FM", {
            { "mode", 0 }, { "polyphony", 12 },
            { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 0 }, { "o2wave", 0 }, { "o2level", 100 }, { "o2tune", 0.0f },
            { "o3wave", 2 }, { "o3level", 20 },
            { "fm", 15 }, { "m1src", 5 }, { "m1dst", 21 }, { "m1amt", 30 },
            { "ma", 0.001f }, { "md", 2.0f }, { "ms", 0.2f }, { "mr", 2.0f },
            { "cutoff", 4000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.01f }, { "ad", 3.0f }, { "as", 0.6f }, { "ar", 3.0f },
            { "chorus", 5 }, { "chorusmix", 40 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 38 }, { "volume", -10.4f } } },
    };
}
} // namespace detail

namespace detail
{
struct LegacyMeta { const char* category; const char* tags; const char* desc; };

// metadata of the 2.0 presets, by program number
inline const LegacyMeta* legacyMeta()
{
    static const LegacyMeta m[] = {
        { "Init", "clean modern", "Sade, iki testereli başlangıç sesi; sıfırdan ses tasarlamak için." },
        { "Bass", "synthwave rnb warm mono glide", "Yumuşak, yuvarlak ve kaymalı mono bas." },
        { "Bass", "techno synthwave punchy mono aggressive", "Rezonanslı, vurucu kare-testere bas." },
        { "Bass", "trap hiphop clean mono soft", "Neredeyse saf, temiz sub bas." },
        { "Bass", "funk house punchy mono glide", "Zıplayan, elastik filtre zarflı bas." },
        { "Lead", "synthwave rock warm mono glide vintage", "Sıcak, brass renkli mono lead." },
        { "Lead", "ambient rnb soft mono glide", "Islık gibi ince ve yumuşak lead." },
        { "Lead", "rock edm aggressive fat wide", "Sert, distortion'lı ve kalın lead." },
        { "Lead", "synthpop synthwave bright vintage mono", "Pulse genişliği oynayan klasik sync lead." },
        { "Pad", "ambient synthwave bright wide evolving", "Parlak, camsı ve geniş pad." },
        { "Pad", "lofi rnb warm soft", "Sıcak, yumuşak bir zemin pad'i." },
        { "Pad", "ambient cinematic evolving wide airy", "Yavaş hareket eden, ışıltılı pad." },
        { "Pad", "cinematic ambient warm evolving vintage", "Yavaş açılan, nefesli parafonik pad." },
        { "Brass & Strings", "synthpop funk bright punchy vintage", "Kısa ve parlak brass vuruşlu klavye sesi." },
        { "Pluck", "pop lofi warm soft clean", "Ahşap, kuru ve kısa pluck." },
        { "Chords", "synthpop house warm fat", "Akor çalmaya uygun, dolgun poly ses." },
        { "Organ", "funk rock warm vintage", "Eski bir kombo org rengi." },
        { "Arp", "synthwave synthpop bright", "Tırmanan, neon renkli arpej." },
        { "Arp", "ambient pop soft clean", "Damla gibi kısa notalı arpej." },
        { "Arp", "synthwave synthpop punchy dark", "Bas oktavında koşan arpej." },
        { "FX", "cinematic ambient airy evolving", "Gürültüyle yapılmış rüzgâr sesi." },
        { "FX", "chiptune techno metallic", "S&H ile robotik damlalar." },
        { "Atmosphere", "cinematic ambient dark evolving wide", "Uzay istasyonu atmosferi." },
        { "Lead", "synthwave synthpop bright vintage", "Parlak, öne çıkan 80'ler lead'i." },
        { "Lead", "synthwave synthpop wide warm vintage", "Aynı lead'in geniş, chorus'lu hâli." },
        { "Lead", "synthwave warm wide", "Yankılı bir gece sürüşü lead'i." },
        { "Lead", "synthwave synthpop bright vintage", "Kare dalgalı, neon renkli lead." },
        { "Pluck", "synthwave synthpop bright wide", "Kısa ve yankılı pluck." },
        { "Pluck", "synthpop pop bright clean", "Kristal gibi parlak bir hook sesi." },
        { "Brass & Strings", "synthpop synthwave bright vintage fat", "80'ler tarzı poly brass." },
        { "Pad", "synthwave rnb dark warm wide", "Koyu, kadifemsi bir gece pad'i." },
        { "Brass & Strings", "synthpop synthwave wide warm vintage", "Geniş retro yaylılar." },
        { "Bass", "synthpop synthwave punchy mono", "Vurucu retro pop bas." },
        { "Bass", "pop synthpop dark mono", "Koyu ve sıkı pop bas." },
        { "Arp", "funk synthpop bright punchy", "Disko ritimli arpej." },
        { "Keys", "synthpop funk bright soft vintage", "Parlak, yumuşak city pop klavyesi." },
        { "Lead", "synthwave dark aggressive", "Koyu, gergin synthwave lead'i." },
        { "Bass", "synthwave dark fat mono", "Koyu ve kalın bas." },
        { "Bass", "synthwave rock aggressive fat", "Nakaratta öne çıkan, drive'lı bas." },
        { "Arp", "synthwave soft dark", "Gece havasında yumuşak arpej." },
        { "Brass & Strings", "synthwave cinematic dark wide", "Koyu synth yaylıları." },
        { "Lead", "synthwave wide bright", "Geniş, yankılı otoyol lead'i." },
        { "Lead", "synthwave bright glide", "Kovalamaca havasında parlak lead." },
        { "Lead", "synthwave warm vintage", "Sıcak, kızıl tonlu lead." },
        { "Brass & Strings", "synthwave synthpop punchy bright vintage", "Kısa retro brass vuruşu." },
        { "Pad", "synthwave ambient warm wide vintage", "Puslu, neon renkli pad." },
        { "Arp", "synthwave bright clean", "Izgara gibi düzenli arpej." },
        { "Bass", "synthwave rock punchy aggressive", "Hızlı ve vurucu sekizlik bas." },
        { "Lead", "synthwave soft warm", "Yumuşak synthwave lead'i." },
        { "Bass", "synthwave punchy dark", "Nabız gibi atan retro bas." },
        { "Pad", "synthwave warm wide", "Gün batımı pad'i; geniş ve sıcak." },
        { "Arp", "synthwave bright metallic", "Krom parlaklığında on altılık arpej." },
        { "Brass & Strings", "synthwave warm fat", "Gece sürüşü brass'ı." },
        { "Lead", "synthwave aggressive bright", "Sync'li synthwave lead'i." },
        { "Brass & Strings", "synthwave cinematic warm evolving", "Yavaş açılan gün doğumu yaylıları." },
        { "Bass", "synthwave dark punchy", "Gece otoyolu bası." },
        { "Bells", "synthpop bright clean", "Zilli synth-pop klavyesi." },
        { "Chords", "synthpop punchy bright vintage", "Kısa poly stab." },
        { "Bass", "synthpop punchy mono", "Oktav atlayan synth-pop bası." },
        { "Lead", "synthpop rock bright vintage", "İnce, kare dalgalı new wave lead'i." },
        { "Brass & Strings", "synthpop warm wide vintage", "Ensemble chorus'lu string machine sesi." },
        { "Pad", "synthpop synthwave evolving bright", "Tempoya göre kesilen (gate) pad." },
        { "Pluck", "pop clean bright modern", "Temiz ve kısa pop pluck." },
        { "Chords", "pop edm wide bright modern", "Geniş supersaw akorlar." },
        { "Bass", "pop clean modern mono", "Temiz pop sub bası." },
        { "Lead", "pop bright modern", "Parlak pop lead'i." },
        { "Pad", "pop airy soft modern", "Havalı, ince pop pad'i." },
        { "Arp", "pop bright clean modern", "Camsı pop arpeji." },
        { "Keys", "rnb warm soft", "Yumuşak, velocity'ye duyarlı neo-soul klavyesi." },
        { "Pad", "rnb dark soft wide", "Koyu, ipeksi pad." },
        { "Bass", "rnb warm mono soft", "Yuvarlak R&B bası." },
        { "Lead", "rnb soft glide", "Islık gibi yumuşak lead." },
        { "Keys", "rnb lofi soft warm", "Elektrik piyanoya benzeyen yumuşak klavye." },
        { "Pluck", "rnb lofi soft dark", "Gece havasında yumuşak pluck." },
        { "Bells", "trap drill bright metallic", "FM zilli trap melodisi." },
        { "Pluck", "trap drill dark", "Koyu, reverb'lü pluck." },
        { "Lead", "drill trap glide dark", "Kaymalı, unison drill lead'i." },
        { "Lead", "trap bright wide", "Oktavlı testere lead." },
        { "Pad", "trap drill dark airy", "Hayalet koro pad'i." },
        { "Keys", "drill trap dark", "Koyu drill klavyesi." },
        { "Bass", "trap drill glide mono clean", "Kaymalı sub bas." },
        { "Keys", "hiphop lofi warm vintage", "Tozlu boom bap klavyesi." },
        { "Lead", "hiphop glide vintage", "İnleyen, kaymalı lead." },
        { "Brass & Strings", "hiphop lofi warm vintage", "Tozlu, lo-fi yaylılar." },
        { "Organ", "hiphop funk warm vintage", "Sıcak bir hip-hop orgu." },
        { "Chords", "hiphop funk warm punchy vintage", "Soul örneği gibi kısa stab." },
        { "Lead", "edm trance wide bright fat", "Dev supersaw lead." },
        { "Chords", "edm pop wide evolving modern", "LFO 2 ile nefes alan future bass akorları." },
        { "Chords", "house warm punchy", "Deep house akor stab'ı." },
        { "Pluck", "edm bright punchy", "Büyük salon pluck'ı." },
        { "Pad", "trance edm wide bright", "Süper unison trance pad'i." },
        { "Arp", "trance house bright", "Progressive house arpeji." },
        { "Bass", "house punchy mono", "House bas pluck'ı." },
        { "Lead", "edm trance fat wide aggressive", "En kalın ses: 3 osilatör x 8 unison ve drive." },
        { "Bass", "techno house mono glide aggressive", "Rezonanslı, kayan acid hattı." },
        { "Bass", "techno mono aggressive", "Kare dalgalı, ısıran acid." },
        { "Chords", "techno dark punchy", "Koyu techno stab." },
        { "Pluck", "techno dark", "Yankılı, hipnotik pluck." },
        { "Bass", "techno dark fat", "Reverb'lü, gürleyen techno bası." },
        { "Lead", "techno aggressive metallic", "S&H ile oynayan sert, endüstriyel sync." },
        { "Brass & Strings", "cinematic dark fat aggressive", "Büyük ve kalın sinematik \"braam\"." },
        { "Brass & Strings", "cinematic wide warm", "Geniş epik yaylılar." },
        { "FX", "cinematic dark evolving", "Yükselen gerilim efekti." },
        { "Atmosphere", "cinematic ambient dark", "Alçak, koyu drone." },
        { "Atmosphere", "cinematic dark evolving", "Gergin, nabız gibi atan doku." },
        { "Pad", "cinematic dark airy", "Koyu koro pad'i." },
        { "FX", "cinematic dark punchy", "Düşen vuruş efekti." },
        { "Atmosphere", "ambient bright airy", "Camsı atmosfer." },
        { "Pad", "ambient soft evolving", "Ağır çekim pad'i." },
        { "Bells", "ambient soft evolving", "Süzülen ziller." },
        { "Atmosphere", "ambient airy evolving", "Dalga gibi gürültülü pad." },
        { "Atmosphere", "ambient evolving soft", "Yavaşça kabaran bir nabız." },
        { "Keys", "lofi warm vintage soft", "Sıcak lo-fi klavye." },
        { "Pad", "lofi warm vintage", "Bant dalgalanmalı pad." },
        { "Lead", "lofi soft warm", "Yumuşak lo-fi lead." },
        { "Bass", "lofi warm soft mono", "Yumuşak lo-fi bas." },
        { "Bass", "dnb dubstep fat dark", "Akordu açık iki testereyle dalgalanan, yuvarlanan bas." },
        { "Bass", "dubstep edm aggressive", "Tempoya kilitli LFO'lu wobble bas." },
        { "Bass", "trap hiphop clean mono", "Saf, tek osilatörlü sub." },
        { "Bass", "edm house punchy aggressive", "Sync'li, öne çıkan vurucu bas." },
        { "Bass", "dubstep dnb aggressive metallic", "Üstel FM ile hırlayan bas." },
        { "Lead", "edm rock aggressive bright", "Mod zarflı sync ile çığlık atan lead." },
        { "Lead", "synthwave rock vintage glide mono", "Klasik, kaymalı mono testere lead'i." },
        { "Lead", "chiptune synthpop soft", "Oyuk, kare dalgalı lead." },
        { "Brass & Strings", "synthpop funk warm vintage", "Klasik poly brass." },
        { "Brass & Strings", "cinematic synthpop warm wide", "Dolgun analog yaylılar." },
        { "Keys", "funk rnb bright punchy", "Dar pulse ile clav benzeri, funk'a uygun klavye." },
        { "Pad", "ambient cinematic bright", "FM zilli, parlak pad." },
    };
    return m;
}
constexpr int kLegacyCount = 128;
} // namespace detail

} // namespace vsynth

// 2.1 library (generated by Tools/presetgen: split into parts so every function stays small for MSVC)
#include "PresetsLibrary.h"

namespace vsynth
{

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = []
    {
        auto v = detail::legacyPresets();
        const auto* meta = detail::legacyMeta();
        for (size_t i = 0; i < v.size() && i < (size_t) detail::kLegacyCount; ++i)
        {
            v[i].category = meta[i].category;
            v[i].tags = meta[i].tags;
            v[i].desc = meta[i].desc;
        }
        addLibraryPresets (v);
        return v;
    }();
    return presets;
}

inline int factoryPresetCount() { return (int) factoryPresets().size(); }

} // namespace vsynth
