param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",

    [string]$Plugin = ""
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$solution = Join-Path $root "POEFixerPlugins.sln"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"

if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found. Install Visual Studio 2022 or Build Tools 2022."
}

$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find "MSBuild\Current\Bin\MSBuild.exe" | Select-Object -First 1
if (-not $msbuild) {
    throw "MSBuild not found. Install Visual Studio 2022 or Build Tools 2022 with C++ workload."
}

if ($Plugin) {
    $project = Join-Path $root "plugins\$Plugin\$Plugin.vcxproj"
    if (-not (Test-Path $project)) {
        throw "Plugin project not found: $project"
    }
    & $msbuild $project /m /p:Configuration=$Configuration /p:Platform=x64
} else {
    & $msbuild $solution /m /p:Configuration=$Configuration /p:Platform=x64
}

if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

Write-Host "Built $Configuration x64"
if ($Plugin) {
    Write-Host (Join-Path $root "x64\$Configuration\Plugins\$Plugin\$Plugin.dll")
} else {
    Get-ChildItem (Join-Path $root "plugins") -Directory |
        ForEach-Object {
            $name = $_.Name
            $dll = Join-Path $root "x64\$Configuration\Plugins\$name\$name.dll"
            if (Test-Path $dll) {
                Write-Host $dll
            }
        }
}
