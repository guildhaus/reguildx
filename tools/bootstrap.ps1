# Installs the pinned build tools into .toolchain/ in the repository (nothing outside it is touched):
#
#   .toolchain/llvm-mingw   clang + lld + mingw-w64 headers/CRT (used by cmake/llvm-mingw-i686.cmake)
#   .toolchain/ninja        ninja.exe (picked up by the toolchain file as CMAKE_MAKE_PROGRAM)
#   .toolchain/cmake        cmake.exe for the command line (CLion keeps its bundled CMake)
#
#   tools\bootstrap.cmd                 # or: powershell -ExecutionPolicy Bypass -File tools\bootstrap.ps1
#   tools\bootstrap.cmd -SkipCMake      # CLion only: its bundled CMake is enough
#
# Re-running is cheap: a tool whose pinned version is already installed is skipped. To move to a new
# version, change its entry below (version, url, sha256) and run the script again.
# Keep this file ASCII: Windows PowerShell 5.1 reads BOM-less files as ANSI.

param(
  [switch]$SkipCMake,
  [switch]$Force  # reinstall even when the pinned version is present
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$tools = @(
  @{
    name    = 'llvm-mingw'
    version = '20261117'
    url     = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-x86_64.zip'
    sha256  = '4d002e330a0f703625aa5ccbc37e96f8f824413e163bfc7336774aabd2c3a412'
    check   = 'bin/i686-w64-mingw32-clang.exe'
  },
  @{
    name    = 'ninja'
    version = '1.13.2'
    url     = 'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip'
    sha256  = '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65'
    check   = 'ninja.exe'
  },
  @{
    name    = 'cmake'
    version = '4.5.1'
    url     = 'https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip'
    sha256  = 'bfe6eadb245dc8213e0d3feea316b520cb2aae92f5667ffd76059ba6b05c430c'
    check   = 'bin/cmake.exe'
  }
)
if ($SkipCMake) { $tools = $tools | Where-Object { $_.name -ne 'cmake' } }

$root = Join-Path (Split-Path -Parent $PSScriptRoot) '.toolchain'
$tmp = Join-Path $root '.tmp'
New-Item -ItemType Directory -Force $root | Out-Null

foreach ($t in $tools) {
  $dest = Join-Path $root $t.name
  $stamp = Join-Path $dest '.version'
  if (-not $Force -and (Test-Path $stamp) -and ((Get-Content $stamp -Raw).Trim() -eq $t.version) -and
      (Test-Path (Join-Path $dest $t.check))) {
    Write-Host "$($t.name) $($t.version): already installed"
    continue
  }

  Write-Host "$($t.name) $($t.version): downloading $($t.url)"
  if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
  New-Item -ItemType Directory -Force $tmp | Out-Null
  $zip = Join-Path $tmp 'download.zip'
  & curl.exe -fsSL --retry 3 -o $zip $t.url
  if ($LASTEXITCODE -ne 0) { throw "download failed: $($t.url)" }

  # .NET instead of Get-FileHash: Windows PowerShell started from pwsh 7 inherits a PSModulePath that hides it.
  $sha = [System.Security.Cryptography.SHA256]::Create()
  $fs = [System.IO.File]::OpenRead($zip)
  try { $hash = -join ($sha.ComputeHash($fs) | ForEach-Object { $_.ToString('x2') }) } finally { $fs.Dispose(); $sha.Dispose() }
  if ($hash -ne $t.sha256) { throw "$($t.name): SHA-256 mismatch (got $hash, expected $($t.sha256))" }

  $out = Join-Path $tmp 'x'
  New-Item -ItemType Directory -Force $out | Out-Null
  & tar.exe -xf $zip -C $out
  if ($LASTEXITCODE -ne 0) { throw "$($t.name): extracting failed" }

  # Release zips either contain one top-level folder (llvm-mingw, cmake) or the files themselves (ninja).
  $entries = @(Get-ChildItem -Force $out)
  $src = if ($entries.Count -eq 1 -and $entries[0].PSIsContainer) { $entries[0].FullName } else { $out }
  if (-not (Test-Path (Join-Path $src $t.check))) { throw "$($t.name): $($t.check) not found in the archive" }

  if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
  Move-Item $src $dest
  Set-Content -NoNewline -Encoding ascii $stamp $t.version
  Remove-Item -Recurse -Force $tmp
  Write-Host "$($t.name) $($t.version): installed in $dest"
}

Write-Host ''
Write-Host 'Done. Configure with:'
if ($SkipCMake) {
  Write-Host '  cmake --preset play          (or open the project in CLion and pick the play profile)'
} else {
  Write-Host '  .toolchain\cmake\bin\cmake --preset play   (or open the project in CLion and pick the play profile)'
}
Write-Host 'Build directories configured with other tools keep them: delete build-cmake/ (CLion: Reset Cache and Reload).'
