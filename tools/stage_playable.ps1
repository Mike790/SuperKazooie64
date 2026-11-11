$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    . .\tools\env.ps1
    python tools/prepare_sm64.py
    if ($LASTEXITCODE) { throw 'Preparing Ghostship sources failed.' }
    python tools/extract_mario_assets.py
    if ($LASTEXITCODE) { throw 'Extracting local SM64 assets failed.' }
    python tools/extract_mario_model.py
    if ($LASTEXITCODE) { throw 'Extracting the local Mario model failed.' }
    cmake -S Lighthouse-1.2.2 -B .build/lighthouse -DSK64_TRANSPLANT=ON
    if ($LASTEXITCODE) { throw 'Configuring Lighthouse failed.' }
    cmake --build .build/lighthouse --config Release
    if ($LASTEXITCODE) { throw 'Building Lighthouse failed.' }
    python tools/stage_banjo_archive.py
    if ($LASTEXITCODE) { throw 'Staging the local Banjo archive failed.' }

    Copy-Item -LiteralPath '.build/lighthouse/Lighthouse.exe', '.build/lighthouse/SK64Mario.dll' -Destination playable
    Copy-Item -LiteralPath 'BanjoKazooie-Lighthouse/lighthouse.o2r',
        'BanjoKazooie-Lighthouse/gamecontrollerdb.txt', 'BanjoKazooie-Lighthouse/config.yml' -Destination playable
    Copy-Item -LiteralPath 'Lighthouse-1.2.2/assets' -Destination playable -Recurse -Force
} finally {
    Pop-Location
}
