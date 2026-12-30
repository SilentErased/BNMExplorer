# ./build.ps1
# Package the LuaBNM extension as a .vsix
[CmdletBinding()]
param([string]$output_folder = (Join-Path $PSScriptRoot 'dist'))
$ErrorActionPreference = 'Stop'
$node = Get-Command node -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if (!$node) { throw 'Install Node.js 18 or newer and add it to PATH.' }
& $node.Source (Join-Path $PSScriptRoot 'tools/build_vsix.js') $output_folder
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
