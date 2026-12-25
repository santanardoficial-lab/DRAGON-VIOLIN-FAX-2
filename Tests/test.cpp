#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    std::vector<std::vector<float>> results; int fails = 0;
    for (int i = 0; i < 24; ++i) {
        p->setCurrentProgram (i); p->prepareToPlay (44100, 512);
        std::vector<float> all; float peak = 0; bool bad = false;
        for (int b = 0; b < 350; ++b) {
            juce::AudioBuffer<float> a (2, 512); juce::MidiBuffer m;
            if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 0);
            if (b == 170) m.addEvent (juce::MidiMessage::noteOff (1, 67), 0);
            p->processBlock (a, m);
            for (int n = 0; n < 512; ++n) { float v = a.getSample (0, n); bad |= ! std::isfinite (v); peak = std::max (peak, std::abs (v)); all.push_back (v); }
        }
        float closest = 1.0e9f;
        for (auto& o : results) { double d = 0, e = 0; for (size_t n = 0; n < all.size(); ++n) { d += std::pow (all[n] - o[n], 2); e += all[n] * all[n]; } closest = std::min (closest, float (d / (e + 1e-9))); }
        results.push_back (all);
        const bool ok = ! bad && peak > .02f && peak <= 1 && closest > .05f;
        fails += ! ok;
        std::cout << (ok ? "OK    " : "FALLO ") << p->getProgramName (i) << "  pico=" << peak << std::endl;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds());
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile ("ui.png");
    f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << "fallos: " << fails << std::endl;
    return fails;
}
