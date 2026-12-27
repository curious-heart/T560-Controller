[CmdletBinding()]
param(
    [string]$OutputRoot,
    [switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if (!$OutputRoot) {
    $OutputRoot = Join-Path (Split-Path -Parent $PSScriptRoot) '02.dist'
}
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'VS 2022 C++ tools are required.' }
$bin = $env:Qt5152PathBin
if (!$bin -or (& (Join-Path $bin 'qmake.exe') -query QT_VERSION) -ne '5.15.2') { throw 'Set Qt5152PathBin to Qt 5.15.2 msvc2019_64\bin.' }
$env:PATH = "$bin;$env:PATH"
if (!$SkipBuild) {
    & (Join-Path $vs 'MSBuild\Current\Bin\MSBuild.exe') (Join-Path $PSScriptRoot 'T560Controller.vcxproj') /m /p:Configuration=Release /p:Platform=x64 /v:minimal /nologo
    if ($LASTEXITCODE) { throw 'Release build failed.' }
}
$exe = Join-Path $PSScriptRoot 'build\Release\T560Controller.exe'
if (!(Test-Path -LiteralPath $exe)) { throw "Missing $exe" }
$source = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'src\main.cpp') -Encoding UTF8
if ($source -notmatch 'setApplicationVersion\("([0-9.]+)"\)') { throw 'Missing version.' }
$version = $Matches[1]
$revision = 'local'
if ((Get-Command git -ErrorAction SilentlyContinue) -and (Test-Path -LiteralPath (Join-Path $PSScriptRoot '.git'))) {
    $revision = git -C $PSScriptRoot rev-parse --short HEAD
    if (git -C $PSScriptRoot status --porcelain) { $revision += '-dirty' }
}
$name = "T560Controller-v$version-x64-$(Get-Date -Format 'yyyyMMdd-HHmmss')"
$dest = Join-Path $OutputRoot $name
$zip = "$dest.zip"
if ((Test-Path -LiteralPath $dest) -or (Test-Path -LiteralPath $zip)) { throw 'Output already exists.' }
New-Item -ItemType Directory -Path $dest | Out-Null
$app = Join-Path $dest 'T560Controller.exe'
Copy-Item -LiteralPath $exe -Destination $app
& (Join-Path $bin 'windeployqt.exe') --release --no-compiler-runtime --no-translations --no-opengl-sw --no-angle --verbose 0 $app
if ($LASTEXITCODE) { throw 'windeployqt failed.' }
$crt = Get-ChildItem -Path (Join-Path $vs 'VC\Redist\MSVC\14.*\x64\Microsoft.VC143.CRT') -Directory |
    Sort-Object FullName -Descending | Select-Object -First 1
if (!$crt) { throw 'MSVC x64 runtime not found.' }
Get-ChildItem -LiteralPath $crt.FullName -Filter '*.dll' | Copy-Item -Destination $dest
foreach ($file in 'Qt5Core.dll','Qt5Gui.dll','Qt5Widgets.dll','Qt5Network.dll','Qt5SerialPort.dll','platforms\qwindows.dll','vcruntime140.dll','msvcp140.dll') {
    if (!(Test-Path -LiteralPath (Join-Path $dest $file))) { throw "Missing $file" }
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '01.proj-dev-docs\docs\USER_GUIDE.md') -Destination (Join-Path $dest 'README.txt')
@("Version $version","Commit $revision","Qt 5.15.2 MSVC x64") | Set-Content -LiteralPath (Join-Path $dest 'version.txt') -Encoding ASCII
@('[Paths]', 'Prefix=.', 'Plugins=.') | Set-Content -LiteralPath (Join-Path $dest 'qt.conf') -Encoding ASCII

# Run the packaged program without Qt SDK, user profiles or hardware endpoints.
$oldPath = $env:PATH
try {
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH = $null
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $null
    $env:QT_QPA_PLATFORM = 'windows'
    $proc = Start-Process -FilePath $app -WorkingDirectory $dest -ArgumentList '--smoke' -WindowStyle Hidden -PassThru
    if (!$proc.WaitForExit(15000)) { $proc.Kill(); throw 'Smoke test timeout.' }
    if ($proc.ExitCode -ne 0) { throw "Smoke test failed: $($proc.ExitCode)" }
} finally { $env:PATH = $oldPath }
function Get-ReleaseDigest([string]$FilePath) {
    $algorithm = [System.Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($FilePath)
    try { return [BitConverter]::ToString($algorithm.ComputeHash($stream)).Replace('-', '') }
    finally { $stream.Dispose(); $algorithm.Dispose() }
}
$hashes = Get-ChildItem -LiteralPath $dest -File -Recurse | Sort-Object FullName | ForEach-Object {
    '{0}  {1}' -f (Get-ReleaseDigest $_.FullName),$_.FullName.Substring($dest.Length+1)
}
$hashes | Set-Content -LiteralPath (Join-Path $dest 'SHA256SUMS.txt') -Encoding ASCII
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory($dest,$zip,[IO.Compression.CompressionLevel]::Optimal,$true)
Write-Output "Smoke test passed. Package: $zip"
