# Install only the source plugin and the Win64 DX12 runtime from AMD's UE-FSR-4_1_2.zip.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Archive)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$destination = Join-Path $root 'Plugins\AMD\FSR'
if (Test-Path -LiteralPath $destination) { throw "FSR is already installed at $destination" }

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archivePath = (Resolve-Path -LiteralPath $Archive).Path
$relativeStage = 'Saved/FSR-' + [guid]::NewGuid().ToString('N')
$stage = Join-Path $root $relativeStage
$prefix = 'UE-FSR-4_1_2/FSR-580/'
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    $zip = [IO.Compression.ZipFile]::OpenRead($archivePath)
    try {
        foreach ($entry in $zip.Entries) {
            if (!$entry.Name -or !$entry.FullName.StartsWith($prefix)) { continue }
            $path = $entry.FullName.Substring($prefix.Length)
            if ($path -eq 'LICENSE.txt') {
                $relative = $path
            } elseif ($path -match '^FSR/(FSR\.uplugin|(?:Source|Shaders|Resources)/.+)$') {
                $relative = $Matches[1]
            } else { continue }
            if ($relative -match '/docs/' -and $relative -notmatch '/docs/license\.md$') { continue }
            if ($relative -match '/signedbin/' -and
                $relative -notmatch '/amd_fidelityfx_(loader_dx12\.(dll|lib)|(upscaler|framegeneration)_dx12\.dll)$') { continue }

            $target = [IO.Path]::GetFullPath((Join-Path $stage $relative))
            if (!$target.StartsWith($stage + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Invalid archive path' }
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target)
        }
    } finally { $zip.Dispose() }

    # Check the exact source files, license notices, shaders and signed SDK binaries before patching.
    $manifest = [string[]]@(Get-ChildItem -LiteralPath $stage -Recurse -File | ForEach-Object {
        $_.FullName.Substring($stage.Length + 1).Replace('\', '/') + ' ' + (Get-FileHash -LiteralPath $_.FullName).Hash
    })
    [Array]::Sort($manifest, [StringComparer]::Ordinal)
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $digest = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($manifest -join "`n"))).Replace('-', '')
    } finally { $sha.Dispose() }
    if ($digest -ne 'C96F669D32258A589A70F5CE181DB652DE6744ECEE320A5974E94241CB743BA6') {
        throw 'Unexpected FSR files. Use the original UE-FSR-4_1_2.zip from AMD GPUOpen.'
    }

    # Keep the AMD source in CRLF format, including on clones with core.autocrlf disabled.
    $patch = [IO.File]::ReadAllText("$PSScriptRoot\FSR-5.9.patch").Replace("`r`n", "`n")
    $patch | git -C $root -c core.autocrlf=true apply --unidiff-zero "--directory=$relativeStage" -
    if ($LASTEXITCODE -ne 0 -or (Get-Content -LiteralPath "$stage\FSR.uplugin" -Raw | ConvertFrom-Json).EngineVersion -ne '5.9.0') {
        throw 'Failed to apply the UE 5.9 compatibility patch.'
    }
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($destination)) | Out-Null
    [IO.Directory]::Move($stage, $destination)
    Write-Output "Installed AMD FSR 4.1.2 for UE 5.9 in $destination"
} finally {
    if (Test-Path -LiteralPath $stage) {
        $resolved = (Resolve-Path -LiteralPath $stage).Path
        if ($resolved -eq [IO.Path]::GetFullPath($stage)) { Remove-Item -LiteralPath $resolved -Recurse -Force }
    }
}
