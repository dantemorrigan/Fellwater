# Prepare the tileable scans for the paths and decal materials.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$UpscalerDirectory)
$ErrorActionPreference = 'Stop'
$tool = Join-Path $UpscalerDirectory 'realesrgan-ncnn-vulkan.exe'
$models = Join-Path $UpscalerDirectory 'models'
$root = Split-Path -Parent $PSScriptRoot
$art = Join-Path $root 'ArtSource\Footing'
New-Item -ItemType Directory -Path $art -Force | Out-Null
$agent = 'Fellwater terrain materials / UE 5.9'
Add-Type -AssemblyName PresentationCore

function Get-SurfaceScan($file, $destination) {
    if ($file.url -notlike 'https://dl.polyhaven.org/file/ph-assets/Textures/*') { throw $file.url }
    if (!(Test-Path -LiteralPath $destination)) {
        Invoke-WebRequest -Uri $file.url -UserAgent $agent -OutFile $destination -MaximumRetryCount 2
    }
    if ((Get-Item -LiteralPath $destination).Length -ne $file.size -or
        (Get-FileHash -LiteralPath $destination -Algorithm MD5).Hash -ne $file.md5) {
        throw "Incomplete scan: $destination"
    }
}

function Write-SurfacePng($image, $path) {
    $encoder = [Windows.Media.Imaging.PngBitmapEncoder]::new()
    $encoder.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($image))
    $out = [IO.File]::Open($path, 'CreateNew')
    try { $encoder.Save($out) } finally { $out.Dispose() }
}

function Expand-ScanTile($path, $output) {
    # Wrap 32 source texels at each edge before inference. The centre crop
    # keeps the scan registered with its unmodified normal and ARM maps.
    $source = [Windows.Media.Imaging.BitmapImage]::new([uri]$path)
    if ($source.PixelWidth -ne 2048 -or $source.PixelHeight -ne 2048) { throw $path }
    $pixels = [Windows.Media.Imaging.FormatConvertedBitmap]::new($source,[Windows.Media.PixelFormats]::Bgr24,$null,0)
    $tile = [byte[]]::new(2112*2112*3)
    foreach ($row in 0,32,2080) {
        foreach ($col in 0,32,2080) {
            $rect = [Windows.Int32Rect]::new(($col+2016)%2048,($row+2016)%2048,
                $(if ($col -eq 32) {2048} else {32}),$(if ($row -eq 32) {2048} else {32}))
            $pixels.CopyPixels($rect,$tile,2112*3,($row*2112+$col)*3)
        }
    }
    $stage = Join-Path $root ('Saved\Footing-' + [guid]::NewGuid())
    New-Item -ItemType Directory -Path $stage | Out-Null
    $wrapped = Join-Path $stage 'wrap.png'
    $raw = Join-Path $stage 'result.png'
    try {
        Write-SurfacePng ([Windows.Media.Imaging.BitmapSource]::Create(2112,2112,96,96,$pixels.Format,$null,$tile,2112*3)) $wrapped
        & $tool -i $wrapped -o $raw -n realesrgan-x4plus -m $models -s 4 -t 256 -j '1:1:1' -f png
        if ($LASTEXITCODE -ne 0) { throw "Real-ESRGAN failed for $path" }
        $image = [Windows.Media.Imaging.BitmapImage]::new()
        $image.BeginInit()
        $image.CacheOption = 'OnLoad'
        $image.UriSource = [uri]$raw
        $image.DecodePixelWidth = 4224
        $image.EndInit()
        $crop = [Windows.Media.Imaging.CroppedBitmap]::new($image,[Windows.Int32Rect]::new(64,64,4096,4096))
        Write-SurfacePng $crop $output
    } finally {
        foreach ($temp in $raw,$wrapped) {
            if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
        }
        Remove-Item -LiteralPath $stage
    }
}

foreach ($name in 'brown_mud_leaves_01','rock_ground_02','leafy_grass') {
    $files = Invoke-RestMethod "https://api.polyhaven.com/files/$name" -UserAgent $agent
    $scan = Join-Path $art "${name}_diff_2k.jpg"
    $target = Join-Path $art "${name}_color_4k.png"
    Get-SurfaceScan $files.Diffuse.'2k'.jpg $scan
    Get-SurfaceScan $files.nor_dx.'4k'.jpg (Join-Path $art "${name}_nor_dx_4k.jpg")
    $packed = if ($name -eq 'leafy_grass') { 'Mask' } else { 'arm' }
    Get-SurfaceScan $files.$packed.'2k'.jpg (Join-Path $art "${name}_$($packed.ToLower())_2k.jpg")
    if (!(Test-Path -LiteralPath $target)) { Expand-ScanTile $scan $target }
    Write-Output "$name 4K ready"
}
