# Prepare the three scans and the model detail layer for chapel.finish_stone().
[CmdletBinding()]
param([Parameter(Mandatory)][string]$UpscalerDirectory)

$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$stage=Join-Path $root 'Saved\MoonfallWork'
$tool=Join-Path $UpscalerDirectory 'realesrgan-ncnn-vulkan.exe'
$models=Join-Path $UpscalerDirectory 'models'
if (!(Test-Path -LiteralPath $tool)) {throw 'Real-ESRGAN executable not found'}
New-Item -Path $stage -ItemType Directory -Force | Out-Null
$api=Invoke-RestMethod 'https://api.polyhaven.com/files/rock_01' -UserAgent 'Fellwater texture import / UE5'
foreach ($channel in 'Diffuse','nor_dx','Rough') {
    $file=$api.$channel.'8k'.jpg
    if ($file.url -notlike 'https://dl.polyhaven.org/file/ph-assets/Textures/jpg/8k/rock_01/*') {throw $channel}
    $dest=Join-Path $stage ([IO.Path]::GetFileName($file.url))
    Invoke-WebRequest -Uri $file.url -OutFile $dest -UserAgent 'Fellwater texture import / UE5' -MaximumRetryCount 2
    if ((Get-FileHash -LiteralPath $dest -Algorithm MD5).Hash -ne $file.md5) {throw "Incomplete $channel map"}
}

# Preserve the grain of the entire 4K original. Downsample the 16K prediction
# here so the editor can load it alongside all three scans on a 16 GB machine.
& $tool -i "$root\ArtSource\Moonfall\Rock01\rock_01_diff_4k.jpg" -o "$stage\StoneDetail.png" -n realesrgan-x4plus -m $models -s 4 -t 256 -j '1:1:1' -f png
if ($LASTEXITCODE -ne 0) {throw 'Stone upscale failed'}
Add-Type -AssemblyName PresentationCore
$detail=[Windows.Media.Imaging.BitmapImage]::new()
$detail.BeginInit()
$detail.CacheOption='OnLoad'
$detail.UriSource=[Uri]"$stage\StoneDetail.png"
$detail.DecodePixelWidth=8192
$detail.EndInit()
if ($detail.PixelHeight -ne 8192) {throw 'Unexpected texture dimensions'}
$png=[Windows.Media.Imaging.PngBitmapEncoder]::new()
$png.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($detail))
$stream=[IO.File]::Open("$stage\StoneDetail8K.png",'Create')
try {$png.Save($stream)} finally {$stream.Dispose()}

