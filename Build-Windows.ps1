[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $EngineRoot,
    [string] $ArchiveDirectory = (Join-Path $PSScriptRoot 'Builds/Windows-0.3.0')
)

$ErrorActionPreference = 'Stop'
$EngineRoot = (Resolve-Path -LiteralPath $EngineRoot).Path
$version = Get-Content -Raw (Join-Path $EngineRoot 'Engine/Build/Build.version') | ConvertFrom-Json
if ($version.MajorVersion -ne 5 -or $version.MinorVersion -ne 9 -or $version.PatchVersion -ne 0) {
    throw 'This prototype targets Unreal Engine 5.9.0.'
}

$project = Join-Path $PSScriptRoot 'MechanicusExpedition.uproject'
$archive = $ArchiveDirectory
$uat = Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat'

& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -build -cook "-AdditionalCookerOptions=-SkipZenStore" -stage -pak -iostore -package -archive "-archivedirectory=$archive" -unattended -utf8output -map=/Engine/Maps/Entry
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}
