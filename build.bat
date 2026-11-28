@echo off
rem Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
rem Aufbau wie build.bat von RoutedMidi und Shuttered. Installer (Inno Setup) wird erstellt, wenn Inno Setup installiert ist.
setlocal
cd /d "%~dp0"

rem --- Version, Build und Phase aus CMakeLists.txt lesen (dort von Hand aendern) ---
set "VER=?"
set "PHASE=?"
set "BLD=?"
for /f "tokens=4 delims=() " %%a in ('findstr /b /c:"project(Drummed VERSION" CMakeLists.txt') do set "VER=%%a"
for /f "tokens=3 delims=() " %%a in ('findstr /b /c:"set(DRUMMED_PHASE" CMakeLists.txt') do set "PHASE=%%a"
for /f "tokens=3 delims=() " %%a in ('findstr /b /c:"set(DRUMMED_BUILD" CMakeLists.txt') do set "BLD=%%a"

title Drummed %VER% %PHASE% - Build
echo ============================================
echo   Drummed - Build
echo   Version: %VER%
echo   Build:   %BLD%
echo   Phase:   %PHASE%
echo ============================================

where cmake >nul 2>nul
if errorlevel 1 (
    echo CMake nicht gefunden!
    pause
    exit /b 1
)

where git >nul 2>nul
if errorlevel 1 (
    echo Git nicht gefunden!
    pause
    exit /b 1
)

echo.
rem --- Wurde der Projektordner verschoben? Dann alten Build-Ordner entfernen ---
if exist "build\CMakeCache.txt" (
  findstr /i /c:"CMAKE_HOME_DIRECTORY:INTERNAL=%CD:\=/%" "build\CMakeCache.txt" >nul 2>nul
  if errorlevel 1 (
    echo Projektordner wurde verschoben - Build-Ordner wird neu aufgebaut...
    rmdir /s /q build
  )
)

rem --- Alter Build-Ordner aus einem fehlgeschlagenen Lauf (ohne Visual Studio, Generator NMake)? Dann neu aufbauen ---
if exist "build\CMakeCache.txt" (
  findstr /i /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "build\CMakeCache.txt" >nul 2>nul
  if errorlevel 1 (
    echo Alter Build-Ordner passt nicht zu Visual Studio - wird neu aufgebaut...
    rmdir /s /q build
  )
)

echo Baue Drummed %VER% Build %BLD% %PHASE%
echo.
echo Schritt 1/3: CMake konfigurieren...

cmake -S . -B build > build_log.txt 2>&1
if errorlevel 1 goto fehler

echo.
echo Schritt 2/3: Kompilieren... (kann einige Minuten dauern, Details in build_log.txt)

cmake --build build --config Release >> build_log.txt 2>&1
if errorlevel 1 goto fehler

echo.
echo Schritt 3/3: Dateien in "fertig" sammeln...

set "OUT=build\Drummed_artefacts\Release"
rem Der Ordner "fertig" wird NICHT komplett geleert. Ersetzt werden nur die alten Build-Ergebnisse
rem (altes Plugin, alte App, alte Setup-Dateien). Alle anderen Dateien darin (z. B. .rpp-Testprojekte) bleiben erhalten.
if not exist fertig mkdir fertig
if exist "fertig\Drummed.vst3" rmdir /s /q "fertig\Drummed.vst3"
if exist "fertig\Drummed.exe" del /f /q "fertig\Drummed.exe"
if exist "fertig\Drummed-Setup-*.exe" del /f /q "fertig\Drummed-Setup-*.exe"
xcopy /e /i /y /q "%OUT%\VST3\Drummed.vst3" "fertig\Drummed.vst3" >nul
copy /y "%OUT%\Standalone\Drummed.exe" "fertig\" >nul
if errorlevel 1 goto fehler

rem --- Installer (nur wenn Inno Setup installiert ist) ---
rem     sucht Inno Setup 7 und 6 (64- und 32-Bit-Ordner)
set "ISCC="
for %%I in ("%ProgramFiles%\Inno Setup 7\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe") do (
  if not defined ISCC if exist "%%~I" set "ISCC=%%~I"
)
if not defined ISCC goto keininstaller
echo.
echo Installer wird erstellt...
if exist installer\Output rmdir /s /q installer\Output
"%ISCC%" /Q "/DAppVersion=%VER%" "/DAppBuild=%BLD%" installer\Drummed.iss
if errorlevel 1 goto installerfehler
copy /y "installer\Output\*.exe" "fertig\" >nul
goto ende

:keininstaller
echo.
echo Hinweis: Inno Setup nicht gefunden - kein Installer erstellt. App und Plugin sind trotzdem fertig.
goto ende

:installerfehler
echo.
echo Hinweis: Installer konnte nicht erstellt werden. App und Plugin sind trotzdem fertig.
goto ende

:ende
echo.
echo BUILD ERFOLGREICH!  Drummed %VER% %PHASE% (Build %BLD%)
echo Alles liegt im Ordner "fertig".
echo.
start "" "%cd%\fertig"
pause
exit /b 0

:fehler
echo.
findstr /i /c:"error" build_log.txt
echo.
echo BUILD FEHLGESCHLAGEN!  Vollstaendiges Protokoll: build_log.txt
pause
exit /b 1
