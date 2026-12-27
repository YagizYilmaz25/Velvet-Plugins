#pragma once
// Velvet Hub – the system title bar in the hub's own near-black, so the window reads as one surface.
#include <juce_gui_basics/juce_gui_basics.h>

namespace hubui
{
#if JUCE_MAC
void blendTitleBar (juce::ComponentPeer& peer, juce::Colour background);   // HubChrome.mm
#elif JUCE_WINDOWS
inline void blendTitleBar (juce::ComponentPeer& peer, juce::Colour c)
{
    // Asked for at run time: older Windows versions simply ignore what they do not know.
    using Fn = HRESULT (WINAPI*) (HWND, DWORD, LPCVOID, DWORD);
    if (auto dwm = LoadLibraryW (L"dwmapi.dll"))
    {
        if (auto set = reinterpret_cast<Fn> (reinterpret_cast<void*> (GetProcAddress (dwm, "DwmSetWindowAttribute"))))
        {
            const auto hwnd = static_cast<HWND> (peer.getNativeHandle());
            const BOOL dark = TRUE;
            if (FAILED (set (hwnd, 20, &dark, sizeof (dark)))) set (hwnd, 19, &dark, sizeof (dark));             // DWMWA_USE_IMMERSIVE_DARK_MODE
            const DWORD rgb = (DWORD) c.getRed() | ((DWORD) c.getGreen() << 8) | ((DWORD) c.getBlue() << 16);
            set (hwnd, 35, &rgb, sizeof (rgb));                                                                  // DWMWA_CAPTION_COLOR (Windows 11)
            set (hwnd, 34, &rgb, sizeof (rgb));                                                                  // DWMWA_BORDER_COLOR
        }
        FreeLibrary (dwm);
    }
}
#else
inline void blendTitleBar (juce::ComponentPeer&, juce::Colour) {}
#endif
} // namespace hubui
