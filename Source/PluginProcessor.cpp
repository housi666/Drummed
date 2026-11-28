// Drummed v0.0.3.1 · Build 25 · 2026-11-28 · Pre-Alpha
#include "PluginProcessor.h"
#include "PluginEditor.h"

DrummedProcessor::DrummedProcessor()
    : AudioProcessor (BusesProperties())
{
}

void DrummedProcessor::flushNoteOffs (juce::MidiBuffer& midi, int sampleOffset)
{
    for (int i = 0; i < numPending; ++i)
        midi.addEvent (juce::MidiMessage::noteOff (Drummed::outputChannel, pending[(size_t) i].note), sampleOffset);
    numPending = 0;
}

void DrummedProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // Transport und Tempo von der DAW abfragen (im Standalone gibt es keinen Host-Transport)
    bool known = false, playing = false, hasPpq = false;
    double bpm = 0.0, ppq = 0.0;
    if (auto* hostPlayHead = getPlayHead())
    {
        if (auto pos = hostPlayHead->getPosition())
        {
            known = true;
            if (auto b = pos->getBpm())
            {
                bpm = *b;
                transport.bpm.store (bpm);
            }
            if (auto p = pos->getPpqPosition())
            {
                ppq = *p;
                hasPpq = true;
                transport.ppq.store (ppq);
            }
            if (auto bar = pos->getPpqPositionOfLastBarStart())
                transport.barStartPpq.store (*bar);
            if (auto sig = pos->getTimeSignature())
            {
                transport.sigNum.store (juce::jmax (1, sig->numerator));
                transport.sigDen.store (juce::jmax (1, sig->denominator));
            }
            playing = pos->getIsPlaying();
            transport.playing.store (playing);
            transport.recording.store (pos->getIsRecording());
        }
    }
    transport.known.store (known);

    // Eingehendes MIDI bleibt im Puffer und wird so unveraendert weitergereicht.

    // Transport gestoppt: noch klingende Noten beenden
    if (wasPlaying && ! playing)
        flushNoteOffs (midi, 0);
    wasPlaying = playing;

    // Noten des Grid-Editors im Takt ausgeben
    if (playing && hasPpq && bpm > 0.0 && numSamples > 0)
    {
        const double ppqPerSample = bpm / 60.0 / sampleRate;
        const double ppqEnd = ppq + (double) numSamples * ppqPerSample;

        // Sprung (Loop, Klick in die Zeitleiste): offene Noten vorher beenden
        if (expectedPpq >= 0.0 && std::abs (ppq - expectedPpq) > ppqPerSample * 4.0)
            flushNoteOffs (midi, 0);
        expectedPpq = ppqEnd;

        const int noteLength = juce::jmax (1, (int) (0.06 * sampleRate));   // 60 ms, Drum-Plugins spielen One-Shots
        pattern.forEachInRange (ppq, ppqEnd, [&] (const Drummed::Note& n)
        {
            if (n.lane < 0 || n.lane >= Drummed::numLanes())
                return;
            const int note = Drummed::laneDefs()[(size_t) n.lane].note;
            const int offset = juce::jlimit (0, numSamples - 1, (int) ((n.ppq - ppq) / ppqPerSample));
            midi.addEvent (juce::MidiMessage::noteOn (Drummed::outputChannel, note, (juce::uint8) juce::jlimit (1, 127, n.velocity)), offset);
            transport.notesOut.fetch_add (1);
            if (numPending < (int) pending.size())
                pending[(size_t) numPending++] = { note, offset + noteLength };
        });
    }
    else
    {
        expectedPpq = -1.0;
    }

    // Faellige Note-Offs ausgeben
    for (int i = 0; i < numPending;)
    {
        auto& p = pending[(size_t) i];
        if (p.samplesLeft < numSamples)
        {
            midi.addEvent (juce::MidiMessage::noteOff (Drummed::outputChannel, p.note), juce::jmax (0, p.samplesLeft));
            p = pending[(size_t) --numPending];
        }
        else
        {
            p.samplesLeft -= numSamples;
            ++i;
        }
    }
}

juce::AudioProcessorEditor* DrummedProcessor::createEditor()
{
    return new DrummedEditor (*this);
}

// Im Reaper-Projekt gespeicherter Zustand: alle Noten mit Lane-Schluessel, Position (Viertel) und Velocity
void DrummedProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement xml ("DrummedState");
    xml.setAttribute ("format", 2);
    auto* notesXml = xml.createNewChildElement ("Notes");
    for (const auto& n : pattern.get())
    {
        auto* e = notesXml->createNewChildElement ("N");
        e->setAttribute ("l", Drummed::laneDefs()[(size_t) n.lane].id);
        e->setAttribute ("p", n.ppq);
        e->setAttribute ("v", n.velocity);
    }
    copyXmlToBinary (xml, destData);
}

void DrummedProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName ("DrummedState"))
        return;

    std::vector<Drummed::Note> notes;
    if (auto* notesXml = xml->getChildByName ("Notes"))
        for (auto* e : notesXml->getChildIterator())
        {
            const int lane = Drummed::laneIndexForId (e->getStringAttribute ("l"));
            if (lane < 0)
                continue;                                    // unbekannte Lane (neuere Version): auslassen
            notes.push_back ({ lane, juce::jmax (0.0, e->getDoubleAttribute ("p")), juce::jlimit (1, 127, e->getIntAttribute ("v", 100)) });
        }
    pattern.set (std::move (notes));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrummedProcessor();
}
