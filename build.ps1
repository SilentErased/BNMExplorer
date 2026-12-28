# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                      ./build.ps1
#         Build and package the Android library

[CmdletBinding()]
param(
    [ValidateSet('Release','Debug')][string]$configuration = 'Release',
    [ValidateSet('arm64-v8a')][string]$abi = 'arm64-v8a',
    [string]$output_folder = (Join-Path $PSScriptRoot 'dist'),
    [ValidateRange(0, 1024)][int]$jobs = 0,
    [ValidateSet('compact','balanced')][string]$size_profile = 'compact',
    [ValidateRange(0, 1024)][int]$native_jobs = 0,
    [ValidateRange(0, 1024)][int]$lto_jobs = 0,
    [string]$build_dir = '',
    [string]$ndk = '',
    [string]$unity_version = 'all',
    [switch]$with_rewind = $true,
    [ValidateRange(0.001, 100000)][double]$rewind_max_size_mb = 30
)

$ErrorActionPreference = 'Stop'
$python = Get-Command python, python3, py -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if (!$python) { throw 'Install Python 3 and add it to PATH.' }
$arguments = @((Join-Path $PSScriptRoot 'tools/build_android.py'), '--configuration', $configuration, '--unity_version', $unity_version, '--abi', $abi, '--output_folder', $output_folder, '--jobs', ([string]$jobs), '--size_profile', $size_profile, '--native_jobs', ([string]$native_jobs), '--lto_jobs', ([string]$lto_jobs))
if ($build_dir) { $arguments += @('--build_dir', $build_dir) }
if ($ndk) { $arguments += @('--ndk', $ndk) }
if ($with_rewind) { $arguments += '--with_rewind' } else { $arguments += '--without_rewind' }
if ($with_rewind) { $arguments += @('--rewind_max_size_mb', $rewind_max_size_mb.ToString([Globalization.CultureInfo]::InvariantCulture)) }
if ($python.Name -in @('py','py.exe')) { $arguments = @('-3') + $arguments }
& $python.Source @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
