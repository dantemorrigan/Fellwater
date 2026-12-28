# Build high-frequency layers for the two colour packages only.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$UpscalerDirectory)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$stage = Join-Path $root 'Saved\WightDetail'
$tool = Join-Path $UpscalerDirectory 'realesrgan-ncnn-vulkan.exe'
$models = Join-Path $UpscalerDirectory 'models'
if (!(Test-Path -LiteralPath "$models\realesrgan-x4plus.bin")) { throw 'Missing x4plus weights' }
New-Item -Path $stage -ItemType Directory -Force | Out-Null
Add-Type -AssemblyName PresentationCore
foreach ($name in 'Patina','Sinew') {
    $inputFile = Join-Path $root "ArtSource\Wight\${name}4K.png"
    $raw = Join-Path $stage "$name-prediction.png"
    $layer = Join-Path $stage "$name.png"
    if (Test-Path -LiteralPath $layer) { continue }
    Write-Output "Upscaling $name"
    & $tool -i $inputFile -o $raw -n realesrgan-x4plus -m $models -s 4 -t 256 -j '1:1:1' -f png
    if ($LASTEXITCODE -ne 0) { throw "Failed to process $name" }
    $image = [Windows.Media.Imaging.BitmapImage]::new()
    $image.BeginInit()
    $image.CacheOption = 'OnLoad'
    $image.UriSource = [Uri]$raw
    $image.DecodePixelWidth = 8192
    $image.EndInit()
    if ($image.PixelHeight -ne 8192) { throw 'Expected a square 8K layer' }
    $encoder = [Windows.Media.Imaging.PngBitmapEncoder]::new()
    $encoder.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($image))
    $stream = [IO.File]::Open($layer,'CreateNew')
    try { $encoder.Save($stream) } finally { $stream.Dispose() }
    $encoder = $image = $null
    [GC]::Collect()
    Remove-Item -LiteralPath $raw
    Write-Output "$name 8192 x 8192 ready"
}
