// Velvet Magma: renders the editor to a PNG without a host window (developer tool, not shipped).
// Usage: velvet808_snapshot <out.png> [program] [page 0|1] [scale]
// The plugin sources are compiled straight into this app, so the editor's real paint code is captured
// (a hosted VST3 editor lives in a native child window that an offscreen snapshot cannot see).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    if (argc < 2) { std::cerr << "usage: velvet808_snapshot out.png [program] [page] [scale]\n"; return 1; }
    juce::ScopedJuceInitialiser_GUI gui;
    const int program = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
    const int page = argc > 3 ? juce::String (argv[3]).getIntValue() : 0;
    const float scale = argc > 4 ? juce::String (argv[4]).getFloatValue() : 1.0f;

    std::unique_ptr<Velvet808AudioProcessor> proc (dynamic_cast<Velvet808AudioProcessor*> (createPluginFilter()));
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    proc->setCurrentProgram (program);

    juce::AudioBuffer<float> buf (2, 512);
    auto block = [&] (int index)
    {
        juce::MidiBuffer midi;
        // a slide: C1 held, G1 overlapping (legato), back to C1
        if (index == 0)  midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 110), 0);
        if (index == 30) midi.addEvent (juce::MidiMessage::noteOn (1, 43, (juce::uint8) 110), 0);
        if (index == 60) midi.addEvent (juce::MidiMessage::noteOff (1, 43), 0);
        proc->processBlock (buf, midi);
    };

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditorIfNeeded());
    if (auto* e = dynamic_cast<Velvet808AudioProcessorEditor*> (ed.get())) e->showPage (page);
    ed->setSize (Velvet808Panel::kWidth, Velvet808Panel::kHeight);
    for (int i = 0; i < 75; ++i)
    {
        block (i);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (12);
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, os);
    std::cout << "editor " << ed->getWidth() << "x" << ed->getHeight() << " program " << program << " ("
              << proc->getProgramName (program) << "), page " << page << " -> " << f.getFullPathName() << "\n";
    proc->editorBeingDeleted (ed.get());
    ed.reset();
    return 0;
}
