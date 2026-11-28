// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
// MIDI-Effekt: liest den Transport von Reaper und reicht MIDI unveraendert weiter.
// Der Grid-Editor mit eigener MIDI-Ausgabe folgt im naechsten Schritt (RoadMap Pre-Alpha).
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

class DrummedProcessor : public juce::AudioProcessor
{
public:
    DrummedProcessor();
    ~DrummedProcessor() override = default;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Transport des Hosts fuer die Anzeige (vom Audio-Thread geschrieben, vom Editor gelesen)
    struct Transport
    {
        std::atomic<double> bpm { 0.0 };          // 0 = unbekannt
        std::atomic<double> ppq { 0.0 };          // Position in Vierteln
        std::atomic<double> barStartPpq { 0.0 };  // Beginn des aktuellen Takts in Vierteln
        std::atomic<int>    sigNum { 4 }, sigDen { 4 };
        std::atomic<bool>   playing { false }, recording { false }, known { false };
    };
    Transport transport;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrummedProcessor)
};
