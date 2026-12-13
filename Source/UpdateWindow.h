// Drummed v0.0.12.10 · Build 71 · 2026-12-13 · Pre-Alpha
// Update-Fenster (Einstellung "automatisch pruefen", Knopf "Update suchen") und Download-Fenster.
// Aus RoutedMidi uebernommen. Regelwerk: neuestes GitHub-Release, nie automatisch laden oder installieren,
// SHA-256-Pruefung, "Installieren" erst nach geprueftem Download. Benutzerdaten in %APPDATA% bleiben.
// Seit Build 71 laedt der Browser (Abweichung vom Regelwerk, Housi 13.12.2026: Download im Plugin loest Windows-Sicherheit aus).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>
#include "Dialogs.h"
#include "Settings.h"
#include "UpdateChecker.h"
#include "Umlaut.h"

namespace Drummed
{
    // Download-Ordner des Benutzers (auch wenn verschoben): Registry "User Shell Folders", sonst %USERPROFILE%\Downloads
    inline juce::File downloadsFolder()
    {
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
       #if JUCE_WINDOWS
        auto v = juce::WindowsRegistry::getValue ("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\"
                                                  "User Shell Folders\\{374DE290-123F-4565-9164-39C4925E467B}");
        if (v.isNotEmpty())
        {
            v = v.replace ("%USERPROFILE%", home.getFullPathName(), true);
            const juce::File f (v);
            if (f.isDirectory())
                return f;
        }
       #endif
        return home.getChildFile ("Downloads");
    }

    // Update herunterladen ueber den Browser (seit Build 71). Laedt Drummed das Setup selbst (in Reaper), stuft
    // Windows-Sicherheit es als "Contebrew.A!ml" ein und sperrt die Datei danach ueberall (erlebt 13.12.2026, Build 68/69).
    // Darum laedt der Browser; Drummed sucht die Datei im Download-Ordner, prueft die SHA-256 und startet erst dann.
    class DownloadPanel : public DialogPanel, private juce::Timer
    {
    public:
        explicit DownloadPanel (const UpdateInfo& i) : info (i)
        {
            setSize (460, 270);
            styleTitle (title, "UPDATE " + info.latest + " HERUNTERLADEN");

            state.setFont (displayFont (28.0f));
            state.setColour (juce::Label::textColourId, accent);
            state.setJustificationType (juce::Justification::centred);

            status.setFont (interFont (13.0f));
            status.setColour (juce::Label::textColourId, dimCol);
            status.setJustificationType (juce::Justification::centred);

            closeButton.onClick = [this]
            {
                if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                    w->exitModalState (0);
            };
            installButton.onClick = [this]
            {
                if (! check (target))                                  // kurz vor dem Start nochmals pruefen
                    return;
                setStatus ("Installation gestartet - folge dem Installationsfenster", false);
                installButton.setEnabled (false);
                target.startAsProcess();
            };
            installButton.setEnabled (false);   // erst klickbar, wenn die Datei gefunden und geprueft ist
            browserButton.onClick = [this] { openBrowser(); };
            chooseButton.onClick = [this] { chooseFile(); };

            browserButton.setTooltip ("Startet den Download des Setups im Standard-Browser");
            chooseButton.setTooltip (de ("Setup von Hand w\xc3\xa4hlen, falls es nicht im Download-Ordner liegt"));
            installButton.setTooltip (de ("Startet das gepr\xc3\xbc" "fte Setup. Vorher Reaper speichern und schliessen."));

            for (auto* c : std::initializer_list<juce::Component*> { &title, &state, &status, &browserButton, &chooseButton, &installButton, &closeButton })
                addAndMakeVisible (c);

            if (info.sha256.isEmpty())
            {
                state.setText ("FEHLER", juce::dontSendNotification);
                setStatus (de ("Keine Pr\xc3\xbc" "fsumme im Release - Update auf GitHub von Hand laden."), true);
                return;
            }
            openBrowser();
            startTimerHz (2);
        }

        ~DownloadPanel() override { stopTimer(); }

        void resized() override
        {
            auto a = getLocalBounds().reduced (20);
            title.setBounds (a.removeFromTop (30));
            state.setBounds (a.removeFromTop (40));
            status.setBounds (a.removeFromTop (46));
            auto row2 = a.removeFromBottom (38);
            a.removeFromBottom (8);
            auto row1 = a.removeFromBottom (38);
            browserButton.setBounds (row1.removeFromLeft (row1.getWidth() / 2 - 4));
            row1.removeFromLeft (8);
            chooseButton.setBounds (row1);
            closeButton.setBounds (row2.removeFromRight (130));
            row2.removeFromRight (8);
            installButton.setBounds (row2);
        }

    private:
        void setStatus (const juce::String& text, bool error)
        {
            status.setColour (juce::Label::textColourId, error ? juce::Colour (0xffff4a4a) : dimCol);
            status.setText (text, juce::dontSendNotification);
        }

        void openBrowser()
        {
            juce::URL (info.downloadUrl).launchInDefaultBrowser();
            state.setText ("BROWSER", juce::dontSendNotification);
            setStatus (de ("Der Browser l\xc3\xa4" "dt ") + info.assetName
                         + de (" in den Download-Ordner. Drummed findet die Datei dort und pr\xc3\xbc" "ft sie."), false);
        }

        void chooseFile()
        {
            chooser = std::make_unique<juce::FileChooser> (de ("Setup w\xc3\xa4hlen"), downloadsFolder(), "*.exe");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe = juce::Component::SafePointer<DownloadPanel> (this)] (const juce::FileChooser& fc)
                                  {
                                      if (safe != nullptr && fc.getResult().existsAsFile())
                                          safe->check (fc.getResult());
                                  });
        }

        // Datei pruefen: Groesse und SHA-256 wie im Release. Gibt true zurueck, wenn sie passt (dann Installieren frei)
        bool check (const juce::File& f)
        {
            juce::FileInputStream fis (f);
            if (! f.existsAsFile() || ! fis.openedOk())
            {
                state.setText ("BLOCKIERT", juce::dontSendNotification);
                setStatus (de ("Datei l\xc3\xa4sst sich nicht lesen (Windows-Sicherheit?). Schutzverlauf pr\xc3\xbc" "fen."), true);
                installButton.setEnabled (false);
                return false;
            }
            const auto hash = juce::SHA256 (fis).toHexString();
            if (! hash.equalsIgnoreCase (info.sha256.trim()))
            {
                state.setText ("FALSCH", juce::dontSendNotification);
                setStatus (de ("Pr\xc3\xbc" "fsumme stimmt nicht: ") + f.getFileName() + de (" - nicht installieren."), true);
                installButton.setEnabled (false);
                return false;
            }
            stopTimer();
            target = f;
            state.setText (de ("GEPR\xc3\x9c" "FT"), juce::dontSendNotification);
            setStatus (f.getFileName() + de (" ist gepr\xc3\xbc" "ft. Vor der Installation Reaper speichern und schliessen."), false);
            installButton.setEnabled (true);
            closeButton.setButtonText ("Schliessen");
            return true;
        }

        // Download-Ordner beobachten: Datei mit dem Namen aus dem Release (auch "Name (1).exe"), fertig geladen (Groesse passt)
        void timerCallback() override
        {
            const auto base = info.assetName.upToLastOccurrenceOf (".", false, true);
            for (const auto& f : downloadsFolder().findChildFiles (juce::File::findFiles, false, base + "*.exe"))
            {
                if (info.size > 0 && f.getSize() != info.size)
                    continue;                                         // noch am Laden oder andere Datei
                const auto key = f.getFullPathName() + "|" + juce::String (f.getLastModificationTime().toMilliseconds());
                if (key == lastChecked)
                    continue;
                lastChecked = key;
                if (check (f))
                    return;
            }
        }

        UpdateInfo info;
        juce::File target;
        juce::String lastChecked;
        std::unique_ptr<juce::FileChooser> chooser;
        juce::Label title, state, status;
        DisplayButton browserButton { "Im Browser laden", colAusgabe };
        DisplayButton chooseButton { de ("Datei w\xc3\xa4hlen"), colInfo };
        DisplayButton installButton { "Installieren", colTransport };
        DisplayButton closeButton { "Abbrechen", colPinsel };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DownloadPanel)
    };

    // Ohne passende Setup-Datei im Release wird die Release-Seite im Browser geoeffnet
    inline void openDownloadWindow (const UpdateInfo& info)
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        if (info.downloadUrl.isEmpty())
        {
            juce::URL (info.url.isNotEmpty() ? info.url : releasesPage()).launchInDefaultBrowser();
            return;
        }
        openDialog (window, new DownloadPanel (info), "Update herunterladen", false, false);
    }

    // Update-Fenster: automatische Pruefung ein/aus, Update suchen, Herunterladen
    class UpdatePanel : public DialogPanel
    {
    public:
        UpdatePanel()
        {
            setSize (420, 330);
            styleTitle (title, "UPDATE");

            autoToggle.setClickingTogglesState (true);
            autoToggle.setToggleState (autoUpdateEnabled(), juce::dontSendNotification);
            refreshToggleText();
            autoToggle.onClick = [this]
            {
                setAutoUpdateEnabled (autoToggle.getToggleState());
                refreshToggleText();
            };

            hint.setText (de ("Automatisch: beim \xc3\x96" "ffnen wird nur gepr\xc3\xbc" "ft und unten links ein Hinweis gezeigt. "
                              "Es wird nie automatisch heruntergeladen oder installiert. Deine Einstellungen bleiben beim Update erhalten."),
                          juce::dontSendNotification);
            styleText (hint);

            current.setText ("Installiert: Version " + juce::String (DRUMMED_VERSION) + "  " + middot() + "  Build " + DRUMMED_BUILD,
                             juce::dontSendNotification);
            styleText (current);
            current.setColour (juce::Label::textColourId, textCol);

            result.setFont (interFont (13.0f, true));
            result.setColour (juce::Label::textColourId, textCol);

            checkButton.onClick = [this]
            {
                result.setText (de ("Pr\xc3\xbc" "fe auf Updates ..."), juce::dontSendNotification);
                downloadButton.setVisible (false);
                checker.start();
            };
            downloadButton.onClick = [this] { openDownloadWindow (lastInfo); };
            downloadButton.setVisible (false);

            checker.onResult = [safe = juce::Component::SafePointer<UpdatePanel> (this)] (UpdateInfo info)
            {
                if (safe == nullptr)
                    return;
                if (! info.ok)
                    safe->result.setText (info.error, juce::dontSendNotification);
                else if (info.newer)
                {
                    safe->lastInfo = info;
                    safe->result.setText ("Neue Version " + info.latest + de (" verf\xc3\xbcgbar"), juce::dontSendNotification);
                    safe->downloadButton.setVisible (true);
                }
                else
                    safe->result.setText ("Version " + juce::String (DRUMMED_VERSION) + " ist die neueste", juce::dontSendNotification);
            };

            for (auto* c : std::initializer_list<juce::Component*> { &title, &current, &autoToggle, &hint, &checkButton, &result, &downloadButton })
                addAndMakeVisible (c);
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (20);
            title.setBounds (a.removeFromTop (30));
            current.setBounds (a.removeFromTop (22));
            a.removeFromTop (8);
            autoToggle.setBounds (a.removeFromTop (38));
            a.removeFromTop (6);
            hint.setBounds (a.removeFromTop (66));
            auto row = a.removeFromTop (38);
            checkButton.setBounds (row.removeFromLeft (180));
            row.removeFromLeft (8);
            downloadButton.setBounds (row.removeFromLeft (180));
            a.removeFromTop (8);
            result.setBounds (a.removeFromTop (24));
        }

    private:
        void refreshToggleText()
        {
            autoToggle.setButtonText (autoToggle.getToggleState() ? de ("Automatisch pr\xc3\xbc" "fen: ein")
                                                                  : de ("Automatisch pr\xc3\xbc" "fen: aus"));
        }

        juce::Label title, current, hint, result;
        DisplayButton autoToggle { "", colInfo };
        DisplayButton checkButton { "Update suchen", colAnsicht };
        DisplayButton downloadButton { "Herunterladen", colAusgabe };
        UpdateInfo lastInfo;
        UpdateChecker checker;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdatePanel)
    };

    inline void openUpdateWindow()
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        openDialog (window, new UpdatePanel(), "Update", false);
    }
}
