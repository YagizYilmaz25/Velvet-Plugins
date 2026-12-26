// Velvet Hale: renders the editor to a PNG without a host window (developer tool, not shipped).
// Usage: velvetlayer_snapshot <out.png> [program] [scale]
// The plugin sources are compiled into this app, so the editor's real paint code is captured
// (a hosted VST3 editor lives in a native child window that an offscreen snapshot cannot see).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    if (argc < 2) { std::cerr << "usage: velvetlayer_snapshot out.png [program] [scale]\n"; return 1; }
    juce::ScopedJuceInitialiser_GUI gui;
    const int program = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
    const float scale = argc > 3 ? juce::String (argv[3]).getFloatValue() : 1.0f;

    std::unique_ptr<VelvetLayerAudioProcessor> proc (dynamic_cast<VelvetLayerAudioProcessor*> (createPluginFilter()));
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    proc->setCurrentProgram (program);
    proc->prepareToPlay (48000.0, 512);

    // a sung-like melody (harmonic tones with vibrato) so the spectrum view has content
    juce::AudioBuffer<float> buf (2, 512);
    double ph = 0.0; long n = 0;
    auto block = [&]
    {
        static const int ks[] = { 60, 64, 67, 72 };
        for (int i = 0; i < 512; ++i, ++n)
        {
            const double t = (double) n / 48000.0;
            const int idx = (int) (t / 0.4) % 4;
            const double f = 440.0 * std::pow (2.0, (ks[idx] - 69) / 12.0) * (1.0 + 0.004 * std::sin (6.2832 * 5.5 * t));
            ph += f / 48000.0;
            double s = 0; for (int h = 1; h <= 8; ++h) s += std::sin (6.283185307 * ph * h) / (h * 1.3);
            buf.setSample (0, i, (float) (0.25 * s)); buf.setSample (1, i, (float) (0.25 * s));
        }
        juce::MidiBuffer midi;
        proc->processBlock (buf, midi);
    };

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditorIfNeeded());
    ed->setSize (juce::roundToInt (LayerPanel::kWidth * scale), juce::roundToInt (LayerPanel::kHeight * scale));
    for (int i = 0; i < 160; ++i)
    {
        block();
        if (i % 2 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, os);
    std::cout << "editor " << ed->getWidth() << "x" << ed->getHeight() << " program " << program << " ("
              << proc->getProgramName (program) << ") -> " << f.getFullPathName() << "\n";
    proc->editorBeingDeleted (ed.get());
    ed.reset();
    return 0;
}
