// Drummed v0.0.12.8 · Build 69 · 2026-12-13 · Pre-Alpha
// Update-Fenster (Einstellung "automatisch pruefen", Knopf "Update suchen") und Download-Fenster mit Ladebalken.
// Aus RoutedMidi uebernommen. Regelwerk: neuestes GitHub-Release, nie automatisch laden oder installieren,
// SHA-256-Pruefung, "Installieren" erst nach fertigem und geprueftem Download. Benutzerdaten in %APPDATA% bleiben.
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
    class Downloader : public juce::Thread
    {
    public:
        enum State { idle, running, done, failed };

        Downloader() : juce::Thread ("Drummed Download") {}
        ~Downloader() override { stopThread (10000); }

        void begin (const UpdateInfo& i, const juce::File& t)
        {
            info = i;
            target = t;
            received = 0;
            total = info.size;
            state = running;
            startThread();
        }

        std::atomic<juce::int64> received { 0 }, total { 0 };
        std::atomic<int> state { idle };
        juce::String error;

    private:
        void fail (const juce::String& e)
        {
            error = e;
            state = failed;
        }

        void run() override
        {
            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                               .withConnectionTimeoutMs (15000)
                               .withNumRedirectsToFollow (8)
                               .withExtraHeaders ("User-Agent: Drummed\n");

            std::unique_ptr<juce::InputStream> in (juce::URL (info.downloadUrl).createInputStream (options));
            if (in == nullptr)
                return fail ("Keine Verbindung zu GitHub");

            const auto len = in->getTotalLength();
            if (len > 0)
                total = len;

            target.deleteFile();
            {
                juce::FileOutputStream out (target);
                if (out.failedToOpen())
                    return fail ("Datei konnte nicht gespeichert werden");

                std::vector<char> buf (64 * 1024);
                while (! threadShouldExit())
                {
                    const int n = in->read (buf.data(), (int) buf.size());
                    if (n < 0)
                        return fail ("Download unterbrochen");
                    if (n == 0)
                        break;
                    if (! out.write (buf.data(), (size_t) n))
                        return fail ("Schreiben fehlgeschlagen (Speicher voll?)");
                    received += n;
                }
                out.flush();
            }

            if (threadShouldExit())
            {
                target.deleteFile();
                return;
            }

            if (total > 0 && received != total)
            {
                target.deleteFile();
                return fail (de ("Download unvollst\xc3\xa4ndig"));
            }

            // Pruefsumme: GitHub liefert sie bei neuen Releases mit ("digest"). Ohne Pruefsumme wird nicht installiert.
            if (info.sha256.isEmpty())
            {
                target.deleteFile();
                return fail (de ("Keine Pr\xc3\xbc" "fsumme im Release - Datei verworfen"));
            }

            // Windows-Sicherheit (Defender) entfernt oder sperrt die Datei manchmal gleich nach dem Speichern (Fehlalarm,
            // erlebt 13.12.2026 mit Build 68). Dann klar melden statt "Pruefsumme stimmt nicht" (Build 69)
            juce::Thread::sleep (300);
            juce::FileInputStream fis (target);
            if (! target.existsAsFile() || ! fis.openedOk() || target.getSize() != received.load())
            {
                target.deleteFile();
                return fail (de ("Von Windows-Sicherheit blockiert. Setup direkt von GitHub laden (Releases) oder den Schutzverlauf pr\xc3\xbc" "fen."));
            }
            const auto hash = juce::SHA256 (fis).toHexString();
            if (! hash.equalsIgnoreCase (info.sha256.trim()))
            {
                target.deleteFile();
                return fail (de ("Pr\xc3\xbc" "fsumme stimmt nicht - Datei verworfen"));
            }

            state = done;
        }

        UpdateInfo info;
        juce::File target;
    };

    class DownloadPanel : public DialogPanel, private juce::Timer
    {
    public:
        explicit DownloadPanel (const UpdateInfo& i) : info (i), bar (progress)
        {
            setSize (440, 220);
            styleTitle (title, "UPDATE " + info.latest + " HERUNTERLADEN");

            percent.setFont (displayFont (34.0f));
            percent.setColour (juce::Label::textColourId, accent);
            percent.setJustificationType (juce::Justification::centred);
            percent.setText ("0 %", juce::dontSendNotification);

            status.setFont (interFont (13.0f));
            status.setColour (juce::Label::textColourId, dimCol);
            status.setJustificationType (juce::Justification::centred);

            bar.setPercentageDisplay (false);
            bar.setColour (juce::ProgressBar::foregroundColourId, accent);
            bar.setColour (juce::ProgressBar::backgroundColourId, juce::Colour (0xff0e1522));

            closeButton.onClick = [this]
            {
                if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                    w->exitModalState (0);
            };
            installButton.onClick = [this]
            {
                status.setText ("Installation gestartet - folge dem Installationsfenster", juce::dontSendNotification);
                installButton.setEnabled (false);
                target.startAsProcess();
            };
            installButton.setEnabled (false);   // erst klickbar, wenn der Download fertig und geprueft ist

            for (auto* c : std::initializer_list<juce::Component*> { &title, &percent, &bar, &status, &installButton, &closeButton })
                addAndMakeVisible (c);

            target = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("Drummed-Update").getChildFile (info.assetName);
            target.getParentDirectory().createDirectory();
            downloader.begin (info, target);
            startTimerHz (20);
        }

        ~DownloadPanel() override
        {
            stopTimer();
            downloader.stopThread (10000);
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (20);
            title.setBounds (a.removeFromTop (30));
            percent.setBounds (a.removeFromTop (44));
            bar.setBounds (a.removeFromTop (16));
            status.setBounds (a.removeFromTop (30));
            auto row = a.removeFromBottom (38);
            closeButton.setBounds (row.removeFromRight (130));
            row.removeFromRight (8);
            installButton.setBounds (row.removeFromRight (170));
        }

    private:
        void timerCallback() override
        {
            const auto rec = downloader.received.load();
            const auto tot = downloader.total.load();
            const int st = downloader.state.load();

            if (st == Downloader::failed)
            {
                stopTimer();
                status.setColour (juce::Label::textColourId, juce::Colour (0xffff4a4a));
                status.setText (downloader.error, juce::dontSendNotification);
                closeButton.setButtonText ("Schliessen");
                return;
            }

            progress = tot > 0 ? juce::jlimit (0.0, 1.0, (double) rec / (double) tot) : -1.0;
            percent.setText (juce::String (tot > 0 ? (int) (progress * 100.0) : 0) + " %", juce::dontSendNotification);
            status.setText (juce::String ((double) rec / 1048576.0, 1) + " von " + juce::String ((double) tot / 1048576.0, 1) + " MB",
                            juce::dontSendNotification);

            if (st == Downloader::done)
            {
                stopTimer();
                progress = 1.0;
                percent.setText ("100 %", juce::dontSendNotification);
                status.setText (de ("Fertig und gepr\xc3\xbc" "ft. Vor der Installation Reaper speichern und schliessen."),
                                juce::dontSendNotification);
                installButton.setEnabled (true);
                closeButton.setButtonText ("Schliessen");
            }
        }

        UpdateInfo info;
        juce::File target;
        double progress = 0.0;
        juce::ProgressBar bar;
        juce::Label title, percent, status;
        DisplayButton installButton { "Installieren", colTransport };
        DisplayButton closeButton { "Abbrechen", colPinsel };
        Downloader downloader;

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
