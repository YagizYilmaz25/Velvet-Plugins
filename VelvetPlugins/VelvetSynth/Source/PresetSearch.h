#pragma once

// Velvet Yakamoz – preset library metadata and search (no JUCE, unit tested in Tests/EngineTests.cpp).
// Categories (the sound's role) and tags (genre and character) have stable English ids and Turkish labels.
// Search folds case the Turkish way (I, ı, İ and i are the same letter) and ignores the dots and cedillas of
// ş ğ ü ö ç, so "isik", "IŞIK" and "ışık" all find "Işık"; every word of the query must appear somewhere in the
// name, category, tags or description.

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace vsynth
{

struct LabelInfo { const char* id; const char* label; };

// sound categories in browser order (the first entry is the empty start patch)
inline const std::vector<LabelInfo>& presetCategories()
{
    static const std::vector<LabelInfo> c = {
        { "Init", "Başlangıç" }, { "Bass", "Bas" }, { "Lead", "Lead" }, { "Pad", "Pad" }, { "Pluck", "Pluck" },
        { "Keys", "Klavye" }, { "Organ", "Org" }, { "Bells", "Zil & Mallet" }, { "Brass & Strings", "Brass & Yaylı" },
        { "Arp", "Arpej & Sekans" }, { "Chords", "Akor & Stab" }, { "Atmosphere", "Atmosfer & Doku" },
        { "FX", "Efekt" }, { "Percussion", "Perküsyon" } };
    return c;
}

inline const std::vector<LabelInfo>& genreTags()
{
    static const std::vector<LabelInfo> g = {
        { "synthwave", "Synthwave" }, { "synthpop", "80'ler Synth-Pop" }, { "pop", "Modern Pop" }, { "rnb", "R&B / Neo-Soul" },
        { "trap", "Trap" }, { "drill", "Drill" }, { "hiphop", "Hip-Hop" }, { "house", "House" }, { "techno", "Techno / Acid" },
        { "trance", "Trance" }, { "edm", "EDM / Future Bass" }, { "dubstep", "Dubstep" }, { "dnb", "Drum & Bass" },
        { "lofi", "Lo-Fi" }, { "cinematic", "Sinematik" }, { "ambient", "Ambient" }, { "funk", "Funk / Disco" },
        { "rock", "Rock" }, { "anatolian", "Anadolu" }, { "chiptune", "Chiptune" } };
    return g;
}

inline const std::vector<LabelInfo>& characterTags()
{
    static const std::vector<LabelInfo> t = {
        { "warm", "sıcak" }, { "bright", "parlak" }, { "dark", "koyu" }, { "wide", "geniş" }, { "mono", "mono" },
        { "evolving", "hareketli" }, { "soft", "yumuşak" }, { "aggressive", "sert" }, { "vintage", "vintage" },
        { "modern", "modern" }, { "clean", "temiz" }, { "fat", "kalın" }, { "metallic", "metalik" }, { "airy", "havalı" },
        { "punchy", "vurucu" }, { "glide", "kaymalı" } };
    return t;
}

//==============================================================================
// UTF-8 helpers
inline std::vector<uint32_t> decodeUtf8 (const std::string& s)
{
    std::vector<uint32_t> out;
    out.reserve (s.size());
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = (unsigned char) s[i];
        uint32_t cp = c;
        size_t len = 1;
        if (c >= 0xF0)                               { cp = c & 0x07u; len = 4; }
        else if (c >= 0xE0)                          { cp = c & 0x0Fu; len = 3; }
        else if (c >= 0xC0)                          { cp = c & 0x1Fu; len = 2; }
        if (i + len > s.size()) len = 1;
        for (size_t k = 1; k < len; ++k) cp = (cp << 6) | ((unsigned char) s[i + k] & 0x3Fu);
        out.push_back (cp);
        i += len;
    }
    return out;
}

// Folds one code point for searching: lower case, Turkish dotted / dotless i to 'i', and the Turkish (and common
// Western) accented letters to their base letter.
inline uint32_t foldCodePoint (uint32_t c)
{
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    switch (c)
    {
        case 0x130: case 0x131: case 0xCC: case 0xCD: case 0xCE: case 0xCF: case 0xEC: case 0xED: case 0xEE: case 0xEF: return 'i';
        case 0x15E: case 0x15F: case 0x160: case 0x161: return 's';
        case 0x11E: case 0x11F: return 'g';
        case 0xDC: case 0xFC: case 0xD9: case 0xDA: case 0xDB: case 0xF9: case 0xFA: case 0xFB: return 'u';
        case 0xD6: case 0xF6: case 0xD2: case 0xD3: case 0xD4: case 0xF2: case 0xF3: case 0xF4: return 'o';
        case 0xC7: case 0xE7: return 'c';
        case 0xC0: case 0xC1: case 0xC2: case 0xC4: case 0xE0: case 0xE1: case 0xE2: case 0xE4: return 'a';
        case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xE8: case 0xE9: case 0xEA: case 0xEB: return 'e';
        default: break;
    }
    return c;
}

// folded text: ASCII where possible (other code points pass through, UTF-8 encoded again)
inline std::string foldText (const std::string& utf8)
{
    std::string out;
    out.reserve (utf8.size());
    for (uint32_t c : decodeUtf8 (utf8))
    {
        c = foldCodePoint (c);
        if (c < 0x80) out.push_back ((char) c);
        else if (c < 0x800) { out.push_back ((char) (0xC0 | (c >> 6))); out.push_back ((char) (0x80 | (c & 0x3F))); }
        else if (c < 0x10000) { out.push_back ((char) (0xE0 | (c >> 12))); out.push_back ((char) (0x80 | ((c >> 6) & 0x3F))); out.push_back ((char) (0x80 | (c & 0x3F))); }
        else { out.push_back ((char) (0xF0 | (c >> 18))); out.push_back ((char) (0x80 | ((c >> 12) & 0x3F))); out.push_back ((char) (0x80 | ((c >> 6) & 0x3F))); out.push_back ((char) (0x80 | (c & 0x3F))); }
    }
    return out;
}

inline std::vector<std::string> splitWords (const std::string& s)
{
    std::vector<std::string> w;
    std::string cur;
    for (char ch : s)
    {
        if (ch == ' ' || ch == '\t' || ch == ',' || ch == '/' || ch == '\n') { if (! cur.empty()) { w.push_back (cur); cur.clear(); } }
        else cur.push_back (ch);
    }
    if (! cur.empty()) w.push_back (cur);
    return w;
}

// every word of the (unfolded) query has to appear in the folded haystack
inline bool matchesQuery (const std::string& foldedHaystack, const std::string& query)
{
    for (const auto& word : splitWords (foldText (query)))
        if (foldedHaystack.find (word) == std::string::npos) return false;
    return true;
}

// tags are stored as one space-separated string of ids
inline bool hasTag (const char* tags, const char* tag)
{
    if (tags == nullptr || tag == nullptr || *tag == 0) return false;
    const size_t n = std::strlen (tag);
    for (const char* p = tags; *p != 0;)
    {
        while (*p == ' ') ++p;
        const char* e = p;
        while (*e != 0 && *e != ' ') ++e;
        if ((size_t) (e - p) == n && std::strncmp (p, tag, n) == 0) return true;
        p = e;
    }
    return false;
}

inline const char* labelFor (const std::vector<LabelInfo>& list, const std::string& id)
{
    for (const auto& l : list) if (id == l.id) return l.label;
    return nullptr;
}

// the text a preset is found by: name, category (id and label), tags (ids and labels), description
inline std::string presetHaystack (const char* name, const char* category, const char* tags, const char* desc)
{
    std::string h = std::string (name ? name : "") + " | " + (category ? category : "");
    if (category != nullptr)
        if (const char* l = labelFor (presetCategories(), category)) h += std::string (" ") + l;
    for (const auto& t : splitWords (tags ? tags : ""))
    {
        h += " " + t;
        if (const char* l = labelFor (genreTags(), t)) h += std::string (" ") + l;
        if (const char* l = labelFor (characterTags(), t)) h += std::string (" ") + l;
    }
    h += std::string (" | ") + (desc ? desc : "");
    return foldText (h);
}

} // namespace vsynth
