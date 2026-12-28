# Keep a power-of-two mip chain for the contact decal in UE.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$UpscalerDirectory)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tool = Join-Path $UpscalerDirectory 'realesrgan-ncnn-vulkan.exe'
$models = Join-Path $UpscalerDirectory 'models'
$source = Join-Path $root 'ArtSource/Wight/BloodTransfer.png'
$target = Join-Path $root 'ArtSource/Wight/BloodTransfer4K.png'
$raw = Join-Path $root 'Saved/BloodTransfer-x4.png'
if (Test-Path -LiteralPath $raw) { throw "Intermediate already exists: $raw" }
& $tool -i $source -o $raw -m $models -n realesrgan-x4plus -s 4 -t 256 -j '1:1:1' -f png
if ($LASTEXITCODE) { throw 'Real-ESRGAN failed' }
Add-Type -AssemblyName PresentationCore
$image = [Windows.Media.Imaging.BitmapImage]::new()
$image.BeginInit()
$image.CacheOption = 'OnLoad'
$image.UriSource = [Uri]$raw
$image.DecodePixelWidth = 4096
$image.EndInit()
if ($image.PixelHeight -ne 4096) { throw 'Expected a square transfer mask' }
$encoder = [Windows.Media.Imaging.PngBitmapEncoder]::new()
$encoder.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($image))
$stream = [IO.File]::Open($target, 'Create')
try { $encoder.Save($stream) } finally { $stream.Dispose() }
Remove-Item -LiteralPath $raw
Write-Output "Real-ESRGAN x4plus: $target 4096 x 4096"
