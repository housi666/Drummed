# Drummed v0.0.13.12 · Build 91 · 2026-12-30 · alte_setups.ps1
# Von build.bat aufgerufen: legt Drummed-Setup-*.exe aus dem angegebenen Ordner in den Papierkorb (Regel P60).
# Geht das bei einer Datei nicht, bleibt sie liegen und wird gemeldet. Nie endgültig löschen. Andere Dateien bleiben unberührt.
# Ausgaben ohne Umlaute, weil das Fenster von build.bat eine andere Zeichentabelle haben kann.
param([Parameter(Mandatory)][string]$Ordner)

$fehler = 0
$setups = @(Get-ChildItem -Path $Ordner -Filter 'Drummed-Setup-*.exe' -File -ErrorAction SilentlyContinue)
if ($setups.Count -eq 0) { exit 0 }

# Ohne Papierkorb (Netzlaufwerk, USB-Stick oder in Windows ausgeschaltet) würde Windows endgültig löschen: dann nichts tun
$papierkorb = $true
try {
    if ((New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($setups[0].FullName))).DriveType -ne 'Fixed') { $papierkorb = $false }
    $aus = Get-ChildItem 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\BitBucket\Volume' -ErrorAction SilentlyContinue |
        Where-Object { $_.GetValue('NukeOnDelete') -eq 1 }
    if ($aus) { $papierkorb = $false }
    Add-Type -AssemblyName Microsoft.VisualBasic -ErrorAction Stop
} catch { $papierkorb = $false }

foreach ($s in $setups) {
    try {
        if (-not $papierkorb) { throw 'kein Papierkorb verfuegbar' }
        # Gesperrt? Vorher prüfen, sonst öffnet Windows ein Fehlerfenster und der Build bleibt stehen
        [IO.File]::Open($s.FullName, 'Open', 'ReadWrite', 'None').Dispose()
        [Microsoft.VisualBasic.FileIO.FileSystem]::DeleteFile($s.FullName, 'OnlyErrorDialogs', 'SendToRecycleBin')
        Write-Host "Altes Setup in den Papierkorb gelegt: $($s.Name)"
    } catch {
        $fehler++
        Write-Host "Hinweis: Altes Setup bleibt liegen: $($s.Name) ($($_.Exception.Message))"
    }
}
exit $fehler
