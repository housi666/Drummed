// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
#include "PluginProcessor.h"
#include "PluginEditor.h"

DrummedProcessor::DrummedProcessor()
    : AudioProcessor (BusesProperties())
{
}

void DrummedProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    buffer.clear();

    // Transport und Tempo von der DAW abfragen (im Standalone gibt es keinen Playhead)
    bool known = false;
    if (auto* hostPlayHead = getPlayHead())
    {
        if (auto pos = hostPlayHead->getPosition())
        {
            known = true;
            if (auto bpm = pos->getBpm())
                transport.bpm.store (*bpm);
            if (auto ppq = pos->getPpqPosition())
                transport.ppq.store (*ppq);
            if (auto bar = pos->getPpqPositionOfLastBarStart())
                transport.barStartPpq.store (*bar);
            if (auto sig = pos->getTimeSignature())
            {
                transport.sigNum.store (juce::jmax (1, sig->numerator));
                transport.sigDen.store (juce::jmax (1, sig->denominator));
            }
            transport.playing.store (pos->getIsPlaying());
            transport.recording.store (pos->getIsRecording());
        }
    }
    transport.known.store (known);

    // MIDI vom Eingang wird unveraendert weitergereicht (Puffer bleibt stehen).
}

juce::AudioProcessorEditor* DrummedProcessor::createEditor()
{
    return new DrummedEditor (*this);
}

void DrummedProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Im Reaper-Projekt gespeicherter Zustand. Noch leer: Noten, Lanes und Song-Track folgen mit dem Grid-Editor.
    juce::XmlElement xml ("DrummedState");
    xml.setAttribute ("format", 1);
    copyXmlToBinary (xml, destData);
}

void DrummedProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName ("DrummedState"))
        {
            // noch nichts zu laden
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrummedProcessor();
}
