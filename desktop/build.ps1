# SPDX-License-Identifier: GPL-3.0-only
param([string]$Gcc = '')
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    $windowsRoot = (Get-Location).Path
    $windowsDir = [Environment]::GetFolderPath("Windows")
    if ($Gcc) {
        New-Item -ItemType Directory -Force build/nightclaw-pc | Out-Null
        & python desktop/phrases/phrasec.py pack --out build/phrases.bin
        if ($LASTEXITCODE -ne 0) { throw 'Phrase families pack failed' }
        & $Gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -c firmware/src/pt/pt.c -o build/nightclaw-pc/pt.o
        if ($LASTEXITCODE -ne 0) { throw 'Instrument engine build failed' }
        & $Gcc -O2 -std=gnu99 -w -Idesktop/vst3 -c desktop/vst_host.c -o build/nightclaw-pc/vst_host.o
        if ($LASTEXITCODE -ne 0) { throw 'VST3 host build failed' }
        & $Gcc -O2 -std=c99 -w -c desktop/saurus/sd_decode.c -o build/nightclaw-pc/sd_decode.o
        if ($LASTEXITCODE -ne 0) { throw 'SAURUS decoder build failed' }
        & $Gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -shared -static-libgcc -o build/nightclaw-pc/nightclaw-engine.dll desktop/pc_engine.c desktop/pb_data.c desktop/pc_audio.c desktop/pc_capture.c desktop/saurus/sd_dsp.c desktop/saurus/sd_throat.c firmware/src/dsp/amb.c build/nightclaw-pc/pt.o build/nightclaw-pc/vst_host.o build/nightclaw-pc/sd_decode.o -lole32 -luuid -lm
        if ($LASTEXITCODE -ne 0) { throw 'Native engine build failed' }
        & $Gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -shared -static-libgcc -o build/nightclaw-pc/nightclaw-throat.dll desktop/saurus/throat_module.c firmware/src/pt/pt.c -lm
        if ($LASTEXITCODE -ne 0) { throw 'SAURUS throat build failed' }
        $qa = 'build/nightclaw-pc/qa/NightClaw Test Synth.vst3/Contents/x86_64-win'
        New-Item -ItemType Directory -Force $qa | Out-Null
        & $Gcc -O2 -std=gnu99 -w -Idesktop/vst3 -shared -static-libgcc -o "$qa/NightClaw Test Synth.vst3" desktop/vst3/test_synth.c -lm
        if ($LASTEXITCODE -ne 0) { throw 'Self-test plugin build failed' }
    } else {
    $wsl = Join-Path $windowsDir "System32\wsl.exe"
    $linuxRoot = (& $wsl -e wslpath -u $windowsRoot | Out-String).Trim()
    if (-not $linuxRoot) { throw "Could not resolve repository path in WSL" }
    & $wsl -e sh -c 'cd "$1" && sh desktop/build-engine.sh' sh $linuxRoot
    if ($LASTEXITCODE -ne 0) { throw 'Native engine build failed' }
    }
    $compiler = Join-Path $windowsDir 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
    & $compiler /nologo /codepage:65001 /target:winexe /platform:x64 /optimize+ /out:build\nightclaw-pc\NightClaw.exe /win32manifest:desktop\app.manifest /reference:System.Windows.Forms.dll /reference:System.Drawing.dll desktop\Native.cs desktop\NightClaw.cs desktop\Tools.cs desktop\MidiInput.cs desktop\MidiRouter.cs desktop\MidiPanel.cs desktop\MidiCatalog.cs desktop\MidiDestinations.cs desktop\MidimixSurface.cs desktop\MidiMapper.cs desktop\MappingTests.cs desktop\MidiTests.cs desktop\Tests.cs desktop\Theme.cs desktop\Help.cs desktop\UiTests.cs desktop\Saurus.cs desktop\Designs.cs desktop\Designer.cs desktop\Plugins.cs desktop\Surge.cs /win32icon:desktop\icon\NightClaw.ico /resource:assets\fonts\Clayborn.ttf,NightClaw.Clayborn.ttf /resource:desktop\icon\NightClaw.ico,NightClaw.NightClaw.ico
    if ($LASTEXITCODE -ne 0) { throw 'Desktop interface build failed' }
    Copy-Item -LiteralPath assets/fonts/Clayborn-LICENSE.txt -Destination build/nightclaw-pc/Clayborn-LICENSE.txt
    Copy-Item -LiteralPath desktop/NightClaw.exe.config -Destination build/nightclaw-pc/NightClaw.exe.config
    Write-Host 'Built build/nightclaw-pc/NightClaw.exe'
} finally { Pop-Location }


