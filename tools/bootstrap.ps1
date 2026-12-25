# Sets up the repository (nothing outside it is touched):
#
#   .toolchain/zig        the pinned zig: the build (build.zig), its compiler for Zig and C, and the linker
#   .toolchain/game-dir   the path of the game install (The Guild Gold), which the build reads and never writes
#
# Everything else (SDL3, the decoders' headers, ZLS) is a dependency in build.zig.zon, fetched by `zig build`.
#
#   tools\bootstrap.cmd "C:\Program Files\GOG Galaxy\Games\The Guild Gold"
#   tools\bootstrap.cmd -NoGame    zig only: enough for `zig build`, `test` and `dist` (the release workflow)
#
# Re-running is cheap: the pinned zig already installed is skipped, and without a path the saved one is kept
# (asked for when there is none). To move to a new zig, change $version, $url and $sha256 below.
# Keep this file ASCII: Windows PowerShell 5.1 reads BOM-less files as ANSI.

param(
  [string]$GameDir,  # the game install (its folder holds GildeGold.exe and Resources\forms.bin0)
  [switch]$Force,    # reinstall zig even when the pinned version is present
  [switch]$NoGame    # no game install: skip asking for one (forms, assets, stage and run need it)
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$version = '0.17.1'
$url     = 'https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip'
$sha256  = 'b03f477a1943673e02aca0f570e8030dffd536ce1f45cbc4d3326ec31159562e'

$root = Join-Path (Split-Path -Parent $PSScriptRoot) '.toolchain'
New-Item -ItemType Directory -Force $root | Out-Null

# ---- the game install ----------------------------------------------------------------------------------------
$saved = Join-Path $root 'game-dir'
if ($NoGame) {
  Write-Host 'game: none (-NoGame)'
} elseif (-not $GameDir -and (Test-Path $saved)) {
  Write-Host "game: $((Get-Content $saved -Raw).Trim())"
} else {
  if (-not $GameDir) { $GameDir = Read-Host 'Path to The Guild Gold install' }
  $GameDir = $GameDir.Trim().Trim('"')
  foreach ($f in 'GildeGold.exe', 'Resources\forms.bin0') {
    if (-not $GameDir -or -not (Test-Path -PathType Leaf (Join-Path $GameDir $f))) {
      throw "not a The Guild Gold install (no $f): $GameDir"
    }
  }
  $GameDir = ((Resolve-Path $GameDir).Path -replace '\\', '/').TrimEnd('/')
  # UTF-8 without BOM (Set-Content -Encoding utf8 writes one in Windows PowerShell 5.1)
  [System.IO.File]::WriteAllText($saved, $GameDir)
  Write-Host "game: $GameDir (saved in $saved)"
}

# ---- zig -----------------------------------------------------------------------------------------------------
$dest = Join-Path $root 'zig'
$stamp = Join-Path $dest '.version'
if (-not $Force -and (Test-Path $stamp) -and ((Get-Content $stamp -Raw).Trim() -eq $version) -and
    (Test-Path (Join-Path $dest 'zig.exe'))) {
  Write-Host "zig ${version}: already installed"
} else {
  $tmp = Join-Path $root '.tmp'
  if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
  New-Item -ItemType Directory -Force $tmp | Out-Null
  $zip = Join-Path $tmp 'download.zip'
  Write-Host "zig ${version}: downloading $url"
  & curl.exe -fsSL --retry 3 -o $zip $url
  if ($LASTEXITCODE -ne 0) { throw "download failed: $url" }

  # .NET instead of Get-FileHash: Windows PowerShell started from pwsh 7 inherits a PSModulePath that hides it.
  $sha = [System.Security.Cryptography.SHA256]::Create()
  $fs = [System.IO.File]::OpenRead($zip)
  try { $hash = -join ($sha.ComputeHash($fs) | ForEach-Object { $_.ToString('x2') }) } finally { $fs.Dispose(); $sha.Dispose() }
  if ($hash -ne $sha256) { throw "zig: SHA-256 mismatch (got $hash, expected $sha256)" }

  $out = Join-Path $tmp 'x'
  New-Item -ItemType Directory -Force $out | Out-Null
  & tar.exe -xf $zip -C $out
  if ($LASTEXITCODE -ne 0) { throw 'zig: extracting failed' }
  # the release zip holds one top-level folder
  $entries = @(Get-ChildItem -Force $out)
  $src = if ($entries.Count -eq 1 -and $entries[0].PSIsContainer) { $entries[0].FullName } else { $out }
  if (-not (Test-Path (Join-Path $src 'zig.exe'))) { throw 'zig: zig.exe not found in the archive' }

  if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
  Move-Item $src $dest
  Set-Content -NoNewline -Encoding ascii $stamp $version
  Remove-Item -Recurse -Force $tmp
  Write-Host "zig ${version}: installed in $dest"
}

Write-Host ''
Write-Host 'Done. Build with:'
Write-Host '  .toolchain\zig\zig build'
