# Installs the pinned build tools into .toolchain/ in the repository (nothing outside it is touched):
#
#   .toolchain/zig          zig.exe: the build (build.zig), its compiler for Zig and C, and the linker
#   .toolchain/zls          zls.exe: the Zig language server for the editor, matching that zig
#   .toolchain/sdl3         SDL3's MinGW development package: headers, import library, SDL3.dll (the games' window)
#
#   tools\bootstrap.cmd                 # or: powershell -ExecutionPolicy Bypass -File tools\bootstrap.ps1
#
# Re-running is cheap: a tool whose pinned version is already installed is skipped. To move to a new
# version, change its entry below (version, url, sha256) and run the script again.
# Keep this file ASCII: Windows PowerShell 5.1 reads BOM-less files as ANSI.

param(
  [switch]$Force  # reinstall even when the pinned version is present
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$tools = @(
  @{
    name    = 'zig'
    version = '0.17.1'
    url     = 'https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip'
    sha256  = 'b03f477a1943673e02aca0f570e8030dffd536ce1f45cbc4d3326ec31159562e'
    check   = 'zig.exe'
  },
  @{
    # the language server for the editor (Zed, VS Code, ...): its version must match zig's
    name    = 'zls'
    version = '0.17.0'
    url     = 'https://builds.zigtools.org/zls-x86_64-windows-0.17.0.zip'
    sha256  = 'b0e557b13032322f530a818ea4eb899a51a2e738808397a8cf3868fd56b73972'
    check   = 'zls.exe'
  },
  @{
    # SDL3's MinGW development package: headers, import library and SDL3.dll (the build uses i686-w64-mingw32)
    name    = 'sdl3'
    version = '3.4.22'
    url     = 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-mingw.zip'
    sha256  = '18ae5d4d6fd5ee3d2f1b1333d317f849a3e0ac4dc1c607e2d8adc20a652ad24f'
    check   = 'i686-w64-mingw32/bin/SDL3.dll'
  }
)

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

  # Release zips either contain one top-level folder (zig) or the files themselves.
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
Write-Host 'Done. Build with:'
Write-Host '  .toolchain\zig\zig build stage -Dfix-16bpp -Dframe-dump'
