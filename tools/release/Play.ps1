$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms

$gameDir = Split-Path -Parent $PSScriptRoot
$python = Join-Path $PSScriptRoot 'python\python.exe'
$prepare = Join-Path $PSScriptRoot 'prepare_release_assets.py'

function Select-Archive($title, $filename) {
    $picker = New-Object System.Windows.Forms.OpenFileDialog
    try {
        $picker.Title = $title
        $picker.Filter = "Game archive ($filename)|$filename|O2R archives (*.o2r)|*.o2r"
        $picker.CheckFileExists = $true
        if ($picker.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
            return $picker.FileName
        }
    } finally {
        $picker.Dispose()
    }
}

function Prepare-Archive($option, $archive) {
    & $python $prepare $gameDir $option $archive
    if ($LASTEXITCODE -ne 0) {
        throw 'Asset setup failed. Check the error above and run Play.cmd again with a compatible archive.'
    }
}

$marioFiles = 'mario-animations.bin', 'mario-model.bin', 'mario-sounds.bin', 'sk64-mario.o2r'
$missingMario = $marioFiles | Where-Object { !(Test-Path -LiteralPath (Join-Path $gameDir $_) -PathType Leaf) }
if ($missingMario) {
    $mario = Select-Archive 'Select the sm64.o2r from your Ghostship installation' 'sm64.o2r'
    if (!$mario) { exit 0 }
    Prepare-Archive '--mario-archive' $mario
}

if (!(Test-Path -LiteralPath (Join-Path $gameDir 'bk.o2r') -PathType Leaf)) {
    $useArchive = [System.Windows.Forms.MessageBox]::Show(
        'Do you have a bk.o2r archive? Choose Yes to import it, or No to use your Banjo-Kazooie ROM in Lighthouse.',
        'Banjo-Kazooie game data', 'YesNoCancel', 'Question')
    if ($useArchive -eq 'Cancel') { exit 0 }
    if ($useArchive -eq 'Yes') {
        $banjo = Select-Archive 'Select the bk.o2r from your Lighthouse installation' 'bk.o2r'
        if (!$banjo) { exit 0 }
        Prepare-Archive '--banjo-archive' $banjo
    }
}

$env:SHIP_HOME = $gameDir
Start-Process -FilePath (Join-Path $gameDir 'Lighthouse.exe') -WorkingDirectory $gameDir
