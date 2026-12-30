# Drummed v0.0.13.13 · Build 92 · 2026-12-30 · veroeffentlichen.ps1
# Veröffentlicht das fertige Setup als GitHub-Release und räumt danach alte Releases auf (Regel P60).
#   .\veroeffentlichen.ps1 -Probelauf    zeigt nur, was passieren würde
#   .\veroeffentlichen.ps1               veröffentlicht und räumt auf
#   .\veroeffentlichen.ps1 -OhneAufraeumen   veröffentlicht, löscht nichts (z. B. wenn das vorletzte Release gesperrt ist, F33)
# Vorher: build.bat ausführen, committen und pushen.
# Auf GitHub bleiben das neueste und das vorletzte Release. Ältere werden gelöscht, die Tags bleiben.
# Schlägt vor dem Aufräumen etwas fehl, wird nichts gelöscht.
param([switch]$Probelauf, [switch]$OhneAufraeumen)

$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$repo = 'housi666/Drummed'
$behalten = 2
Set-Location -LiteralPath $PSScriptRoot

# Echter Lauf: Abbruch. Probelauf: Hinweis zeigen und weiterprüfen.
$script:hindernisse = 0
function Stop-Release([string]$text) {
    if (-not $Probelauf) { Write-Host "ABBRUCH: $text" -ForegroundColor Red; exit 1 }
    $script:hindernisse++
    Write-Host "  Würde abbrechen: $text" -ForegroundColor Yellow
}
# Fehler, nach denen auch ein Probelauf nichts Sinnvolles mehr zeigen kann
function Stop-Script([string]$text) { Write-Host "ABBRUCH: $text" -ForegroundColor Red; exit 1 }

function Get-ReleaseTags {
    $t = @(gh api --paginate "repos/$repo/releases?per_page=100" --jq '.[].tag_name')
    if ($LASTEXITCODE -ne 0) { Stop-Script 'Releases auf GitHub nicht lesbar.' }
    $t
}
function Get-RemoteTags {
    $t = @(git ls-remote --tags --refs origin | Sort-Object)
    if ($LASTEXITCODE -ne 0) { Stop-Script 'Tags auf GitHub nicht lesbar.' }
    $t
}
# Nach Versionsnummer, nicht nach Datum: GitHub sortiert die Liste nicht zuverlässig. Fremde Tag-Namen bleiben unberührt.
function Select-OldReleases([string[]]$tags, [int]$keep) {
    @($tags | Where-Object { $_ -match '^v\d+\.\d+\.\d+\.\d+$' } | Sort-Object { [version]$_.Substring(1) } -Descending | Select-Object -Skip $keep)
}

if ($Probelauf) { Write-Host 'PROBELAUF: Es wird nichts veröffentlicht und nichts gelöscht.' -ForegroundColor Cyan }

# ---------- 1. Version und Setup ----------
$cmake = Get-Content -LiteralPath 'CMakeLists.txt' -Raw -Encoding UTF8
if ($cmake -notmatch 'project\(Drummed VERSION (\d+\.\d+\.\d+\.\d+)\)') { Stop-Script 'Version in CMakeLists.txt nicht gefunden.' }
$version = $Matches[1]
if ($cmake -notmatch 'set\(DRUMMED_BUILD (\d+)\)') { Stop-Script 'Build-Nummer in CMakeLists.txt nicht gefunden.' }
$build = $Matches[1]
$tag = "v$version"
$name = "Drummed-Setup-v$version-Build$build.exe"
$setup = Join-Path $PSScriptRoot "fertig\$name"
Write-Host "1. Drummed $tag, Build $build"
$setups = @(Get-ChildItem -Path 'fertig' -Filter 'Drummed-Setup-*.exe' -ErrorAction SilentlyContinue)
if ($setups.Count -ne 1 -or $setups[0].Name -ne $name) {
    Stop-Release "In fertig\ muss genau $name liegen, gefunden: $(if ($setups) { $setups.Name -join ', ' } else { 'nichts' }). Zuerst build.bat ausführen."
}
$setupDa = Test-Path -LiteralPath $setup
if ($setupDa) {
    # build.bat meldet manchmal Erfolg, obwohl das Kompilieren scheiterte (F26): Setup muss neuer sein als alles, was hineinkommt
    $zeit = (Get-Item -LiteralPath $setup).LastWriteTime
    $quellen = @(Get-ChildItem -Path 'Source' -File -Recurse) + @(Get-Item -Path 'CMakeLists.txt', 'Tipps.txt', 'Rechtstexte.txt',
        'ChangelogProgramm.txt', 'Mapping_EZD3.csv', 'Mapping_MTPower.csv', 'DrumMaps.json', 'installer\Drummed.iss',
        'Drummed Schriftzug und Icon.svg', 'Drummed-Icon.svg', 'Housi Logo.svg')
    $neuer = @($quellen | Where-Object { $_.LastWriteTime -gt $zeit })
    if ($neuer) { Stop-Release "Seit dem Build geändert: $($neuer.Name -join ', '). Zuerst neu bauen." }
    $exe = Join-Path $PSScriptRoot 'fertig\Drummed.exe'
    if (-not (Test-Path -LiteralPath $exe) -or
        -not [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($exe)).Contains("Build $build")) {
        Stop-Release "fertig\Drummed.exe enthält Build $build nicht: Der Build ist vermutlich gescheitert (F26)."
    }
}

# ---------- 2. Git ----------
Write-Host '2. Git: alles committet und gepusht?'
if ((git remote get-url origin) -notmatch 'github\.com[:/]housi666/Drummed(\.git)?$') { Stop-Script "origin ist nicht $repo." }
if ((git rev-parse --abbrev-ref HEAD) -ne 'main') { Stop-Release 'Nicht auf dem Branch main.' }
$offen = @(git status --porcelain)
if ($LASTEXITCODE -ne 0) { Stop-Script 'git status fehlgeschlagen.' }
if ($offen) { Stop-Release "Nicht committet: $(($offen | ForEach-Object { $_.Substring(3) }) -join ', ')" }
git fetch --quiet origin
if ($LASTEXITCODE -ne 0) { Stop-Script 'git fetch fehlgeschlagen.' }
$commit = git rev-parse HEAD
if ($commit -ne (git rev-parse origin/main)) { Stop-Release 'Lokaler Stand und GitHub sind verschieden (push oder pull fehlt).' }

$vorher = @(Get-ReleaseTags)
$tagsVorher = @(Get-RemoteTags)
$schonDa = ($vorher -contains $tag) -or [bool]($tagsVorher -match ('refs/tags/' + [regex]::Escape($tag) + '$'))
if ($schonDa) { Stop-Release "$tag gibt es auf GitHub schon." }

# ---------- 3. Defender ----------
Write-Host '3. Defender'
if ($setupDa) {
    $aus = & "$env:ProgramFiles\Windows Defender\MpCmdRun.exe" -Scan -ScanType 3 -File $setup -DisableRemediation
    if ($LASTEXITCODE -ne 0) { $aus | Write-Host; Stop-Release 'Defender meldet einen Fund oder konnte nicht prüfen. Nicht hochladen.' }
    else { Write-Host '  Kein Fund.' }
    $sha = (Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash.ToLower()
    Write-Host "  SHA-256 $sha"
}

# ---------- 4. Release ----------
Write-Host "4. Release $tag"
# Text: der Abschnitt dieser Version aus ChangelogProgramm.txt
$notizen = @(); $drin = $false
foreach ($z in Get-Content -LiteralPath 'ChangelogProgramm.txt' -Encoding UTF8) {
    if ($z.StartsWith('# ')) { $drin = $z.StartsWith("# $tag ") } elseif ($drin -and $z.StartsWith('- ')) { $notizen += $z }
}
if (-not $notizen) { Stop-Release "Kein Eintrag für $tag in ChangelogProgramm.txt." }
$notizen | ForEach-Object { Write-Host "  $_" }

if (-not $Probelauf) {
    $datei = [IO.Path]::GetTempFileName()
    [IO.File]::WriteAllLines($datei, [string[]]$notizen, (New-Object Text.UTF8Encoding($false)))
    gh release create $tag $setup --repo $repo --target $commit --title "Drummed $tag · Build $build" --notes-file $datei
    $code = $LASTEXITCODE
    Remove-Item -LiteralPath $datei
    if ($code -ne 0) { Stop-Script 'Release nicht vollständig angelegt, bitte auf GitHub nachsehen. Nichts gelöscht.' }

    $r = gh api "repos/$repo/releases/tags/$tag" | ConvertFrom-Json
    if ($LASTEXITCODE -ne 0) { Stop-Script 'Neues Release nicht lesbar. Nichts gelöscht.' }
    $a = @($r.assets)
    if ($r.draft -or $r.prerelease -or $a.Count -ne 1 -or $a[0].name -ne $name) { Stop-Script 'Neues Release ist nicht wie erwartet. Nichts gelöscht.' }
    if ($a[0].digest -ne "sha256:$sha") { Stop-Script "Prüfsumme auf GitHub ist anders: $($a[0].digest). Nichts gelöscht." }
    $latest = gh api "repos/$repo/releases/latest" --jq '.tag_name'
    if ($LASTEXITCODE -ne 0 -or $latest -ne $tag) { Stop-Script "Neuestes Release laut GitHub ist $latest statt $tag. Nichts gelöscht." }
    Write-Host '  Online, Prüfsumme stimmt.' -ForegroundColor Green
}

# ---------- 5. Aufräumen (P60) ----------
if ($OhneAufraeumen) {
    Write-Host "5. Aufräumen ausgelassen, es wird nichts gelöscht."
    Write-Host $(if ($Probelauf) { "Probelauf fertig, nichts verändert. Hindernisse für einen echten Lauf: $script:hindernisse" } else { "Fertig: https://github.com/$repo/releases/tag/$tag" }) -ForegroundColor Green
    exit 0
}
Write-Host "5. Aufräumen: die neuesten $behalten Releases bleiben"
if ($Probelauf) { $alle = @($vorher + $tag | Select-Object -Unique) } else { $alle = @(Get-ReleaseTags) }
$alt = @(Select-OldReleases $alle $behalten)
Write-Host "  Bleiben: $(($alle | Where-Object { $alt -notcontains $_ }) -join ', ')"
if ($alt.Count -eq 0) { Write-Host '  Nichts zu löschen.' }
else { Write-Host "  $(if ($Probelauf) { 'Würde löschen' } else { 'Lösche' }) ($($alt.Count)): $($alt -join ', ')" }

if (-not $Probelauf -and $alt.Count -gt 0) {
    if ($alt -contains $tag) { Stop-Script "$tag ist nicht die höchste Version. Nichts gelöscht." }
    $tagsVorher = @(Get-RemoteTags)
    $fehler = @()
    foreach ($t in $alt) {
        gh release delete $t --repo $repo --yes      # ohne --cleanup-tag: der Tag bleibt
        if ($LASTEXITCODE -ne 0) { $fehler += $t }
    }
    $weg = @(Compare-Object $tagsVorher @(Get-RemoteTags) | Where-Object { $_.SideIndicator -eq '<=' })
    if ($weg) { Stop-Script "Tags fehlen auf GitHub: $($weg.InputObject -join ', ')" }
    Write-Host "  Tags: alle $($tagsVorher.Count) noch da."
    if ($fehler) { Stop-Script "Nicht gelöscht: $($fehler -join ', ')" }
}

if ($Probelauf) { Write-Host "Probelauf fertig, nichts verändert. Hindernisse für einen echten Lauf: $script:hindernisse" -ForegroundColor Cyan }
else { Write-Host "Fertig: https://github.com/$repo/releases/tag/$tag" -ForegroundColor Green }
exit 0
