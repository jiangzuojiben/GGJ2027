[CmdletBinding()]
param(
    [switch]$InstallMissing,
    [string]$Version = 'v1.4.0'
)
$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^v\d+\.\d+\.\d+$') { throw 'Expected a Canvas version such as v1.4.0' }
$canvas = Join-Path $env:LOCALAPPDATA UnrealCanvas
$base = "$canvas/Builds/$Version"
$manifest = "$base/merlin-release.json"
if (!(Test-Path "$base/unrealcanvas-server.exe") -or !(Test-Path $manifest)) {
    throw "Open Unreal Canvas and install $Version first."
}
$assets = "$canvas/Assets"
$items = (Get-Content $manifest -Raw | ConvertFrom-Json).assets.items
if (!$items) { throw 'No asset entries in this manifest' }
if ($InstallMissing) {
    & python "$base/Scripts/install-assets.py" --manifest $manifest --local-root $assets
    if ($LASTEXITCODE) { throw "Model installer exited with $LASTEXITCODE" }
}
$failed = @()
foreach ($item in $items) {
    $file = $item.platforms.'windows-x64'
    if (!$file) { $file = $item.platforms.all }
    if (!$file) { continue }
    $path = Join-Path "$assets/AIModels" $file.dest
    $ok = $false
    if ($item.kind -eq 'archive') {
        $marker = "$assets/AIModels/.merlin-assets/$($item.id).json"
        if ((Test-Path $marker) -and (Test-Path "$path/src")) {
            $ok = (Get-Content $marker -Raw | ConvertFrom-Json).sha256 -eq $file.sha256
        }
    } elseif (Test-Path -LiteralPath $path -PathType Leaf) {
        $ok = ((Get-Item $path).Length -eq $file.size) -and
            ((Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash -eq $file.sha256)
    }
    if (!$ok) { $failed += $item.id }
    [pscustomobject]@{ Asset=$item.id; Valid=$ok; Check=$(if ($item.kind -eq 'archive') {'Install receipt + src'} else {'Size + SHA256'}) }
}
if ($failed.Count) { throw "Missing or invalid Canvas components: $($failed -join ', ')" }
