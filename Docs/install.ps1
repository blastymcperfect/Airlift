# Airlift installer for Windows. Run by the command in READ FIRST.txt (as administrator).
# Emersonar build standard: the same script for every plug-in; only the settings below change.
#   - Airlift.vst3 goes into the system VST3 folder, replacing any older version
#   - if the download has Airlift.exe (the app), it goes into Program Files\Airlift with any .dll
#     next to it, and gets a Start menu shortcut
#   - if the download has a Models folder, it goes into ProgramData\Airlift\Models
$name     = 'Airlift'
$version  = '@VERSION@'
$oldNames = @()   # previous product names to remove (add here when the plug-in is renamed)

$vstDir   = Join-Path $env:CommonProgramFiles 'VST3'
$appDir   = Join-Path $env:ProgramFiles $name
$menuDir  = Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs\$name"
$modelDir = Join-Path $env:ProgramData "$name\Models"

function Remove-OrFail ($path, $what) {
    if (Test-Path $path) {
        try { Remove-Item $path -Recurse -Force -ErrorAction Stop }
        catch { throw "the old $what is in use. Quit your DAW (and the $name app) and run the command again." }
    }
}

try {
    $vst = Get-ChildItem $PSScriptRoot -Recurse -Directory -Filter "$name.vst3" | Select-Object -First 1
    if (-not $vst) { throw "$name.vst3 is missing from the download." }
    $exe = Get-ChildItem $PSScriptRoot -Recurse -File -Filter "$name.exe" | Select-Object -First 1
    $models = Get-ChildItem $PSScriptRoot -Recurse -Directory -Filter 'Models' | Select-Object -First 1

    # remove the current and any old-name installs first
    foreach ($n in @($name) + $oldNames) {
        Remove-OrFail (Join-Path $vstDir "$n.vst3") "$n.vst3"
        if ($exe) {
            Remove-OrFail (Join-Path $env:ProgramFiles "$n\$n.exe") "$n app"
            Remove-Item (Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs\$n") -Recurse -Force -ErrorAction SilentlyContinue
        }
    }

    New-Item -ItemType Directory -Force $vstDir | Out-Null
    Copy-Item $vst.FullName $vstDir -Recurse -Force
    Get-ChildItem (Join-Path $vstDir "$name.vst3") -Recurse -File | Unblock-File
    $where = @("Plug-in: $(Join-Path $vstDir "$name.vst3")")

    if ($exe) {
        New-Item -ItemType Directory -Force $appDir | Out-Null
        Copy-Item $exe.FullName $appDir -Force
        Get-ChildItem $exe.DirectoryName -File -Filter '*.dll' | Copy-Item -Destination $appDir -Force
        Get-ChildItem $appDir -Recurse -File | Unblock-File
        New-Item -ItemType Directory -Force $menuDir | Out-Null
        $sc = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $menuDir "$name.lnk"))
        $sc.TargetPath = Join-Path $appDir "$name.exe"
        $sc.WorkingDirectory = $appDir
        $sc.Save()
        $where += "App:     $(Join-Path $appDir "$name.exe")  (Start menu: $name)"
    }

    if ($models) {
        New-Item -ItemType Directory -Force $modelDir | Out-Null
        Copy-Item (Join-Path $models.FullName '*') $modelDir -Recurse -Force
        $where += "Models:  $modelDir"
    }

    Write-Host ""
    Write-Host "Installed version: $version" -ForegroundColor Green
    $where | ForEach-Object { Write-Host $_ }
}
catch {
    Write-Host ""
    Write-Host "Install failed: $_" -ForegroundColor Red
    if ($env:CI) { exit 1 }
}
Write-Host ""
if (-not $env:CI) { Read-Host "Press Enter to close" | Out-Null }
