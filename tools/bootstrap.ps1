# Sets up the repository (nothing outside it is touched):
#
#   .toolchain/zig        the pinned zig: the build (build.zig), its compiler for Zig and C, and the linker
#   .toolchain/game-dir   the path of the game install (The Guild Gold), which the build reads and never writes
#   .toolchain/cdb        the pinned cdb, Microsoft's console debugger: `zig build stacks` and netsim's --dump-on-stall
#
# Everything else (SDL3, the decoders' headers, ZLS) is a dependency in build.zig.zon, fetched by `zig build`.
#
#   tools\bootstrap.cmd "C:\Program Files\GOG Galaxy\Games\The Guild Gold"
#   tools\bootstrap.cmd -NoGame -NoDebugger   zig only: enough for `zig build`, `test` and `dist` (the release workflow)
#
# Re-running is cheap: the pinned zig and cdb already installed are skipped, and without a path the saved one is
# kept (asked for when there is none). To move to a new zig, change $version, $url and $sha256 below; to a new cdb,
# the $cdb* values.
# Keep this file ASCII: Windows PowerShell 5.1 reads BOM-less files as ANSI.

param(
  [string]$GameDir,    # the game install (its folder holds GildeGold.exe and Resources\forms.bin0)
  [switch]$Force,      # reinstall zig and cdb even when the pinned versions are present
  [switch]$NoGame,     # no game install: skip asking for one (forms, assets, stage and run need it)
  [switch]$NoDebugger  # no cdb (stacks and --dump-on-stall need it)
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$version = '0.17.1'
$url     = 'https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip'
$sha256  = 'b03f477a1943673e02aca0f570e8030dffd536ce1f45cbc4d3326ec31159562e'

# The Windows SDK's "Debugging Tools for Windows", x86 part alone: one MSI with its files inside. The x86 cdb, as
# the game is 32-bit.
$cdbVersion = '10.0.28000.3231'
$cdbUrl     = 'https://download.microsoft.com/download/1212c40d-4d67-46b9-a835-3dd8e9bbfcc4/' +
              'KIT_BUNDLE_WINDOWSSDK_MEDIACREATION/Installers/X86%20Debuggers%20And%20Tools-x86_en-us.msi'
$cdbSha256  = '8f4f6d39a2928cbb0767b02b4c3a189eb16e6ecf02e4cf38a4b6e27bbaf494db'

# Windows' own: a GNU tar earlier on the PATH (Git Bash's) reads C:\... as a remote host
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'

function Get-Download([string]$name, [string]$url, [string]$file, [string]$expected) {
  Write-Host "${name}: downloading $url"
  & curl.exe -fsSL --retry 3 -o $file $url
  if ($LASTEXITCODE -ne 0) { throw "download failed: $url" }
  # .NET instead of Get-FileHash: Windows PowerShell started from pwsh 7 inherits a PSModulePath that hides it.
  $sha = [System.Security.Cryptography.SHA256]::Create()
  $fs = [System.IO.File]::OpenRead($file)
  try { $hash = -join ($sha.ComputeHash($fs) | ForEach-Object { $_.ToString('x2') }) } finally { $fs.Dispose(); $sha.Dispose() }
  if ($hash -ne $expected) { throw "${name}: SHA-256 mismatch (got $hash, expected $expected)" }
}

function New-Tmp {
  $tmp = Join-Path $root '.tmp'
  if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
  New-Item -ItemType Directory -Force $tmp | Out-Null
  return $tmp
}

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
  $tmp = New-Tmp
  $zip = Join-Path $tmp 'download.zip'
  Get-Download "zig $version" $url $zip $sha256

  $out = Join-Path $tmp 'x'
  New-Item -ItemType Directory -Force $out | Out-Null
  & $tar -xf $zip -C $out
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

# ---- cdb -----------------------------------------------------------------------------------------------------
$cdbDest = Join-Path $root 'cdb'
$cdbStamp = Join-Path $cdbDest '.version'
if ($NoDebugger) {
  Write-Host 'cdb: none (-NoDebugger)'
} elseif (-not $Force -and (Test-Path $cdbStamp) -and ((Get-Content $cdbStamp -Raw).Trim() -eq $cdbVersion) -and
    (Test-Path (Join-Path $cdbDest 'cdb.exe'))) {
  Write-Host "cdb ${cdbVersion}: already installed"
} else {
  $tmp = New-Tmp
  $msi = Join-Path $tmp 'debuggers.msi'
  Get-Download "cdb $cdbVersion" $cdbUrl $msi $cdbSha256
  # An administrative install only unpacks the package into TARGETDIR: no elevation, nothing registered.
  $out = Join-Path $tmp 'x'
  $p = Start-Process msiexec.exe -Wait -PassThru -WindowStyle Hidden -ArgumentList @(
    '/a', "`"$msi`"", '/qn', "TARGETDIR=`"$out`"")
  if ($p.ExitCode -ne 0) { throw "cdb: unpacking the installer failed (msiexec exit code $($p.ExitCode))" }
  $src = Join-Path $out 'Windows Kits\10\Debuggers\x86'
  if (-not (Test-Path (Join-Path $src 'cdb.exe'))) { throw 'cdb: cdb.exe not found in the installer' }
  if (Test-Path $cdbDest) { Remove-Item -Recurse -Force $cdbDest }
  Move-Item $src $cdbDest
  Set-Content -NoNewline -Encoding ascii $cdbStamp $cdbVersion
  Remove-Item -Recurse -Force $tmp
  Write-Host "cdb ${cdbVersion}: installed in $cdbDest"
}

Write-Host ''
Write-Host 'Done. Build with:'
Write-Host '  .toolchain\zig\zig build'
