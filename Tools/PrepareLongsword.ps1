# The two faces use separate bands of the scan, with the grain along the blade.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$UpscalerDirectory)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tool = Join-Path $UpscalerDirectory 'realesrgan-ncnn-vulkan.exe'
$models = Join-Path $UpscalerDirectory 'models'
$source = Join-Path $root 'ArtSource/Knight/Surfaces/Steel_BaseColor.png'
$target = Join-Path $root 'ArtSource/Knight/Surfaces/BladeGrain.png'
$strip = Join-Path $root 'Saved/BladeStrip.png'
if (Test-Path -LiteralPath $strip) { throw "Intermediate already exists: $strip" }
Add-Type -AssemblyName PresentationCore
$steel = [Windows.Media.Imaging.BitmapImage]::new([uri]$source)
$crop = [Windows.Media.Imaging.CroppedBitmap]::new($steel, [Windows.Int32Rect]::new(0,768,2048,512))
$encoder = [Windows.Media.Imaging.PngBitmapEncoder]::new()
$encoder.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($crop))
$output = [IO.File]::Open($strip, 'CreateNew')
try { $encoder.Save($output) } finally { $output.Dispose() }
try {
    & $tool -i $strip -o $target -m $models -n realesrgan-x4plus -s 4 -t 256 -j '1:1:1' -f png
    if ($LASTEXITCODE) { throw 'Real-ESRGAN failed' }
    $result = [Windows.Media.Imaging.BitmapImage]::new([uri]$target)
    if ($result.PixelWidth -ne 8192 -or $result.PixelHeight -ne 2048) { throw 'Unexpected blade map size' }
    Write-Output "Real-ESRGAN x4plus: $target 8192 x 2048"
} finally {
    Remove-Item -LiteralPath $strip
}
