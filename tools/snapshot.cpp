// OTTO - immagine del pannello senza DAW, piu' la tavola dei 48 algoritmi.
// Uso: OTTOSnapshot <pannello.png> [preset] | --algoritmi <tavola.png> | --syx <banco.syx>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"
#include "../Source/AlgorithmChart.h"
#include "MBStudioLookAndFeel.h"

static void savePng (const juce::Image& img, const char* name)
{
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (name));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String (argv[1]) == "--algoritmi")
    {
        juce::Image img (juce::Image::RGB, 8 * 200, 6 * 200, true);
        juce::Graphics g (img);
        mbstudio::ui::paintChassis (g, img.getBounds());
        for (int a = 0; a < otto::numAlgorithms; ++a)
        {
            juce::Rectangle<float> cell ((float) (a % 8) * 200.f, (float) (a / 8) * 200.f, 200.f, 200.f);
            mbstudio::ui::paintRecess (g, cell.reduced (4));
            otto::paintAlgorithm (g, cell.reduced (12).withTrimmedTop (10), a, false, true, 0xFF, otto::algorithm (a).fbFrom ? 7 : -1);
        }
        savePng (img, argv[2]);
        return 0;
    }
    OttoProcessor proc;
    const double sr = 48000.0; const int block = 512;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);
    if (argc > 2 && juce::String (argv[1]) == "--syx")
    {
        auto err = proc.loadDx7Bank (juce::File (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2])));
        std::printf ("banco: %s, programmi %d\n", err.isEmpty() ? "ok" : err.toRawUTF8(), proc.getNumPrograms());
        for (int i = proc.numFactory(); i < proc.getNumPrograms(); ++i) std::printf ("  %s\n", proc.getProgramName (i).toRawUTF8());
        return 0;
    }
    if (argc > 1 && juce::String (argv[1]) == "--picco")   // accordo di 16 note su ogni preset: picco d'uscita in dBFS
    {
        juce::AudioBuffer<float> b (2, block);
        for (int pr = 0; pr < proc.numFactory(); ++pr)
        {
          for (int notes : { 1, 16 })
          {
            proc.setCurrentProgram (pr);
            proc.requestPanic();
            juce::MidiBuffer m;
            for (int k = 0; k < notes; ++k) m.addEvent (juce::MidiMessage::noteOn (1, 36 + k * 3, (juce::uint8) 127), k * 8);
            float pk = 0, gr = 1;
            for (int i = 0; i < (int) (2.0 * sr / block); ++i)
            {
                proc.processBlock (b, m); m.clear();
                pk = juce::jmax (pk, b.getMagnitude (0, 0, block), b.getMagnitude (1, 0, block));
                gr = juce::jmin (gr, proc.limiterGain.load());
            }
            juce::MidiBuffer off; off.addEvent (juce::MidiMessage::allNotesOff (1), 0); proc.processBlock (b, off);
            std::printf ("%-18s %2d note  picco %+6.1f dBFS  limitatore %5.1f dB\n", proc.getProgramName (pr).toRawUTF8(), notes,
                         juce::Decibels::gainToDecibels (pk), juce::Decibels::gainToDecibels (gr));
          }
        }
        return 0;
    }
    proc.setCurrentProgram (argc > 2 ? std::atoi (argv[2]) : 0);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
    for (int i = 0; i < 20; ++i) { proc.processBlock (buf, midi); midi.clear(); }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    savePng (ed->createComponentSnapshot (ed->getLocalBounds()), argc > 1 ? argv[1] : "otto.png");
    return 0;
}
