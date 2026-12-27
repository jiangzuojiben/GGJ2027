[CmdletBinding()]
param(
    [ValidateSet('Build','Open','Check','Play','Look','MetaHuman','Fab','Package')]
    [string]$Action = 'Check',
    [string]$EngineRoot = $env:UE_59_ROOT,
    [switch]$RequireSignIn
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'GGJ2027.uproject'
if ($Action -eq 'Look') {
    & python "$PSScriptRoot/ue_look.py"
    exit $LASTEXITCODE
}
$checkAction = 'Check','Play','MetaHuman','Fab' | Where-Object { $_ -eq $Action }
if ($checkAction) {
    $checkArgs = @($checkAction)
    if ($Action -eq 'Fab' -and $RequireSignIn) {
        $checkArgs += '--require-sign-in'
    }
    & python "$PSScriptRoot/ue_checks.py" @checkArgs
    exit $LASTEXITCODE
}
if (!$EngineRoot) {
    $EngineRoot = @(
        (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue).InstalledDirectory
        "$HOME/Epic Games/UE_5.9"
        "$env:ProgramFiles/Epic Games/UE_5.9"
    ) | Where-Object { $_ -and (Test-Path "$_/Engine/Binaries/Win64/UnrealEditor.exe") } | Select-Object -First 1
}
if (!(Test-Path "$EngineRoot/Engine/Binaries/Win64/UnrealEditor.exe")) {
    throw 'Set UE_59_ROOT to the UE_5.9 installation folder.'
}
$engine = "$EngineRoot/Engine"
switch ($Action) {
    'Open' {
        if (Get-NetTCPConnection -LocalPort 8028 -State Listen -ErrorAction SilentlyContinue) {
            & python "$PSScriptRoot/ue_mcp.py"
            exit $LASTEXITCODE
        }
        $cached = Join-Path $root 'Saved/AgentSetup/VerifyEnv'
        if (!$env:UE_PIPINSTALL_PATH -and
            (Test-Path "$cached/Scripts/python.exe") -and
            (Test-Path "$cached/Lib/site-packages/torch/version.py")) {
            $env:UE_PIPINSTALL_PATH = $cached
        }
        Start-Process "$engine/Binaries/Win64/UnrealEditor.exe" -ArgumentList ('"' + $project + '"')
    }
    'Build' {
        & "$engine/Build/BatchFiles/Build.bat" GGJ2027Editor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
        exit $LASTEXITCODE
    }
    'Package' {
        $output = Join-Path $root ("Saved/Packages/" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
        & "$engine/Build/BatchFiles/RunUAT.bat" BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$output" -utf8output
        exit $LASTEXITCODE
    }
}
