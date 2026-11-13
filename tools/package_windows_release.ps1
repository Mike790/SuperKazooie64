param([Parameter(Mandatory = $true)][string]$Version)

$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^v\d+\.\d+\.\d+(?:-[a-zA-Z0-9.-]+)?$') {
    throw 'Use a version such as v0.1.0.'
}

$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    $name = "SuperKazooie64-$Version-windows-x64"
    $staging = New-Item -ItemType Directory -Path ".build/releases/staging-$([guid]::NewGuid())"
    $package = New-Item -ItemType Directory -Path (Join-Path $staging.FullName $name)
    $setup = New-Item -ItemType Directory -Path (Join-Path $package.FullName 'setup')
    $licenses = New-Item -ItemType Directory -Path (Join-Path $package.FullName 'licenses')
    $gameFiles = '.build/lighthouse/Lighthouse.exe', '.build/lighthouse/SK64Mario.dll',
        'playable/lighthouse.o2r', 'playable/gamecontrollerdb.txt', 'Lighthouse-1.2.2/config.yml',
        'tools/release/Play.cmd', 'tools/release/README.txt'
    Copy-Item -LiteralPath $gameFiles -Destination $package.FullName
    Copy-Item -LiteralPath 'Lighthouse-1.2.2/assets' -Destination $package.FullName -Recurse
    $setupFiles = 'tools/release/Play.ps1', 'tools/prepare_release_assets.py',
        'tools/extract_mario_assets.py', 'tools/extract_mario_model.py', 'tools/extract_mario_audio.py',
        'tools/stage_banjo_archive.py', '.build/lighthouse/TorchExternal/src/TorchExternal-build/torch.exe'
    Copy-Item -LiteralPath $setupFiles -Destination $setup.FullName
    Expand-Archive -LiteralPath '.tools/python.zip' -DestinationPath (Join-Path $setup.FullName 'python')
    Add-Content -LiteralPath (Join-Path $setup.FullName 'python/python312._pth') -Value '..' -Encoding ascii
    Copy-Item -LiteralPath 'Lighthouse-1.2.2/LICENSE.md' -Destination (Join-Path $licenses.FullName 'Lighthouse.txt')
    Copy-Item -LiteralPath 'Ghostship-develop/LICENSE.md' -Destination (Join-Path $licenses.FullName 'Ghostship.txt')
    Copy-Item -LiteralPath 'Lighthouse-1.2.2/libultraship/LICENSE' -Destination (Join-Path $licenses.FullName 'libultraship.txt')
    Copy-Item -LiteralPath 'Lighthouse-1.2.2/Torch/LICENSE' -Destination (Join-Path $licenses.FullName 'Torch.txt')
    Copy-Item -LiteralPath 'Lighthouse-1.2.2/Torch/lib/StormLib/LICENSE' -Destination (Join-Path $licenses.FullName 'StormLib.txt')
    Get-ChildItem '.tools/vcpkg/installed/x64-windows-static/share' -Recurse -File -Filter copyright |
        ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $licenses.FullName "$($_.Directory.Name).txt") }
    Get-ChildItem '.build/lighthouse/_deps' -Directory -Filter '*-src' | ForEach-Object {
        $dependency = $_
        Get-ChildItem $dependency.FullName -File -Filter 'LICENSE*' | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $licenses.FullName "$($dependency.Name)-$($_.Name).txt")
        }
    }

    $archive = Join-Path $staging.Parent.FullName "$name.zip"
    Compress-Archive -LiteralPath $package.FullName -DestinationPath $archive -Force
    $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $name.zip" | Set-Content -LiteralPath "$archive.sha256" -Encoding ascii
    Get-Item -LiteralPath $archive, "$archive.sha256"
} finally {
    Pop-Location
}
