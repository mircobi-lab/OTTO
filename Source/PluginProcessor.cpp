#include "PluginProcessor.h"
#include "PluginEditor.h"

OttoProcessor::OttoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "OTTO", otto::createLayout()),
      cache (params)
{
    rebuildProgramList();
    cache.write (programs.front());
}

void OttoProcessor::rebuildProgramList()
{
    programs = otto::factoryPresets();
    numFactoryPresets = (int) programs.size();
    for (auto& p : otto::readDx7Bank (userBank)) programs.push_back (p);
}

void OttoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    mono.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };
    chorus.prepare (spec);
    chorus.setRate (0.6f); chorus.setDepth (0.3f); chorus.setCentreDelay (9.f); chorus.setFeedback (0.1f);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    limiter.prepare (sampleRate);
    setLatencySamples (limiter.latency());
}

bool OttoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void OttoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    if ((int) mono.size() < n) mono.resize ((size_t) n);   // solo se la DAW manda blocchi piu' grandi del previsto

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    const auto patch = cache.read();
    engine.setPatch (patch);
    if (panicRequested.exchange (false)) { engine.panic(); reverb.reset(); chorus.reset(); limiter.reset(); }

    int done = 0;
    auto renderTo = [&] (int until)
    {
        if (until > done) { engine.render (mono.data() + done, until - done); done = until; }
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isSustainPedalOn()) engine.sustain (true);
        else if (m.isSustainPedalOff()) engine.sustain (false);
        else if (m.isController() && m.getControllerNumber() == 1) engine.modWheel (m.getControllerValue() / 127.f);
        else if (m.isAllSoundOff() || m.isAllNotesOff()) engine.panic();
        else if (m.isProgramChange()) { pendingProgram = m.getProgramChangeNumber(); triggerAsyncUpdate(); }
    }
    renderTo (n);
    voicesPlaying = engine.activeVoices();

    const float vol = patch.volume * patch.volume * 1.6f;
    for (int c = 0; c < 2; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) d[i] = mono[(size_t) i] * vol;
    }

    if (patch.chorus > 0.001f)
    {
        chorus.setMix (patch.chorus * 0.6f);
        juce::dsp::AudioBlock<float> block (buffer);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
    }
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.78f; rp.damping = 0.45f; rp.width = 1.f;
    rp.wetLevel = patch.reverb * 0.45f; rp.dryLevel = 1.f - patch.reverb * 0.25f;
    reverb.setParameters (rp);
    if (patch.reverb > 0.001f) reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    limiter.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    limiterGain = limiter.reduction();
}

void OttoProcessor::handleAsyncUpdate()
{
    const int p = pendingProgram.exchange (-1);
    if (p >= 0 && p < (int) programs.size()) setCurrentProgram (p);
}

void OttoProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= (int) programs.size()) return;
    current = index;
    cache.write (programs[(size_t) index]);
}

const juce::String OttoProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) programs.size()) return {};
    return (index < numFactoryPresets ? "" : "DX7 ") + juce::String (programs[(size_t) index].name);
}

juce::String OttoProcessor::loadDx7Bank (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return "FILE NON LEGGIBILE";
    if (otto::readDx7Bank (mb).empty()) return "NON E' UN BANCO DX7 DA 32 VOCI";
    userBank = mb;
    rebuildProgramList();
    setCurrentProgram (numFactoryPresets);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return {};
}

void OttoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    juce::XmlElement xml ("OTTO");
    xml.addChildElement (state.createXml().release());
    xml.setAttribute ("program", current);
    if (userBank.getSize() > 0) xml.setAttribute ("bank", userBank.toBase64Encoding());
    copyXmlToBinary (xml, dest);
}

void OttoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("OTTO")) return;
    juce::MemoryBlock mb;
    if (xml->hasAttribute ("bank") && mb.fromBase64Encoding (xml->getStringAttribute ("bank"))) userBank = mb;
    rebuildProgramList();
    current = juce::jlimit (0, (int) programs.size() - 1, xml->getIntAttribute ("program", 0));
    if (auto* p = xml->getChildByName (params.state.getType()))
    {
        params.replaceState (juce::ValueTree::fromXml (*p));
        // replaceState salta i parametri gia' "uguali" dopo l'arrotondamento (ON/OFF): li riallinea uno per uno
        for (auto* par : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par))
                if (auto* v = params.getRawParameterValue (rp->paramID))
                    rp->setValueNotifyingHost (rp->convertTo0to1 (v->load()));
    }
}

juce::AudioProcessorEditor* OttoProcessor::createEditor() { return new OttoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OttoProcessor(); }
