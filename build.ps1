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
    [ValidateRange(0.001, 100000)][double]$max_size_mb = 44
)
$ErrorActionPreference = 'Stop'
function invoke_checked {
    param([string]$program, [string[]]$arguments)
    & $program @arguments
    if ($LASTEXITCODE -ne 0) { throw "$program exited with code $LASTEXITCODE" }
}
function find_tool {
    param([string]$name, [string]$candidate)
    if ($candidate -and (Test-Path -LiteralPath $candidate -PathType Leaf)) { return $candidate }
    $tool = Get-Command $name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$tool) { throw "Missing $name. Install it and add it to PATH." }
    return $tool.Source
}
$cpp = Join-Path $PSScriptRoot 'BNMExplorerDEBUG/app/src/main/cpp'
$gradle = Get-Content -Raw -LiteralPath (Join-Path $cpp '../../../build.gradle')
if ($gradle -notmatch "cmake\s*\{[^}]*version\s+'([^']+)'") { throw 'Cannot find CMake version in app/build.gradle' }
$cmake_version = $Matches[1]
if ($gradle -notmatch 'minSdk\s+(\d+)') { throw 'Cannot find minSdk in app/build.gradle' }
$platform = $Matches[1]
$sdk = $env:ANDROID_SDK_ROOT
if (!$sdk) { $sdk = $env:ANDROID_HOME }
if (!$sdk -and $env:LOCALAPPDATA) { $sdk = Join-Path $env:LOCALAPPDATA 'Android/Sdk' }
if (!$sdk) { throw 'Set ANDROID_SDK_ROOT to the SDK folder.' }
$ndk = $env:ANDROID_NDK_HOME
if (!$ndk) { $ndk = $env:ANDROID_NDK_ROOT }
if (!$ndk) {
    $ndk_path = Join-Path $sdk 'ndk'
    if (Test-Path -LiteralPath $ndk_path) {
        $ndk = Get-ChildItem -LiteralPath $ndk_path -Directory | Where-Object { $_.Name -match '^\d+(\.\d+){1,3}$' } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty FullName
    }
}
if (!$ndk) { throw 'Install an Android NDK or set ANDROID_NDK_HOME.' }
$toolchain = Join-Path $ndk 'build/cmake/android.toolchain.cmake'
$strip = Join-Path $ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
foreach ($file in @($toolchain,$strip,"$cpp/CMakeLists.txt","$cpp/extern/OpenSSL/$abi/lib/libcrypto.a","$cpp/extern/OpenSSL/$abi/lib/libssl.a","$cpp/extern/OpenSSL/$abi/include/openssl/ssl.h")) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing build input $file. Check the Windows NDK and ARM64 dependencies." }
}
$cmake = find_tool 'cmake.exe' "$sdk/cmake/$cmake_version/bin/cmake.exe"
$ninja = find_tool 'ninja.exe' "$sdk/cmake/$cmake_version/bin/ninja.exe"
$python = find_tool 'python.exe' ''
$limit = $max_size_mb.ToString([Globalization.CultureInfo]::InvariantCulture)
$work = Join-Path ([IO.Path]::GetTempPath()) ('bnm-' + [guid]::NewGuid().ToString('N'))
$size = Join-Path $PSScriptRoot 'tools/size.py'
try {
    invoke_checked $python @('-B',"$PSScriptRoot/tools/docs.py")
    invoke_checked $python @($size,'--max_size_mb',$limit)
    invoke_checked $cmake @('-S',$cpp,'-B',$work,'-G','Ninja',"-DCMAKE_MAKE_PROGRAM=$ninja","-DCMAKE_TOOLCHAIN_FILE=$toolchain","-DANDROID_PLATFORM=android-$platform","-DANDROID_ABI=$abi",'-DANDROID_STL=c++_static',"-DCMAKE_BUILD_TYPE=$configuration")
    invoke_checked $cmake @('--build',$work,'--target','BNMExplorer','--parallel','2')
    $library = Join-Path $work 'libBNMExplorer.so'
    invoke_checked $strip @('--strip-unneeded',$library)
    $output_folder = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($output_folder)
    [IO.Directory]::CreateDirectory($output_folder) | Out-Null
    $saved_library = Join-Path $output_folder 'libBNMExplorer.so'
    Copy-Item -LiteralPath $library -Destination $saved_library -Force
    $library_bytes = (Get-Item -LiteralPath $saved_library).Length
    Write-Host "Saved $saved_library ($library_bytes bytes)"
    if ($library_bytes -ge [math]::Floor($max_size_mb * 1000000)) {
        Write-Warning "Local library retained. Release ZIP skipped because the library exceeds or meets the $limit MB limit."
        exit 1
    }
    $name = "BNMExplorer-$configuration-$abi.zip"
    invoke_checked $python @($size,'--max_size_mb',$limit,'--library',$library,'--output',"$work/$name")
    Copy-Item -LiteralPath "$work/$name" -Destination $output_folder -Force
} finally {
    if (Test-Path -LiteralPath $work) { Remove-Item -LiteralPath $work -Recurse -Force }
}
