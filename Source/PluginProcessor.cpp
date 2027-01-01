// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
#include "PluginProcessor.h"
#include "PluginEditor.h"

DrummedProcessor::DrummedProcessor()
    : AudioProcessor (BusesProperties())
{
    resetLaneNotes();
    previewQueue.reserve (64);
    Drummed::Diag::log ("Drummed " + juce::String (DRUMMED_VERSION) + " Build " + juce::String (DRUMMED_BUILD) + " geladen ("
                        + juce::String (juce::AudioProcessor::getWrapperTypeDescription (wrapperType)) + ")");
}

void DrummedProcessor::resetLaneNotes()
{
    for (int t = 0; t < Drummed::numTargets(); ++t)
        if (! Drummed::targetCustom (t))                                   // eigene Mappings nie zuruecksetzen
            for (int i = 0; i < Drummed::numLanes(); ++i)
                setNoteForLane (i, Drummed::defaultNote (i, t), t);
}

void DrummedProcessor::previewNote (int note, int velocity)
{
    const juce::SpinLock::ScopedLockType l (previewLock);
    if (previewQueue.size() < 64)
        previewQueue.push_back ({ juce::jlimit (0, 127, note), juce::jlimit (1, 127, velocity) });
}

bool DrummedProcessor::startPatternPreview (const juce::String& key, std::vector<Drummed::Note> notes, double lengthPpq)
{
    if (transport.playing.load())
        return false;
    loopKey = key;
    {
        const juce::SpinLock::ScopedLockType l (previewLock);
        loopNotes.swap (notes);                              // der alte Speicher wird erst nach dem Sperren freigegeben
        loopLen = juce::jmax (0.25, lengthPpq);
        loopPos = 0.0;
        loopShown.store (0.0);
    }
    loopOn.store (true);
    return true;
}

void DrummedProcessor::updatePatternPreview (std::vector<Drummed::Note> notes, double lengthPpq)
{
    const juce::SpinLock::ScopedLockType l (previewLock);
    loopNotes.swap (notes);
    loopLen = juce::jmax (0.25, lengthPpq);
    loopPos = std::fmod (loopPos, loopLen);
}

// Ein Block der Pattern-Vorschau (Audio-Thread, previewLock ist gesperrt): Tempo vom Host, ohne Host 120 BPM
void DrummedProcessor::renderPatternPreview (juce::MidiBuffer& midi, int numSamples)
{
    const double hostBpm = transport.bpm.load();
    const double perSample = (hostBpm > 0.0 ? hostBpm : 120.0) / 60.0 / sampleRate;
    const int noteLength = juce::jmax (1, (int) (0.06 * sampleRate));
    loopShown.store (loopPos);
    double done = 0.0;                                       // schon ausgegebene Viertel dieses Blocks
    const double total = (double) numSamples * perSample;
    while (done < total - 1e-12)
    {
        const double step = juce::jmin (total - done, loopLen - loopPos);
        for (const auto& n : loopNotes)
        {
            if (n.ppq < loopPos || n.ppq >= loopPos + step || n.lane < 0 || n.lane >= Drummed::numLanes())
                continue;
            const int note = noteForLane (n.lane);
            if (note < 0)
                continue;                                    // Schlag gibt es im Ziel-Plugin nicht
            const int offset = juce::jlimit (0, numSamples - 1, (int) ((done + n.ppq - loopPos) / perSample));
            midi.addEvent (juce::MidiMessage::noteOn (Drummed::outputChannel, note, (juce::uint8) juce::jlimit (1, 127, n.velocity)), offset);
            transport.notesOut.fetch_add (1);
            if (numPending < (int) pending.size())
                pending[(size_t) numPending++] = { note, offset + noteLength };
        }
        done += step;
        loopPos += step;
        if (loopPos >= loopLen - 1e-9)
            loopPos = 0.0;
    }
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
    const bool diag = Drummed::Diag::enabled();
    const double diagStart = diag ? Drummed::Diag::now() : 0.0;
    if (diag)
    {
        if (diagLastBlock > 0.0 && diagStart - diagLastBlock > diagMaxGapMs.load())
            diagMaxGapMs.store (diagStart - diagLastBlock);
        diagLastBlock = diagStart;
        diagBlockLenMs.store (1000.0 * numSamples / juce::jmax (1.0, getSampleRate()));
    }
    struct DiagEnd
    {
        DrummedProcessor& p; bool on; double start;
        ~DiagEnd()
        {
            if (! on) return;
            const double d = Drummed::Diag::now() - start;
            if (d > p.diagMaxBlockMs.load()) p.diagMaxBlockMs.store (d);
            p.diagBlocks.fetch_add (1);
        }
    } diagEnd { *this, diag, diagStart };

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
            transport.looping.store (pos->getIsLooping());
        }
    }
    transport.known.store (known);

    // Eingehendes MIDI bleibt im Puffer und wird so unveraendert weitergereicht.

    // Transport gestoppt: noch klingende Noten beenden
    if (wasPlaying && ! playing)
        flushNoteOffs (midi, 0);
    wasPlaying = playing;

    // Host aus (Knopf R): keine Noten ausgeben, klingende beenden
    const bool on = hostOn.load();
    if (wasOn && ! on)
        flushNoteOffs (midi, 0);
    wasOn = on;

    // Noten des Grid-Editors im Takt ausgeben
    if (on && playing && hasPpq && bpm > 0.0 && numSamples > 0)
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
            const int note = noteForLane (n.lane);
            if (note < 0)
                return;                                                  // Schlag gibt es im Ziel-Plugin nicht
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

    // Der Host spielt: Pattern-Vorschau beenden, damit nicht beides zusammen klingt (Build 96)
    if (playing)
        loopOn.store (false);

    // Vorhoeren (Klick auf eine Lane): sofort ausgeben, Note-Off nach 60 ms
    {
        const juce::SpinLock::ScopedTryLockType l (previewLock);
        if (l.isLocked() && loopOn.load() && numSamples > 0)
            renderPatternPreview (midi, numSamples);
        if (l.isLocked() && ! previewQueue.empty())
        {
            const int noteLength = juce::jmax (1, (int) (0.06 * sampleRate));
            for (const auto& pn : previewQueue)
            {
                midi.addEvent (juce::MidiMessage::noteOn (Drummed::outputChannel, pn.first, (juce::uint8) pn.second), 0);
                transport.notesOut.fetch_add (1);
                if (numPending < (int) pending.size())
                    pending[(size_t) numPending++] = { pn.first, noteLength };
            }
            previewQueue.clear();
        }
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

// Im Reaper-Projekt gespeicherter Zustand: alle Noten mit Lane-Schluessel, Position (Viertel) und Velocity,
// dazu Hauptnote je Lane, Reihenfolge der Gruppen und zugeklappte Gruppen
void DrummedProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const double diagStart = Drummed::Diag::now();
    juce::XmlElement xml ("DrummedState");
    xml.setAttribute ("format", 3);
    xml.setAttribute ("groupOrder", layout.orderToString());
    xml.setAttribute ("collapsed", layout.collapsedToString());
    xml.setAttribute ("laneOrder", layout.laneOrderToString());
    xml.setAttribute ("shownLanes", layout.shownToString());               // eingeblendete Lanes (seit Build 41)
    xml.setAttribute ("shownVer", 2);                                       // 2 = ab Build 42 (Standard: alle Lanes)
    xml.setAttribute ("laneH", (double) layout.laneH);                      // Hoehen-Zoom der Lanes (Build 68)
    xml.setAttribute ("hostOn", hostOn.load());
    xml.setAttribute ("target", Drummed::targetDef (target.load()).key);   // "ezd3", "mtpower" oder Schluessel aus DrumMaps.json
    if (Drummed::targetCustom (target.load()))                              // Kopie des eigenen Mappings (fuer andere Rechner)
        xml.createNewChildElement ("UserMap")->addTextElement (Drummed::MappingRegistry::get().toJson (target.load()));
    auto* lanesXml = xml.createNewChildElement ("Lanes");
    for (int i = 0; i < Drummed::numLanes(); ++i)
    {
        auto* e = lanesXml->createNewChildElement ("L");
        e->setAttribute ("id", Drummed::laneDefs()[(size_t) i].id);
        e->setAttribute ("note", noteForLane (i, Drummed::targetEzd3));        // -1 = keine Ausgabe
        e->setAttribute ("noteMt", noteForLane (i, Drummed::targetMtPower));
        for (int t = 2; t < Drummed::numTargets(); ++t)                       // weitere Ziele nur, wenn von Hand geaendert
            if (noteForLane (i, t) != Drummed::defaultNote (i, t))
                e->setAttribute ("n_" + Drummed::targetDef (t).key, noteForLane (i, t));
        if (laneNames[(size_t) i].isNotEmpty())
            e->setAttribute ("name", laneNames[(size_t) i]);
    }
    auto* groupsXml = xml.createNewChildElement ("Groups");
    for (int g = 0; g < Drummed::numGroups(); ++g)
        if (groupNames[(size_t) g].isNotEmpty())
        {
            auto* e = groupsXml->createNewChildElement ("G");
            e->setAttribute ("index", g);
            e->setAttribute ("name", groupNames[(size_t) g]);
        }
    auto* notesXml = xml.createNewChildElement ("Notes");
    for (const auto& n : pattern.get())
    {
        auto* e = notesXml->createNewChildElement ("N");
        e->setAttribute ("l", Drummed::laneDefs()[(size_t) n.lane].id);
        e->setAttribute ("p", n.ppq);
        e->setAttribute ("v", n.velocity);
    }
    auto* songXml = xml.createNewChildElement ("Song");                    // Songteile (seit Build 61)
    for (const auto& p : song.get())
    {
        auto* e = songXml->createNewChildElement ("P");
        e->setAttribute ("s", p.start);
        e->setAttribute ("len", p.length);
        e->setAttribute ("name", p.name);
        e->setAttribute ("pattern", p.patternKey);
        e->setAttribute ("plen", p.patternLen);
    }
    auto* ppXml = xml.createNewChildElement ("ProjectPatterns");          // Patterns dieses Projekts (Liste rechts, Build 74)
    for (const auto& k : projectPatterns)
        ppXml->createNewChildElement ("P")->setAttribute ("key", k);
    copyXmlToBinary (xml, destData);
    if (Drummed::Diag::enabled())
        Drummed::Diag::log ("Zustand gespeichert (Host fragt ab): " + Drummed::Diag::ms (Drummed::Diag::now() - diagStart)
                            + ", " + juce::String ((int) destData.getSize() / 1024) + " KB, " + juce::String (notesXml->getNumChildElements()) + " Noten");
}

void DrummedProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    Drummed::Diag::log ("Zustand geladen: " + juce::String (sizeInBytes / 1024) + " KB");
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

    std::vector<Drummed::SongPart> parts;                                  // Songteile (fehlen vor Build 61)
    if (auto* songXml = xml->getChildByName ("Song"))
        for (auto* e : songXml->getChildIterator())
        {
            Drummed::SongPart p;
            p.start = juce::jmax (0.0, e->getDoubleAttribute ("s"));
            p.length = juce::jmax (0.25, e->getDoubleAttribute ("len", 4.0));
            p.name = e->getStringAttribute ("name");
            p.patternKey = e->getStringAttribute ("pattern");
            p.patternLen = juce::jmax (0.25, e->getDoubleAttribute ("plen", p.length));
            parts.push_back (p);
        }
    song.set (std::move (parts));
    projectPatterns.clear();
    if (auto* ppXml = xml->getChildByName ("ProjectPatterns"))
        for (auto* e : ppXml->getChildIterator())
            projectPatterns.addIfNotAlreadyThere (e->getStringAttribute ("key"));

    // Hauptnoten je Lane (aeltere Projekte ohne Eintrag: Standardnote)
    resetLaneNotes();
    for (auto& n : laneNames)  n = {};
    for (auto& n : groupNames) n = {};
    if (auto* lanesXml = xml->getChildByName ("Lanes"))
        for (auto* e : lanesXml->getChildIterator())
        {
            const int lane = Drummed::laneIndexForId (e->getStringAttribute ("id"));
            if (lane >= 0)
            {
                setNoteForLane (lane, e->getIntAttribute ("note", Drummed::defaultNote (lane, Drummed::targetEzd3)), Drummed::targetEzd3);
                setNoteForLane (lane, e->getIntAttribute ("noteMt", Drummed::defaultNote (lane, Drummed::targetMtPower)), Drummed::targetMtPower);
                for (int t = 2; t < Drummed::numTargets(); ++t)
                    if (! Drummed::targetCustom (t))
                        setNoteForLane (lane, e->getIntAttribute ("n_" + Drummed::targetDef (t).key, Drummed::defaultNote (lane, t)), t);
                laneNames[(size_t) lane] = e->getStringAttribute ("name").trim();
            }
        }
    if (auto* groupsXml = xml->getChildByName ("Groups"))
        for (auto* e : groupsXml->getChildIterator())
        {
            const int g = e->getIntAttribute ("index", -1);
            if (g >= 0 && g < Drummed::numGroups())
                groupNames[(size_t) g] = e->getStringAttribute ("name").trim();
        }

    layout.laneH = juce::jlimit (Drummed::LaneLayout::minLaneH, Drummed::LaneLayout::maxLaneH, (float) xml->getDoubleAttribute ("laneH", Drummed::laneRowH));
    layout.fromStrings (xml->getStringAttribute ("groupOrder"), xml->getStringAttribute ("collapsed"));
    layout.laneOrderFromString (xml->getStringAttribute ("laneOrder"));
    // Fenster Instrumente entfernt (Housi 13.12.2026): immer alle Lanes eingeblendet, ausgeblendet wird nur noch
    // ueber "Aus" im eigenen Mapping (LaneLayout::mapOff). Gespeicherte Auswahl (shownLanes) wird nicht mehr gelesen.
    layout.setAllShown();
    layout.showLanesWithNotes (pattern.get());                             // Lanes mit Noten immer sichtbar
    hostOn.store (xml->getBoolAttribute ("hostOn", true));
    // Eigenes Mapping: fehlt es hier (anderer Rechner, geloescht), wird die Kopie aus dem Projekt uebernommen und global
    // gespeichert. Gibt es den Schluessel schon, gilt das globale Mapping.
    const auto targetKey = xml->getStringAttribute ("target", "ezd3");
    if (auto* um = xml->getChildByName ("UserMap"))
        if (Drummed::MappingRegistry::get().indexForKey (targetKey) < 0)
        {
            const auto json = um->getAllSubText();
            if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
                && juce::MessageManager::getInstance()->isThisTheMessageThread())
                Drummed::MappingRegistry::get().addFromJson (json, true);
            else
                juce::MessageManager::callAsync ([this, json, targetKey]
                {
                    if (Drummed::MappingRegistry::get().addFromJson (json, true) >= 0)
                        target.store (Drummed::targetIndexForKey (targetKey));
                });
        }
    target.store (Drummed::targetIndexForKey (targetKey));
    layoutVersion.fetch_add (1);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrummedProcessor();
}
