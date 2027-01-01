// Drummed v0.0.14.0 · Build 96 · 2027-01-01 · Pre-Alpha
// Update-Fenster (Einstellung "automatisch pruefen", Knopf "Update suchen") und Download-Fenster.
// Aus RoutedMidi uebernommen. Regelwerk: neuestes GitHub-Release, nie automatisch laden oder installieren,
// SHA-256-Pruefung, "Installieren" erst nach geprueftem Download. Benutzerdaten in %APPDATA% bleiben.
// Download und Installation direkt in Drummed (Housi, 30.12.2026), der Browser ist nur der Ausweg bei einer Sperre.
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

    // Setup pruefen: lesbar, Groesse und SHA-256 wie im Release
    enum class SetupCheck { ok, unreadable, wrong };

    inline SetupCheck checkSetup (const juce::File& f, const UpdateInfo& info)
    {
        juce::FileInputStream fis (f);
        if (! f.existsAsFile() || ! fis.openedOk())
            return SetupCheck::unreadable;
        if (info.size > 0 && fis.getTotalLength() != info.size)
            return SetupCheck::wrong;
        const auto hash = juce::SHA256 (fis).toHexString();
        if (fis.getStatus().failed())
            return SetupCheck::unreadable;
        return hash.equalsIgnoreCase (info.sha256.trim()) ? SetupCheck::ok : SetupCheck::wrong;
    }

    // Laedt das Setup in einem Hintergrund-Thread und prueft es. Nur auf Knopfdruck, startet nie etwas.
    class Downloader : private juce::Thread
    {
    public:
        enum State { idle, running, checking, done, failed, blocked };

        Downloader() : juce::Thread ("Drummed Download") {}
        ~Downloader() override { cancel(); }

        void begin (const UpdateInfo& i, const juce::File& t)
        {
            cancel();
            info = i;
            target = t;
            received = 0;
            state = running;
            startThread();
        }

        // Bricht sofort ab, auch wenn die Verbindung gerade haengt. Die halbe Datei loescht der Thread selbst
        void cancel()
        {
            signalThreadShouldExit();
            {
                const juce::ScopedLock sl (streamLock);
                if (stream != nullptr)
                    stream->cancel();
            }
            stopThread (10000);
        }

        std::atomic<juce::int64> received { 0 };
        std::atomic<int> state { idle };
        juce::String error;                                            // gueltig, sobald state failed oder blocked ist

    private:
        void finish (State s, const juce::String& e = {})
        {
            if (s != done)
                target.deleteFile();
            error = e;
            state = s;
        }

        void run() override
        {
            load();
            const juce::ScopedLock sl (streamLock);
            stream.reset();
        }

        void load()
        {
            {
                const juce::ScopedLock sl (streamLock);
                stream = std::make_unique<juce::WebInputStream> (juce::URL (info.downloadUrl), false);
                stream->withConnectionTimeout (15000).withNumRedirectsToFollow (8).withExtraHeaders ("User-Agent: Drummed\n");
            }
            if (threadShouldExit())
                return finish (idle);
            if (! stream->connect (nullptr) || stream->getStatusCode() != 200)
                return finish (threadShouldExit() ? idle : failed, "Keine Verbindung zu GitHub");

            target.getParentDirectory().createDirectory();
            target.deleteFile();
            bool written = true;
            {
                juce::FileOutputStream out (target);
                written = out.openedOk();
                std::vector<char> buf (64 * 1024);
                while (written && ! threadShouldExit())
                {
                    const int n = stream->read (buf.data(), (int) buf.size());
                    if (n <= 0)
                        break;
                    written = out.write (buf.data(), (size_t) n);
                    received += n;
                    if (info.size > 0 && received > info.size)
                        break;                                         // mehr als im Release angegeben: faellt unten durch
                }
                out.flush();
                written = written && out.getStatus().wasOk();
            }
            if (threadShouldExit())
                return finish (idle);
            if (! written)
                return target.existsAsFile() ? finish (failed, "Speichern fehlgeschlagen (Datei gesperrt oder Speicher voll)")
                                             : finish (blocked);
            if (info.size > 0 && received < info.size)
                return finish (failed, de ("Download unvollst\xc3\xa4" "ndig, Verbindung unterbrochen"));

            // Windows-Sicherheit haelt neue Dateien kurz fest oder entfernt sie (Fehlalarm Contebrew.A!ml, 13.12.2026).
            // Darum mehrmals versuchen, erst dann als gesperrt melden
            state = checking;
            auto result = SetupCheck::unreadable;
            for (int i = 0; i < 10 && result == SetupCheck::unreadable; ++i)
            {
                if (wait (i == 0 ? 300 : 500) || threadShouldExit())
                    return finish (idle);
                result = checkSetup (target, info);
            }
            if (result == SetupCheck::unreadable)
                return finish (blocked);
            if (result == SetupCheck::wrong)
                return finish (failed, de ("Pr\xc3\xbc" "fsumme stimmt nicht, Datei verworfen"));
            finish (done);
        }

        UpdateInfo info;
        juce::File target;
        juce::CriticalSection streamLock;
        std::unique_ptr<juce::WebInputStream> stream;
    };

    // Update herunterladen und installieren direkt in Drummed (Housi, 30.12.2026, vorher seit Build 71 ueber den Browser).
    // Sperrt Windows-Sicherheit die Datei, bleibt der Browser als Ausweg, nur auf Klick: Drummed findet das Setup
    // danach im Download-Ordner und prueft es gleich. Den Schutz umgeht Drummed nie.
    class DownloadPanel : public DialogPanel, private juce::Timer
    {
    public:
        explicit DownloadPanel (const UpdateInfo& i) : info (i), bar (progress)
        {
            setSize (460, 290);
            styleTitle (title, "UPDATE " + info.latest + " HERUNTERLADEN");

            state.setFont (displayFont (32.0f));
            state.setColour (juce::Label::textColourId, accent);
            state.setJustificationType (juce::Justification::centred);

            status.setFont (interFont (13.0f));
            status.setJustificationType (juce::Justification::centred);

            bar.setPercentageDisplay (false);
            bar.setColour (juce::ProgressBar::foregroundColourId, accent);
            bar.setColour (juce::ProgressBar::backgroundColourId, juce::Colour (0xff0e1522));

            closeButton.onClick = [this]
            {
                if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                    w->exitModalState (0);
            };
            installButton.onClick = [this] { install(); };
            retryButton.onClick   = [this] { startDownload(); };
            browserButton.onClick = [this] { openBrowser(); };
            chooseButton.onClick  = [this] { chooseFile(); };
            installButton.setEnabled (false);                          // erst klickbar, wenn eine Datei geprueft ist

            closeButton.setTooltip (de ("Schliesst das Fenster. Ein laufender Download wird abgebrochen"));
            retryButton.setTooltip ("Startet den Download nochmals");
            browserButton.setTooltip (de ("L\xc3\xa4" "dt das Setup im Standard-Browser. Drummed sucht es danach im Download-Ordner und pr\xc3\xbc" "ft es"));
            chooseButton.setTooltip (de ("Setup von Hand w\xc3\xa4" "hlen, falls es nicht im Download-Ordner liegt"));
            installButton.setTooltip (de ("Startet das gepr\xc3\xbc" "fte Setup. Vorher Reaper speichern und schliessen."));

            for (auto* c : std::initializer_list<juce::Component*> { &title, &state, &bar, &status, &retryButton, &browserButton,
                                                                      &chooseButton, &installButton, &closeButton })
                addAndMakeVisible (c);

            // Eigener Ordner im Temp-Verzeichnis. Name aus dem Release ohne Pfadzeichen
            download = juce::File::getSpecialLocation (juce::File::tempDirectory)
                           .getChildFile ("Drummed-Update").getChildFile (juce::File::createLegalFileName (info.assetName));

            if (info.sha256.isEmpty())
            {
                show ("FEHLER", de ("Keine Pr\xc3\xbc" "fsumme im Release. Update auf GitHub von Hand laden."), true);
                showButtons (false, false, false);
                closeButton.setButtonText ("Schliessen");
                return;
            }
            startDownload();
        }

        ~DownloadPanel() override
        {
            stopTimer();
            downloader.cancel();
            if (! started)
                download.deleteFile();                                 // nicht installiert: nichts im Temp-Ordner liegen lassen
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (20);
            title.setBounds (a.removeFromTop (30));
            state.setBounds (a.removeFromTop (42));
            bar.setBounds (a.removeFromTop (14));
            a.removeFromTop (4);
            auto row2 = a.removeFromBottom (38);
            a.removeFromBottom (8);
            auto row1 = a.removeFromBottom (38);
            status.setBounds (a);
            auto left = row1.removeFromLeft (row1.getWidth() / 2 - 4);
            row1.removeFromLeft (8);
            retryButton.setBounds (left);
            chooseButton.setBounds (left);
            browserButton.setBounds (row1);
            closeButton.setBounds (row2.removeFromRight (130));
            row2.removeFromRight (8);
            installButton.setBounds (row2);
        }

    private:
        void show (const juce::String& big, const juce::String& text, bool isError)
        {
            state.setText (big, juce::dontSendNotification);
            status.setColour (juce::Label::textColourId, isError ? juce::Colour (0xffff4a4a) : dimCol);
            status.setText (text, juce::dontSendNotification);
        }

        void showButtons (bool retry, bool browser, bool choose)
        {
            retryButton.setVisible (retry);
            browserButton.setVisible (browser);
            chooseButton.setVisible (choose);
        }

        void startDownload()
        {
            browserMode = false;
            target = juce::File();
            installButton.setEnabled (false);
            closeButton.setButtonText ("Abbrechen");
            showButtons (false, false, false);
            progress = 0.0;
            bar.setVisible (true);
            show ("0 %", "Verbinde mit GitHub ...", false);
            downloader.begin (info, download);
            startTimerHz (20);
        }

        void showBlocked()
        {
            stopTimer();
            installButton.setEnabled (false);
            bar.setVisible (false);
            closeButton.setButtonText ("Schliessen");
            show ("GESPERRT", de ("Das Setup l\xc3\xa4" "sst sich nicht lesen oder ist verschwunden, vermutlich gesperrt von Windows-Sicherheit. "
                                  "N\xc3\xa4" "heres steht dort im Schutzverlauf. Im Browser kann die Sperre auch greifen."), true);
            showButtons (false, true, false);
        }

        // Datei ist geprueft: Installieren freigeben
        void ready (const juce::File& f)
        {
            stopTimer();
            target = f;
            progress = 1.0;
            show (de ("GEPR\xc3\x9c" "FT"), de ("Fertig geladen und gepr\xc3\xbc" "ft. Vor der Installation Reaper speichern und schliessen."), false);
            showButtons (false, false, false);
            installButton.setEnabled (true);
            closeButton.setButtonText ("Schliessen");
        }

        void install()
        {
            // Kurz vor dem Start nochmals pruefen: die Datei koennte inzwischen gesperrt oder veraendert sein
            const auto result = checkSetup (target, info);
            if (result == SetupCheck::unreadable)
                return showBlocked();
            if (result == SetupCheck::wrong)
            {
                installButton.setEnabled (false);
                show ("FALSCH", de ("Die Datei wurde seit der Pr\xc3\xbc" "fung ver\xc3\xa4" "ndert und wird nicht gestartet."), true);
                showButtons (true, false, false);
                return;
            }
            if (! target.startAsProcess())
            {
                show (de ("NICHT GESTARTET"), de ("Das Setup wurde abgebrochen oder von Windows gesperrt."), true);
                showButtons (false, true, false);
                return;
            }
            started = true;
            installButton.setEnabled (false);
            show ("GESTARTET", "Installation gestartet, folge dem Installationsfenster", false);
        }

        // ---------- Ausweg ueber den Browser (nur auf Klick) ----------
        void openBrowser()
        {
            browserMode = true;
            lastChecked = {};
            bar.setVisible (false);
            installButton.setEnabled (false);
            juce::URL (info.downloadUrl).launchInDefaultBrowser();
            show ("BROWSER", de ("Der Browser l\xc3\xa4" "dt ") + info.assetName
                                 + de (" in den Download-Ordner. Drummed findet die Datei dort und pr\xc3\xbc" "ft sie."), false);
            showButtons (false, true, true);
            startTimerHz (2);
        }

        void chooseFile()
        {
            chooser = std::make_unique<juce::FileChooser> (de ("Setup w\xc3\xa4" "hlen"), downloadsFolder(), "*.exe");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe = juce::Component::SafePointer<DownloadPanel> (this)] (const juce::FileChooser& fc)
                                  {
                                      if (safe != nullptr && fc.getResult().existsAsFile())
                                          safe->useBrowserFile (fc.getResult());
                                  });
        }

        bool useBrowserFile (const juce::File& f)
        {
            const auto result = checkSetup (f, info);
            if (result == SetupCheck::ok)
            {
                ready (f);
                return true;
            }
            if (result == SetupCheck::wrong)
                show ("FALSCH", de ("Pr\xc3\xbc" "fsumme stimmt nicht: ") + f.getFileName() + ". Nicht installieren.", true);
            else
                show ("GESPERRT", f.getFileName() + de (" l\xc3\xa4" "sst sich nicht lesen (Windows-Sicherheit?). Schutzverlauf pr\xc3\xbc" "fen."), true);
            return false;
        }

        // Download-Ordner beobachten: Datei mit dem Namen aus dem Release (auch "Name (1).exe"), fertig geladen (Groesse passt)
        void watchDownloads()
        {
            const auto base = info.assetName.upToLastOccurrenceOf (".", false, true);
            for (const auto& f : downloadsFolder().findChildFiles (juce::File::findFiles, false, base + "*.exe"))
            {
                if (info.size > 0 && f.getSize() != info.size)
                    continue;                                          // noch am Laden oder andere Datei
                const auto key = f.getFullPathName() + "|" + juce::String (f.getLastModificationTime().toMilliseconds());
                if (key == lastChecked)
                    continue;
                lastChecked = key;
                if (useBrowserFile (f))
                    return;
            }
        }

        void timerCallback() override
        {
            if (browserMode)
                return watchDownloads();

            switch (downloader.state.load())
            {
                case Downloader::done:
                    ready (download);
                    break;
                case Downloader::blocked:
                    showBlocked();
                    break;
                case Downloader::failed:
                    stopTimer();
                    bar.setVisible (false);
                    closeButton.setButtonText ("Schliessen");
                    show ("FEHLER", downloader.error, true);
                    showButtons (true, true, false);
                    break;
                case Downloader::checking:
                    progress = 1.0;
                    show ("100 %", de ("Pr\xc3\xbc" "fe die Datei ..."), false);
                    break;
                default:
                {
                    const auto rec = (double) downloader.received.load(), tot = (double) info.size;
                    progress = tot > 0.0 ? juce::jlimit (0.0, 1.0, rec / tot) : -1.0;
                    if (rec > 0.0)
                        show (juce::String (tot > 0.0 ? (int) (progress * 100.0) : 0) + " %",
                              juce::String (rec / 1048576.0, 1) + " von " + juce::String (tot / 1048576.0, 1) + " MB", false);
                    break;
                }
            }
        }

        UpdateInfo info;
        juce::File download, target;                                   // eigener Download, gepruefte Datei zum Starten
        juce::String lastChecked;
        bool browserMode = false, started = false;
        double progress = 0.0;
        juce::ProgressBar bar;
        std::unique_ptr<juce::FileChooser> chooser;
        juce::Label title, state, status;
        DisplayButton retryButton { "Nochmals laden", colAusgabe };
        DisplayButton browserButton { "Im Browser laden", colAusgabe };
        DisplayButton chooseButton { de ("Datei w\xc3\xa4" "hlen"), colInfo };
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
            autoToggle.setTooltip (de ("Beim \xc3\x96" "ffnen von Drummed auf neue Versionen pr\xc3\xbc" "fen. Gilt f\xc3\xbcr alle Projekte."));
            checkButton.setTooltip (de ("Fragt GitHub nach der neuesten Version. Geladen wird dabei nichts."));
            downloadButton.setTooltip (de ("\xc3\x96" "ffnet das Fenster zum Herunterladen und Installieren."));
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
