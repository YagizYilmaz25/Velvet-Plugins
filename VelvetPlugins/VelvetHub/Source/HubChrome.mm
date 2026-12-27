// Velvet Hub – macOS title bar: transparent, dark, same colour as the window.
#import <Cocoa/Cocoa.h>
#include "HubChrome.h"

namespace hubui
{
void blendTitleBar (juce::ComponentPeer& peer, juce::Colour c)
{
    NSView* view = (__bridge NSView*) peer.getNativeHandle();
    NSWindow* window = [view window];
    if (window == nil) return;
    window.titlebarAppearsTransparent = YES;
    window.titleVisibility = NSWindowTitleHidden;
    window.backgroundColor = [NSColor colorWithSRGBRed: c.getFloatRed() green: c.getFloatGreen() blue: c.getFloatBlue() alpha: 1.0];
    if (@available (macOS 10.14, *)) window.appearance = [NSAppearance appearanceNamed: NSAppearanceNameDarkAqua];
}
}
