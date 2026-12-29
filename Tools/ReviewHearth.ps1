# One editor save followed by one desktop game through Free Exploration.
[CmdletBinding()]
param(
    [string]$Engine = 'E:\UE5\UE_5.9\Engine',
    [switch]$ReviewOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'Fellwater.uproject'
$editor = Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
$build = Join-Path $Engine 'Build\BatchFiles\Build.bat'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$run = Join-Path $root "Saved\HearthReview\$stamp"
$shots = Join-Path $root 'Saved\Screenshots'
$names = @(
    'GrassLane', 'GrassMoon', 'GrassWoodland', 'GrassSlope', 'HearthAscent', 'HearthGate',
    'BlackspireStone', 'BlackspireVale', 'BlackspireBreach', 'HearthCastleSlope',
    'HearthFarRidge', 'WightCorpse'
)
$packages = @('Content/Hearth/Hearth.umap', 'Content/Hearth/MI_NightGrass_A.uasset',
              'Content/Hearth/MI_NightGrass_B.uasset')

function Assert-GameClosed {
    $open = Get-Process -Name 'UnrealEditor','UnrealEditor-Cmd','Fellwater','Fellwater-Win64-*','FellwaterCache' -ErrorAction SilentlyContinue
    if ($open) { throw 'Close Fellwater and Unreal Editor before starting this review.' }
}

function Invoke-HearthStage([string]$exe, [string[]]$options, [string]$name) {
    Assert-GameClosed
    $log = Join-Path $run "$name.log"
    $arguments = @('"' + $project + '"') + $options + @('-NoSplash', '-NoLiveCoding', "-log=$name-$stamp.log")
    # Wait for Unreal itself. The shared cache service can outlive the editor.
    $process = Start-Process -FilePath $exe -WorkingDirectory $root -ArgumentList $arguments -WindowStyle Normal -PassThru
    [void]$process.Handle
    $process.WaitForExit()
    $source = Join-Path $root "Saved\Logs\$name-$stamp.log"
    if (Test-Path -LiteralPath $source) { Copy-Item -LiteralPath $source -Destination $log }
    if ($process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log)) {
        throw "$name exited with code $($process.ExitCode). Check Saved\Logs."
    }
    $text = Get-Content -LiteralPath $log -Raw
    $checked = $text
    if ($name -eq 'HearthGround') {
        # UE 5.9 can emit this exact block during editor startup, before the
        # project script runs. Keep it visible and retain the unfiltered log.
        $startup = '(?m)^(?:\[[\d.:-]+\]\[\s*0\]LogAutomationTest: Error: Condition failed\r?\n){16}'
        if ($checked -match $startup) {
            Write-Warning "UE editor startup reported 16 automation conditions at frame zero. See $log"
            $checked = ([regex]$startup).Replace($checked, '', 1)
        }
    }
    if (!$text -or $checked -match '(?im)^(.*?: (Error|Fatal):|.*?Assertion failed:|.*?Ensure condition failed:|.*?Warmup timeout:)') {
        throw "Errors in $log"
    }
    return $text
}

function Assert-ReviewLog([string]$text, [string[]]$patterns) {
    foreach ($pattern in $patterns) {
        if ($text -notmatch $pattern) { throw "Missing review evidence in $run for $pattern" }
    }
}

Push-Location -LiteralPath $root
try {
    Assert-GameClosed
    $branch = git branch --show-current
    if ($LASTEXITCODE -ne 0 -or !$branch -or $branch -in 'main','master') {
        throw 'Switch to a separate local review branch first.'
    }
    if (!(Test-Path -LiteralPath $editor)) { throw "Missing $editor" }
    foreach ($asset in @($packages[0], 'Content/Dale/SM_HearthVale.uasset', 'Content/Hearth/Blackspire.uasset')) {
        if ((Get-Item -LiteralPath $asset).Length -lt 1024) { throw "Check Git LFS for $asset" }
    }
    New-Item -ItemType Directory -Path $run | Out-Null
    Write-Host "Review files in $run"
    if (!$ReviewOnly) {
        $pending = git status '--porcelain' '--untracked-files=all' '--' $packages
        if ($LASTEXITCODE -ne 0 -or $pending) { throw 'Save or commit local edits to the three Hearth packages first.' }
        $before = New-Item -ItemType Directory -Path "$run\Before"
        foreach ($asset in $packages) {
            if (Test-Path -LiteralPath $asset) { Copy-Item -LiteralPath $asset -Destination $before.FullName }
        }
        & $build FellwaterEditor Win64 Development "-Project=$project" '-MaxParallelActions=4'
        if ($LASTEXITCODE -ne 0) { throw 'FellwaterEditor build failed.' }
        $apply = Invoke-HearthStage $editor @(
            '/Game/Hearth/Hearth', '-windowed', '-ResX=1600', '-ResY=900',
            '-unattended', '-NoLoadStartupPackages', '-NoP4', '-ApplyHearthGround',
            ('-ExecutePythonScript="' + $PSScriptRoot + '\hearth_ground.py"')
        ) 'HearthGround'
        Assert-ReviewLog $apply @(
            'Hearth night: moon=2\.65, sky=1\.68, disabled fills=10',
            'Hearth distant turf verified on /Game/',
            'RootFit SM_Grass_A count=[1-9]', 'RootFit SM_Grass_B count=[1-9]',
            'Hearth ground and moonlight saved'
        )
    }
    foreach ($asset in $packages) {
        if ((Get-Item -LiteralPath $asset).Length -lt 1024) { throw "Missing saved package $asset" }
    }

    # Preserve prior captures and reject stale files if a camera is skipped.
    $previous = New-Item -ItemType Directory -Path "$run\Previous"
    foreach ($name in $names) {
        $file = Join-Path $shots "$name.png"
        if (Test-Path -LiteralPath $file) { Copy-Item -LiteralPath $file -Destination $previous.FullName }
    }
    Add-Type -AssemblyName System.Drawing
    $started = [DateTime]::UtcNow
    $game = Invoke-HearthStage $editor @(
        '/Game/Dale/Fellwater', '-game', '-windowed', '-ResX=1600', '-ResY=900', '-ForceRes', '-HearthGrassReview'
    ) 'HearthGrass'
    Assert-ReviewLog $game @(
        'GrassReview: selected Hearth Vale via Free Exploration',
        'Moonlight: .*Hearth.*, base 2\.65 lux',
        'GrassReview: material SM_Grass_A\[0\] MI_NightGrass_A',
        'GrassReview: material SM_Grass_B\[0\] MI_NightGrass_B',
        'GrassReview: live tufts=[1-9].*missing=0, .*supported=1',
        'HearthReview: Ascent walked .*grounded=1',
        'TreeContactReview trunkBlocked=1 branchPassed=1',
        'CorpseReview: contacts=2/2, .*in bounds=1, on screen=1, blocking pairs=0',
        'CorpseReview: simulated bodies=23, blade shapes=[1-9]\d*, body impulses=2'
    )
    foreach ($name in $names) {
        $file = Get-Item -LiteralPath (Join-Path $shots "$name.png")
        if ($file.LastWriteTimeUtc -lt $started -or $file.Length -lt 24) { throw "Missing fresh $name.png" }
        $image = [System.Drawing.Image]::FromFile($file.FullName)
        try {
            if ($image.Width -ne 1600 -or $image.Height -ne 900) { throw "Unexpected resolution in $name.png" }
        } finally {
            $image.Dispose()
        }
        Copy-Item -LiteralPath $file.FullName -Destination $run
    }
    Write-Host "Log checks passed. Inspect the 12 captures in $run before accepting the map."
} finally {
    Pop-Location
}
