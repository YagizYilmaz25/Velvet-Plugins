#pragma once

// Velvet Synth – factory presets (all original Velvet sounds).
// Each preset lists only what differs from the default patch; values are in the parameters' own units.

#include <utility>
#include <vector>

namespace vsynth
{

using PresetValues = std::vector<std::pair<const char*, float>>;

struct FactoryPreset
{
    const char* category;
    const char* name;
    PresetValues values;
};

// Choice indexes used below
//  mode:   0 Poly, 1 Mono, 2 Unison, 3 Para
//  wave:   0 Tri, 1 Shark, 2 Saw, 3 Square, 4 Wide pulse, 5 Narrow pulse
//  range:  0 LO, 1 32', 2 16', 3 8', 4 4', 5 2'
//  lfowave: 0 Tri, 1 Square, 2 Saw, 3 Ramp, 4 S&H, 5 Smooth
//  chorus: 0 Off, 1 I, 2 II, 3 I+II
//  arpmode: 0 Up, 1 Down, 2 Up-Down, 3 Random, 4 Played;  arprate: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets =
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
            { "mixdrive", 35 }, { "glide", 0.03f }, { "legato", 1 }, { "volume", -2.3f } } },

        { "Bass", "Gece Treni", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 80 }, { "o2tune", 7.0f },
            { "cutoff", 180 }, { "reso", 55 }, { "envamt", 62 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.22f }, { "fs", 0.0f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.7f }, { "ar", 0.1f },
            { "mixdrive", 60 }, { "volume", -0.7f } } },

        { "Bass", "Alt Kat", {
            { "mode", 1 }, { "o1wave", 0 }, { "o1range", 1 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 35 },
            { "cutoff", 420 }, { "reso", 10 }, { "envamt", 20 }, { "keytrack", 70 },
            { "fa", 0.003f }, { "fd", 0.5f }, { "fs", 0.4f }, { "fr", 0.2f },
            { "aa", 0.003f }, { "ad", 0.5f }, { "as", 1.0f }, { "ar", 0.12f },
            { "mixdrive", 20 }, { "glide", 0.06f }, { "legato", 1 }, { "volume", -5.7f } } },

        { "Bass", "Lastik Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 100 }, { "o2tune", -0.12f },
            { "cutoff", 140 }, { "reso", 72 }, { "envamt", 70 }, { "keytrack", 30 },
            { "fa", 0.001f }, { "fd", 0.16f }, { "fs", 0.05f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.8f }, { "ar", 0.06f },
            { "mixdrive", 45 }, { "glide", 0.08f }, { "legato", 1 }, { "volume", -1.6f } } },

        // ---------------- LEAD
        { "Lead", "Bakır Lead", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 3 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 3 }, { "o2level", 90 }, { "o2tune", 0.1f },
            { "o3wave", 3 }, { "o3range", 2 }, { "o3level", 60 },
            { "cutoff", 900 }, { "reso", 35 }, { "envamt", 40 }, { "keytrack", 70 },
            { "fa", 0.01f }, { "fd", 0.6f }, { "fs", 0.45f }, { "fr", 0.3f },
            { "aa", 0.005f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.25f },
            { "lfopitch", 18 }, { "lforate", 5.5f }, { "wheel", 100 },
            { "glide", 0.09f }, { "legato", 1 }, { "mixdrive", 40 }, { "volume", -2.8f } } },

        { "Lead", "Islık", {
            { "mode", 1 }, { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 },
            { "o2level", 0 }, { "noise", 8 },
            { "cutoff", 2400 }, { "reso", 82 }, { "envamt", 10 }, { "keytrack", 100 },
            { "aa", 0.06f }, { "ad", 0.3f }, { "as", 0.9f }, { "ar", 0.4f },
            { "lfopitch", 25 }, { "lforate", 5.0f }, { "wheel", 60 },
            { "glide", 0.12f }, { "legato", 1 }, { "chorus", 1 }, { "chorusmix", 35 }, { "volume", -1.6f } } },

        { "Lead", "Kızgın Kurşun", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2level", 80 }, { "o2tune", 12.0f },
            { "cutoff", 1500 }, { "reso", 40 }, { "envamt", 30 }, { "keytrack", 60 },
            { "fa", 0.005f }, { "fd", 0.5f }, { "fs", 0.5f }, { "fr", 0.3f },
            { "aa", 0.003f }, { "as", 1.0f }, { "ar", 0.2f },
            { "unidetune", 35 }, { "width", 80 },
            { "dist", 1 }, { "distdrive", 55 }, { "disttone", 55 }, { "distlevel", 45 },
            { "glide", 0.05f }, { "volume", -15.0f } } },

        { "Lead", "Sync Hissi", {
            { "mode", 1 }, { "o1wave", 4 }, { "o1level", 100 }, { "o2wave", 5 }, { "o2level", 70 }, { "o2tune", 5.0f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 50 },
            { "cutoff", 1800 }, { "reso", 45 }, { "envamt", 35 }, { "keytrack", 80 },
            { "lfopw", 60 }, { "lforate", 0.6f }, { "wheel", 0 },
            { "aa", 0.004f }, { "as", 0.9f }, { "ar", 0.2f }, { "glide", 0.04f }, { "volume", -4.0f } } },

        // ---------------- PAD
        { "Pad", "Cam Bulut", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.11f },
            { "o3wave", 4 }, { "o3range", 4 }, { "o3level", 40 },
            { "cutoff", 1100 }, { "reso", 18 }, { "envamt", 22 }, { "keytrack", 40 },
            { "fa", 1.2f }, { "fd", 2.0f }, { "fs", 0.6f }, { "fr", 2.2f },
            { "aa", 0.9f }, { "ad", 1.5f }, { "as", 0.85f }, { "ar", 2.5f },
            { "lfofilter", 12 }, { "lforate", 0.25f }, { "wheel", 0 },
            { "chorus", 2 }, { "chorusmix", 70 }, { "analog", 55 }, { "width", 90 }, { "volume", -8.4f } } },

        { "Pad", "Sıcak Halı", {
            { "mode", 0 }, { "o1wave", 1 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 2 }, { "o2level", 70 },
            { "o3wave", 2 }, { "o3level", 50 }, { "o3tune", -0.09f },
            { "cutoff", 700 }, { "reso", 12 }, { "envamt", 18 },
            { "fa", 0.8f }, { "fd", 1.0f }, { "fs", 0.7f }, { "fr", 1.6f },
            { "aa", 0.6f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.8f },
            { "chorus", 1 }, { "chorusmix", 60 }, { "analog", 45 }, { "volume", -9.0f } } },

        { "Pad", "Kuzey Işığı", {
            { "mode", 0 }, { "o1wave", 5 }, { "o1level", 80 }, { "o2wave", 4 }, { "o2level", 80 }, { "o2tune", 7.0f },
            { "o3wave", 2 }, { "o3range", 4 }, { "o3level", 45 }, { "o3tune", 0.08f },
            { "cutoff", 1600 }, { "reso", 38 }, { "envamt", 25 },
            { "fa", 2.5f }, { "fd", 3.0f }, { "fs", 0.4f }, { "fr", 3.0f },
            { "aa", 1.5f }, { "as", 0.9f }, { "ar", 3.5f },
            { "lfopw", 45 }, { "lfofilter", 20 }, { "lforate", 0.18f }, { "lfowave", 5 }, { "wheel", 0 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "width", 100 }, { "volume", -6.9f } } },

        { "Pad", "Yavaş Nefes", {
            { "mode", 3 }, { "o1wave", 2 }, { "o1level", 90 }, { "o2wave", 2 }, { "o2level", 90 },
            { "o3wave", 3 }, { "o3level", 70 }, { "o4wave", 2 }, { "o4level", 70 }, { "o4tune", 0.1f },
            { "cutoff", 500 }, { "reso", 30 }, { "envamt", 45 },
            { "fa", 2.0f }, { "fd", 2.5f }, { "fs", 0.35f }, { "fr", 2.5f },
            { "aa", 1.2f }, { "as", 0.9f }, { "ar", 2.0f },
            { "chorus", 2 }, { "chorusmix", 55 }, { "analog", 50 }, { "volume", -1.7f } } },

        // ---------------- KEYS / POLY
        { "Keys", "Fildişi Brass", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 85 }, { "o2tune", 0.08f },
            { "cutoff", 600 }, { "reso", 15 }, { "envamt", 48 }, { "keytrack", 50 },
            { "fa", 0.07f }, { "fd", 0.5f }, { "fs", 0.45f }, { "fr", 0.35f },
            { "aa", 0.03f }, { "ad", 0.5f }, { "as", 0.85f }, { "ar", 0.35f },
            { "velfilter", 45 }, { "chorus", 1 }, { "chorusmix", 40 }, { "volume", -8.5f } } },

        { "Keys", "Tahta Pluck", {
            { "mode", 0 }, { "o1wave", 3 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 50 },
            { "cutoff", 380 }, { "reso", 30 }, { "envamt", 55 }, { "keytrack", 80 },
            { "fa", 0.001f }, { "fd", 0.28f }, { "fs", 0.0f }, { "fr", 0.25f },
            { "aa", 0.001f }, { "ad", 0.9f }, { "as", 0.0f }, { "ar", 0.35f },
            { "velfilter", 50 }, { "chorus", 2 }, { "chorusmix", 45 }, { "volume", -7.0f } } },

        { "Keys", "Akor Makinesi", {
            { "mode", 3 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 2 }, { "o2level", 100 },
            { "o3wave", 2 }, { "o3level", 100 }, { "o4wave", 2 }, { "o4level", 100 },
            { "cutoff", 300 }, { "reso", 40 }, { "envamt", 60 },
            { "fa", 0.001f }, { "fd", 0.35f }, { "fs", 0.15f }, { "fr", 0.3f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.7f }, { "ar", 0.3f },
            { "mixdrive", 50 }, { "chorus", 1 }, { "chorusmix", 50 }, { "volume", 1.9f } } },

        { "Keys", "Eski Org", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 4 }, { "o2level", 70 },
            { "o3wave", 0 }, { "o3range", 5 }, { "o3level", 45 }, { "o4wave", 0 }, { "o4range", 2 }, { "o4level", 55 },
            { "cutoff", 5000 }, { "reso", 0 }, { "envamt", 0 },
            { "aa", 0.004f }, { "ad", 0.1f }, { "as", 1.0f }, { "ar", 0.05f },
            { "lfoamp", 15 }, { "lforate", 6.5f }, { "wheel", 0 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "volume", -10.2f } } },

        // ---------------- ARP / SEQ
        { "Arp", "Neon Merdiven", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 45 },
            { "cutoff", 700 }, { "reso", 52 }, { "envamt", 45 },
            { "fa", 0.001f }, { "fd", 0.2f }, { "fs", 0.1f }, { "fr", 0.2f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.6f }, { "ar", 0.2f },
            { "arp", 1 }, { "arpmode", 2 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 55 },
            { "chorus", 2 }, { "chorusmix", 40 }, { "volume", 0.0f } } },

        { "Arp", "Damla Arp", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1range", 4 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 35 },
            { "cutoff", 1500 }, { "reso", 60 }, { "envamt", 30 }, { "keytrack", 80 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.0f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.25f }, { "as", 0.0f }, { "ar", 0.25f },
            { "arp", 1 }, { "arpmode", 3 }, { "arpoct", 3 }, { "arprate", 4 }, { "arpgate", 40 },
            { "chorus", 3 }, { "chorusmix", 50 }, { "volume", 1.7f } } },

        { "Arp", "Taksi Bas Arp", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 }, { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 60 },
            { "cutoff", 220 }, { "reso", 50 }, { "envamt", 55 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.05f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.7f }, { "ar", 0.05f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 1 }, { "arprate", 3 }, { "arpgate", 70 },
            { "mixdrive", 45 }, { "volume", 1.5f } } },

        // ---------------- FX / TEXTURE
        { "FX", "Rüzgar", {
            { "mode", 0 }, { "o1level", 0 }, { "o2level", 0 }, { "noise", 100 }, { "noisecolor", 1 },
            { "cutoff", 900 }, { "reso", 75 }, { "envamt", 0 }, { "keytrack", 100 },
            { "aa", 1.5f }, { "as", 1.0f }, { "ar", 3.0f },
            { "lfofilter", 45 }, { "lforate", 0.12f }, { "lfowave", 5 }, { "wheel", 0 },
            { "chorus", 3 }, { "chorusmix", 70 }, { "volume", -8.4f } } },

        { "FX", "Robot Damla", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 }, { "o2wave", 0 }, { "o2range", 0 }, { "o2level", 0 },
            { "cutoff", 600 }, { "reso", 80 }, { "envamt", 20 },
            { "lfofilter", 60 }, { "lforate", 7.0f }, { "lfowave", 4 }, { "wheel", 0 },
            { "aa", 0.002f }, { "as", 1.0f }, { "ar", 0.3f }, { "volume", -6.1f } } },

        { "FX", "Uzay İstasyonu", {
            { "mode", 0 }, { "o1wave", 5 }, { "o1level", 80 }, { "o2wave", 1 }, { "o2range", 4 }, { "o2level", 70 }, { "o2tune", -5.0f },
            { "o3wave", 2 }, { "o3range", 5 }, { "o3level", 40 }, { "o3tune", 0.3f },
            { "cutoff", 2000 }, { "reso", 65 }, { "envamt", -35 },
            { "fa", 3.0f }, { "fd", 4.0f }, { "fs", 0.5f }, { "fr", 4.0f },
            { "aa", 2.0f }, { "as", 1.0f }, { "ar", 4.0f },
            { "lfopitch", 4 }, { "lfofilter", 25 }, { "lforate", 0.3f }, { "lfowave", 5 }, { "wheel", 0 },
            { "analog", 80 }, { "chorus", 3 }, { "chorusmix", 80 }, { "width", 100 }, { "volume", -4.9f } } },

        // ================================================================================================
        // 1.1.0 – "The Weeknd tarzı" and "Kavinsky tarzı": 80s synth-pop / synthwave sounds made on this engine.
        // Inspired by the records; none of the original patches is published, so every value here is our own
        // recreation by ear and from public sound-design write-ups (Juno / OB / Prophet style programming).
        // hpf, echo* and verb* are the 1.1.0 space effects.

        // ---------------- THE WEEKND TARZI
        { "Weeknd", "Blinding Lead", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 58 }, { "o2tune", 0.04f },
            { "o3level", 0 },
            { "cutoff", 3400 }, { "reso", 14 }, { "envamt", 16 }, { "keytrack", 60 }, { "velfilter", 20 },
            { "fa", 0.002f }, { "fd", 0.22f }, { "fs", 0.75f }, { "fr", 0.35f },
            { "aa", 0.008f }, { "ad", 0.9f }, { "as", 0.6f }, { "ar", 0.38f },
            { "mixdrive", 32 }, { "analog", 40 }, { "width", 70 },
            { "chorus", 1 }, { "chorusmix", 55 }, { "hpf", 140 },
            { "echodiv", 3 }, { "echofb", 28 }, { "echotone", 45 }, { "echomix", 24 },
            { "verbtype", 0 }, { "verbdecay", 2.2f }, { "verbmix", 34 }, { "volume", -1.8f } } },

        { "Weeknd", "Blinding Lead Geniş", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 55 },
            { "cutoff", 3000 }, { "reso", 12 }, { "envamt", 18 }, { "keytrack", 60 },
            { "fa", 0.002f }, { "fd", 0.25f }, { "fs", 0.7f }, { "fr", 0.35f },
            { "aa", 0.008f }, { "ad", 0.9f }, { "as", 0.65f }, { "ar", 0.35f },
            { "unidetune", 16 }, { "width", 90 }, { "mixdrive", 28 }, { "analog", 35 },
            { "chorus", 2 }, { "chorusmix", 40 }, { "hpf", 150 }, { "glide", 0.03f },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 45 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 2.4f }, { "verbmix", 32 }, { "volume", -8.5f } } },

        { "Weeknd", "Gece Sürüşü Lead", {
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
            { "verbtype", 2 }, { "verbdecay", 3.8f }, { "verbmix", 34 }, { "volume", -2.7f } } },

        { "Weeknd", "Neon Kare Lead", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 38 }, { "o2tune", 0.06f },
            { "cutoff", 2600 }, { "reso", 18 }, { "envamt", 20 }, { "keytrack", 70 },
            { "fa", 0.003f }, { "fd", 0.3f }, { "fs", 0.6f }, { "fr", 0.3f },
            { "aa", 0.006f }, { "ad", 0.5f }, { "as", 0.85f }, { "ar", 0.35f },
            { "lfopitch", 9 }, { "lforate", 5.8f }, { "wheel", 0 },
            { "glide", 0.04f }, { "legato", 1 }, { "mixdrive", 25 },
            { "chorus", 1 }, { "chorusmix", 45 }, { "hpf", 120 },
            { "echodiv", 3 }, { "echofb", 32 }, { "echotone", 50 }, { "echomix", 25 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 30 }, { "volume", -5.3f } } },

        { "Weeknd", "Save Your Tears Pluck", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 50 },
            { "cutoff", 700 }, { "reso", 22 }, { "envamt", 50 }, { "keytrack", 80 }, { "velfilter", 40 },
            { "fa", 0.001f }, { "fd", 0.28f }, { "fs", 0.05f }, { "fr", 0.3f },
            { "aa", 0.001f }, { "ad", 0.7f }, { "as", 0.0f }, { "ar", 0.4f },
            { "mixdrive", 25 }, { "analog", 30 },
            { "chorus", 1 }, { "chorusmix", 55 }, { "hpf", 160 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 55 }, { "echomix", 26 },
            { "verbtype", 0 }, { "verbdecay", 1.8f }, { "verbmix", 28 }, { "volume", -3.3f } } },

        { "Weeknd", "Kristal Hook", {
            { "mode", 0 }, { "o1wave", 5 }, { "o1range", 4 }, { "o1level", 100 },
            { "o2wave", 0 }, { "o2range", 5 }, { "o2level", 55 },
            { "o3wave", 2 }, { "o3range", 3 }, { "o3level", 45 },
            { "cutoff", 1800 }, { "reso", 20 }, { "envamt", 40 }, { "keytrack", 90 },
            { "fa", 0.001f }, { "fd", 0.4f }, { "fs", 0.15f }, { "fr", 0.5f },
            { "aa", 0.001f }, { "ad", 1.2f }, { "as", 0.0f }, { "ar", 0.7f },
            { "chorus", 2 }, { "chorusmix", 50 }, { "hpf", 220 },
            { "echodiv", 5 }, { "echofb", 35 }, { "echotone", 60 }, { "echomix", 24 },
            { "verbtype", 0 }, { "verbdecay", 2.6f }, { "verbmix", 36 }, { "volume", -1.2f } } },

        { "Weeknd", "Neon Brass", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.1f },
            { "cutoff", 500 }, { "reso", 10 }, { "envamt", 50 }, { "keytrack", 55 }, { "velfilter", 45 },
            { "fa", 0.07f }, { "fd", 0.6f }, { "fs", 0.45f }, { "fr", 0.35f },
            { "aa", 0.02f }, { "ad", 0.6f }, { "as", 0.85f }, { "ar", 0.35f },
            { "mixdrive", 30 }, { "analog", 45 },
            { "chorus", 1 }, { "chorusmix", 40 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 25 }, { "volume", -8.1f } } },

        { "Weeknd", "After Hours Pad", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 },
            { "o2wave", 2 }, { "o2level", 90 }, { "o2tune", 0.12f },
            { "o3wave", 5 }, { "o3range", 4 }, { "o3level", 35 },
            { "cutoff", 750 }, { "reso", 16 }, { "envamt", 20 }, { "keytrack", 40 },
            { "fa", 1.4f }, { "fd", 2.5f }, { "fs", 0.6f }, { "fr", 2.5f },
            { "aa", 1.1f }, { "ad", 1.5f }, { "as", 0.9f }, { "ar", 2.8f },
            { "lfopw", 35 }, { "lfofilter", 8 }, { "lforate", 0.3f }, { "wheel", 0 },
            { "analog", 55 }, { "width", 95 },
            { "chorus", 2 }, { "chorusmix", 65 }, { "hpf", 120 },
            { "verbtype", 2 }, { "verbdecay", 5.0f }, { "verbmix", 42 }, { "volume", -8.2f } } },

        { "Weeknd", "Dawn FM Strings", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 },
            { "o2wave", 2 }, { "o2range", 4 }, { "o2level", 60 }, { "o2tune", 0.08f },
            { "o3wave", 4 }, { "o3level", 50 }, { "o3tune", -0.06f },
            { "cutoff", 2300 }, { "reso", 8 }, { "envamt", 12 }, { "keytrack", 50 },
            { "fa", 0.5f }, { "fd", 1.0f }, { "fs", 0.8f }, { "fr", 1.2f },
            { "aa", 0.35f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.4f },
            { "lfopw", 40 }, { "lforate", 0.5f }, { "wheel", 0 },
            { "analog", 45 }, { "width", 100 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "hpf", 250 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 36 }, { "volume", -8.1f } } },

        { "Weeknd", "Blinding Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 85 }, { "o2tune", 0.09f },
            { "o3wave", 3 }, { "o3range", 1 }, { "o3level", 45 },
            { "cutoff", 320 }, { "reso", 22 }, { "envamt", 42 }, { "keytrack", 50 },
            { "fa", 0.001f }, { "fd", 0.18f }, { "fs", 0.25f }, { "fr", 0.12f },
            { "aa", 0.001f }, { "ad", 0.35f }, { "as", 0.85f }, { "ar", 0.07f },
            { "mixdrive", 45 }, { "volume", -3.1f } } },

        { "Weeknd", "Starboy Bas", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 1 }, { "o2level", 70 },
            { "cutoff", 220 }, { "reso", 35 }, { "envamt", 48 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.24f }, { "fs", 0.2f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.08f },
            { "glide", 0.04f }, { "legato", 1 }, { "mixdrive", 55 }, { "volume", -3.9f } } },

        { "Weeknd", "Take My Breath Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 4 }, { "o2range", 4 }, { "o2level", 45 },
            { "cutoff", 900 }, { "reso", 30 }, { "envamt", 40 }, { "keytrack", 70 },
            { "fa", 0.001f }, { "fd", 0.16f }, { "fs", 0.1f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.5f }, { "ar", 0.15f },
            { "arp", 1 }, { "arpmode", 2 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 50 },
            { "chorus", 1 }, { "chorusmix", 45 }, { "hpf", 150 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 50 }, { "echomix", 22 },
            { "verbtype", 0 }, { "verbdecay", 1.8f }, { "verbmix", 25 }, { "volume", -0.6f } } },

        { "Weeknd", "Out of Time Keys", {
            { "mode", 0 }, { "o1wave", 0 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 4 }, { "o2level", 35 },
            { "o3wave", 2 }, { "o3level", 30 }, { "o3tune", 0.05f },
            { "cutoff", 1100 }, { "reso", 10 }, { "envamt", 30 }, { "keytrack", 70 }, { "velfilter", 45 },
            { "fa", 0.001f }, { "fd", 0.6f }, { "fs", 0.25f }, { "fr", 0.6f },
            { "aa", 0.002f }, { "ad", 1.6f }, { "as", 0.3f }, { "ar", 0.6f },
            { "lfoamp", 6 }, { "lforate", 4.5f }, { "wheel", 0 },
            { "chorus", 1 }, { "chorusmix", 55 },
            { "verbtype", 1 }, { "verbdecay", 1.4f }, { "verbmix", 28 }, { "volume", -6.9f } } },

        // ---------------- KAVINSKY TARZI
        { "Kavinsky", "Nightcall Lead", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2level", 0 },
            { "cutoff", 1300 }, { "reso", 45 }, { "envamt", 14 }, { "keytrack", 80 },
            { "fa", 0.001f }, { "fd", 0.57f }, { "fs", 0.06f }, { "fr", 0.6f },
            { "aa", 0.012f }, { "ad", 0.45f }, { "as", 0.76f }, { "ar", 0.85f },
            { "unidetune", 8 }, { "width", 100 }, { "mixdrive", 26 },
            { "chorus", 2 }, { "chorusmix", 30 }, { "hpf", 450 },
            { "echodiv", 4 }, { "echofb", 25 }, { "echotone", 40 }, { "echomix", 16 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 26 }, { "volume", -6.4f } } },

        { "Kavinsky", "Nightcall Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 3 }, { "o2level", 75 },
            { "cutoff", 727 }, { "reso", 40 }, { "envamt", 18 }, { "keytrack", 30 },
            { "fa", 0.001f }, { "fd", 2.5f }, { "fs", 0.0f }, { "fr", 0.3f },
            { "aa", 0.002f }, { "ad", 2.0f }, { "as", 0.8f }, { "ar", 0.12f },
            { "lfopitch", 8 }, { "lfofilter", 4 }, { "lforate", 5.3f }, { "wheel", 0 },
            { "mixdrive", 30 }, { "volume", -3.5f } } },

        { "Kavinsky", "Nightcall Nakarat Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 1 }, { "o2level", 80 }, { "o2tune", 0.05f },
            { "cutoff", 1077 }, { "reso", 15 }, { "envamt", 22 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.3f }, { "fs", 0.4f }, { "fr", 0.15f },
            { "aa", 0.001f }, { "ad", 0.4f }, { "as", 0.9f }, { "ar", 0.08f },
            { "mixdrive", 60 }, { "volume", -3.7f } } },

        { "Kavinsky", "Nightcall Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 2 }, { "o2level", 30 },
            { "cutoff", 1500 }, { "reso", 24 }, { "envamt", 28 }, { "keytrack", 60 },
            { "fa", 0.001f }, { "fd", 0.3f }, { "fs", 0.0f }, { "fr", 0.3f },
            { "aa", 0.004f }, { "ad", 0.5f }, { "as", 0.0f }, { "ar", 0.5f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 1 }, { "arprate", 1 }, { "arpgate", 70 },
            { "chorus", 1 }, { "chorusmix", 60 }, { "hpf", 300 },
            { "echodiv", 3 }, { "echofb", 25 }, { "echotone", 40 }, { "echomix", 16 },
            { "verbtype", 0 }, { "verbdecay", 2.0f }, { "verbmix", 25 }, { "volume", -0.6f } } },

        { "Kavinsky", "Nightcall Strings", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 95 },
            { "o2wave", 5 }, { "o2level", 85 }, { "o2tune", 0.12f },
            { "cutoff", 650 }, { "reso", 12 }, { "envamt", 22 }, { "keytrack", 50 },
            { "fa", 0.044f }, { "fd", 5.4f }, { "fs", 0.5f }, { "fr", 1.5f },
            { "aa", 0.25f }, { "ad", 1.0f }, { "as", 0.9f }, { "ar", 1.5f },
            { "analog", 45 }, { "width", 100 },
            { "chorus", 3 }, { "chorusmix", 60 }, { "hpf", 180 },
            { "verbtype", 2 }, { "verbdecay", 3.5f }, { "verbmix", 32 }, { "volume", -5.6f } } },

        { "Kavinsky", "Roadgame Lead", {
            { "mode", 2 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2range", 2 }, { "o2level", 60 },
            { "cutoff", 2400 }, { "reso", 25 }, { "envamt", 25 }, { "keytrack", 60 },
            { "fa", 0.002f }, { "fd", 0.4f }, { "fs", 0.6f }, { "fr", 0.35f },
            { "aa", 0.004f }, { "ad", 0.5f }, { "as", 0.95f }, { "ar", 0.35f },
            { "unidetune", 22 }, { "width", 85 }, { "glide", 0.05f }, { "mixdrive", 40 },
            { "dist", 1 }, { "distdrive", 35 }, { "disttone", 55 }, { "distlevel", 45 },
            { "hpf", 110 },
            { "echodiv", 3 }, { "echofb", 30 }, { "echotone", 45 }, { "echomix", 20 },
            { "verbtype", 2 }, { "verbdecay", 2.8f }, { "verbmix", 30 }, { "volume", -13.6f } } },

        { "Kavinsky", "OutRun Lead", {
            { "mode", 1 }, { "o1wave", 4 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2level", 65 }, { "o2tune", 0.07f },
            { "cutoff", 2000 }, { "reso", 20 }, { "envamt", 22 }, { "keytrack", 70 },
            { "fa", 0.005f }, { "fd", 0.45f }, { "fs", 0.6f }, { "fr", 0.4f },
            { "aa", 0.01f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.5f },
            { "lfopitch", 11 }, { "lforate", 5.2f }, { "lfopw", 20 }, { "wheel", 0 },
            { "glide", 0.06f }, { "legato", 1 }, { "mixdrive", 30 },
            { "chorus", 1 }, { "chorusmix", 35 }, { "hpf", 100 },
            { "echodiv", 4 }, { "echofb", 45 }, { "echotone", 40 }, { "echomix", 28 },
            { "verbtype", 2 }, { "verbdecay", 4.0f }, { "verbmix", 34 }, { "volume", -4.4f } } },

        { "Kavinsky", "Kızıl Far Lead", {
            { "mode", 1 }, { "o1wave", 3 }, { "o1level", 100 },
            { "o2wave", 5 }, { "o2range", 4 }, { "o2level", 45 },
            { "cutoff", 1600 }, { "reso", 38 }, { "envamt", 30 }, { "keytrack", 75 },
            { "fa", 0.002f }, { "fd", 0.35f }, { "fs", 0.45f }, { "fr", 0.3f },
            { "aa", 0.004f }, { "ad", 0.5f }, { "as", 0.9f }, { "ar", 0.35f },
            { "lfopw", 35 }, { "lforate", 0.8f }, { "wheel", 0 },
            { "glide", 0.03f }, { "legato", 1 }, { "mixdrive", 35 },
            { "hpf", 130 },
            { "echodiv", 3 }, { "echofb", 35 }, { "echotone", 45 }, { "echomix", 24 },
            { "verbtype", 0 }, { "verbdecay", 2.4f }, { "verbmix", 30 }, { "volume", -5.2f } } },

        { "Kavinsky", "Testarossa Brass", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 100 },
            { "o2wave", 2 }, { "o2level", 95 }, { "o2tune", -0.12f },
            { "o3wave", 2 }, { "o3range", 2 }, { "o3level", 40 },
            { "cutoff", 420 }, { "reso", 14 }, { "envamt", 55 }, { "keytrack", 55 }, { "velfilter", 40 },
            { "fa", 0.08f }, { "fd", 0.7f }, { "fs", 0.5f }, { "fr", 0.4f },
            { "aa", 0.015f }, { "ad", 0.7f }, { "as", 0.85f }, { "ar", 0.4f },
            { "mixdrive", 45 }, { "analog", 50 }, { "width", 80 },
            { "hpf", 90 },
            { "verbtype", 3 }, { "verbdecay", 1.8f }, { "verbmix", 28 }, { "volume", -8.8f } } },

        { "Kavinsky", "Odd Look Pad", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1level", 90 },
            { "o2wave", 4 }, { "o2level", 70 }, { "o2tune", 0.1f },
            { "o3wave", 3 }, { "o3range", 2 }, { "o3level", 30 },
            { "cutoff", 900 }, { "reso", 14 }, { "envamt", 18 }, { "keytrack", 40 },
            { "fa", 0.9f }, { "fd", 2.0f }, { "fs", 0.65f }, { "fr", 2.0f },
            { "aa", 0.7f }, { "ad", 1.5f }, { "as", 0.9f }, { "ar", 2.2f },
            { "lfopw", 30 }, { "lforate", 0.4f }, { "wheel", 0 },
            { "analog", 50 }, { "width", 95 },
            { "chorus", 2 }, { "chorusmix", 70 }, { "hpf", 140 },
            { "verbtype", 2 }, { "verbdecay", 4.5f }, { "verbmix", 38 }, { "volume", -8.6f } } },

        { "Kavinsky", "ProtoVision Arp", {
            { "mode", 0 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 3 }, { "o2level", 55 },
            { "cutoff", 420 }, { "reso", 48 }, { "envamt", 45 }, { "keytrack", 60 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.08f }, { "fr", 0.12f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.6f }, { "ar", 0.1f },
            { "arp", 1 }, { "arpmode", 0 }, { "arpoct", 2 }, { "arprate", 3 }, { "arpgate", 60 },
            { "mixdrive", 40 },
            { "echodiv", 3 }, { "echofb", 25 }, { "echotone", 35 }, { "echomix", 14 },
            { "verbtype", 1 }, { "verbdecay", 1.2f }, { "verbmix", 18 }, { "volume", -1.7f } } },

        { "Kavinsky", "Turbo Bas", {
            { "mode", 1 }, { "o1wave", 2 }, { "o1range", 2 }, { "o1level", 100 },
            { "o2wave", 3 }, { "o2range", 1 }, { "o2level", 55 },
            { "cutoff", 260 }, { "reso", 45 }, { "envamt", 55 }, { "keytrack", 40 },
            { "fa", 0.001f }, { "fd", 0.15f }, { "fs", 0.1f }, { "fr", 0.1f },
            { "aa", 0.001f }, { "ad", 0.3f }, { "as", 0.8f }, { "ar", 0.06f },
            { "mixdrive", 55 }, { "dist", 1 }, { "distdrive", 25 }, { "disttone", 45 }, { "distlevel", 50 },
            { "volume", -8.5f } } },
    };
    return presets;
}

inline int factoryPresetCount() { return (int) factoryPresets().size(); }

} // namespace vsynth
