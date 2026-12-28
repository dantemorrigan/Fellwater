# Run after Tools/surfaces.py -ExportSurfaces in a clean project copy.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$UpscalerDirectory)

$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$stage=Join-Path $root 'Saved\Definition'
$tool=Join-Path $UpscalerDirectory 'realesrgan-ncnn-vulkan.exe'
$models=Join-Path $UpscalerDirectory 'models'
if (!(Test-Path -LiteralPath $tool)) {throw 'Real-ESRGAN executable not found'}
$api=Invoke-RestMethod -Uri 'https://api.polyhaven.com/files/tree_small_02' -UserAgent 'Fellwater texture import / UE5'
$dir=Join-Path $stage 'Tree'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
foreach ($name in 'BarkInput','Diffuse','branch_diff','leaves_diff','leaves_alpha','nor_dx','branch_nor_dx','leaves_nor_dx'){
 $size=if ($name -in 'Diffuse','nor_dx') {'8k'} else {'4k'}
 if ($name -eq 'BarkInput') { $name='Diffuse'; $size='2k' }
 $file=if ($name -eq 'leaves_alpha') {$api.$name.$size.png} else {$api.$name.$size.jpg}
 if ($file.url -notlike 'https://dl.polyhaven.org/file/ph-assets/Models/*/tree_small_02/tree_small_02_*'){throw $name}
 $target=Join-Path $dir ([IO.Path]::GetFileName($file.url))
 if (!(Test-Path $target) -or (Get-Item $target).Length -ne $file.size) {
   Invoke-WebRequest -Uri $file.url -OutFile $target -UserAgent 'Fellwater texture import / UE5' -MaximumRetryCount 2
 }
 if ((Get-Item $target).Length -ne $file.size -or (Get-FileHash -LiteralPath $target -Algorithm MD5).Hash -ne $file.md5){throw $file.url}
 "$target $($file.size)"
}

Add-Type -AssemblyName PresentationCore
function Write-ModelInput($file, $dest) {
 $source=[Windows.Media.Imaging.BitmapImage]::new()
 $source.BeginInit()
 $source.CacheOption='OnLoad'
 $source.UriSource=[Uri]$file
 $source.DecodePixelWidth=2048
 $source.EndInit()
 if($source.PixelHeight -ne 2048) {throw $file}
 $rgb=[Windows.Media.Imaging.FormatConvertedBitmap]::new($source,[Windows.Media.PixelFormats]::Bgr24,$null,0)
 $png=[Windows.Media.Imaging.PngBitmapEncoder]::new()
 $png.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($rgb))
 $stream=[IO.File]::Open($dest,'Create')
 try{$png.Save($stream)} finally{$stream.Dispose()}
}

$neural=Join-Path $stage 'Neural'
New-Item -ItemType Directory -Force -Path $neural | Out-Null
$inputs=@{
    'tree_small_02_diff_1k'="$dir\tree_small_02_diff_2k.jpg"
    'tree_small_02_branch_diff_1k'="$root\ArtSource\TreeSmall02\tree_small_02_branch_diff_1k.jpg"
    'tree_small_02_leaves_diff_1k'="$root\ArtSource\TreeSmall02\tree_small_02_leaves_diff_1k.jpg"
    'Leather_BaseColor'="$root\ArtSource\Knight\Surfaces\Leather_BaseColor.png"
    'Steel_BaseColor'="$root\ArtSource\Knight\Surfaces\Steel_BaseColor.png"
    'Harness_Color4K'="$root\ArtSource\Knight\Harness_1.jpeg"
}
foreach ($row in (Import-Csv -LiteralPath "$PSScriptRoot\surfaces.csv")) {
    if ($row.enhance -ne '1') {continue}
    $name=Split-Path $row.package -Leaf
    if ($name -notmatch '^[a-zA-Z0-9_]+$') {throw $name}
    $target=Join-Path $neural "$name.png"
    if (Test-Path -LiteralPath $target) {continue}
    $src=$inputs[$name]
    if (!$src) {
        # The high-frequency branch uses a 2K input. Unreal retains the full scan separately.
        $src=Join-Path $stage 'Input2048.png'
        Write-ModelInput "$stage\Input\$name.png" $src
    }
    & $tool -i $src -o "$stage\Result.png" -n realesrgan-x4plus -m $models -s 4 -t 256 -j '1:1:1' -f png
    if ($LASTEXITCODE -ne 0) {throw "Model failed for $name"}
    Move-Item -LiteralPath "$stage\Result.png" -Destination $target
}
