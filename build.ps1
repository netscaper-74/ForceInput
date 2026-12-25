# Builds ForceInput into dist\. Needs LLVM-MinGW (https://github.com/mstorsjo/llvm-mingw) and Windows.
#   .\build.ps1 -Toolchain C:\llvm-mingw\bin [-Test] [-TestPad] [-Proxy <xinput1_4.dll>]
param(
    [string]$Toolchain = $env:LLVM_MINGW_BIN,
    [switch]$Test,      # also run the tests that need no controller
    [switch]$TestPad,   # ... and those that need a PlayStation controller on USB and a free screen
    [string]$Proxy      # a mod loader's xinput1_4.dll to test through, optional
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build'
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $out, $dist | Out-Null

function Find-Tool([string]$name) {
    if ($Toolchain) { $p = Join-Path $Toolchain "$name.exe"; if (Test-Path $p) { return $p } }
    $c = Get-Command $name -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    throw "$name not found. Pass -Toolchain <llvm-mingw>\bin."
}
function Invoke-Tool([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$(Split-Path $exe -Leaf) failed ($LASTEXITCODE)" }
}

$cc = Find-Tool 'x86_64-w64-mingw32-clang'
$cxx = Find-Tool 'x86_64-w64-mingw32-clang++'
$rc = Find-Tool 'x86_64-w64-mingw32-windres'
$src = Join-Path $root 'src'
$mh = Join-Path $root 'third_party\minhook'

$version = [regex]::Match((Get-Content "$src\state.h" -Raw), 'FI_VERSION "([^"]+)"').Groups[1].Value
Write-Host "ForceInput $version"

$objects = @()
foreach ($f in 'buffer', 'hook', 'trampoline', 'hde\hde64') {
    $o = Join-Path $out ((Split-Path $f -Leaf) + '.o')
    Invoke-Tool $cc @('-c', '-O2', '-DWIN32_LEAN_AND_MEAN', "-I$mh\include", "$mh\src\$f.c", '-o', $o)
    $objects += $o
}
$flags = @('-std=c++17', '-O2', '-Wall', '-Wextra', '-Wno-cast-function-type-mismatch', '-Wno-unused-parameter', '-Wno-missing-field-initializers',
    '-fno-exceptions', '-fno-rtti', '-DUNICODE', '-D_UNICODE', "-I$mh\include")
foreach ($f in 'main', 'filters', 'menu', 'presets', 'text', 'ui') {
    $o = Join-Path $out "$f.o"
    Invoke-Tool $cxx ($flags + @('-c', "$src\$f.cpp", '-o', $o))
    $objects += $o
}
Invoke-Tool $rc @('-i', "$src\version.rc", '-o', "$out\version.o")
$asi = Join-Path $dist 'ForceInput.asi'
Invoke-Tool $cxx (@('-shared', '-static', '-s', '-o', $asi) + $objects + @("$out\version.o", '-lgdiplus', '-lgdi32', '-luser32', '-lhid', '-lshell32', '-lole32'))

# Installer: one .exe with the plugin inside, compiled by the C# compiler that ships with Windows.
$csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$setup = Join-Path $dist 'ForceInput-Setup.exe'
if (Test-Path "$root\installer\Setup.cs") {
    Invoke-Tool $csc @('/nologo', '/target:winexe', '/platform:x64', '/optimize+', '/codepage:65001', "/out:$setup",
        "/win32manifest:$root\installer\app.manifest", "/resource:$asi,ForceInput.asi", '/r:System.Windows.Forms.dll', '/r:System.Drawing.dll',
        "$root\installer\Setup.cs", "$root\installer\Texts.cs")
    if ((Start-Process $setup '--check' -PassThru -Wait).ExitCode -ne 0) { throw 'a language of the installer is not complete: ForceInput-Setup.exe --check says which' }
}

# Tests
$parts = $objects   # the plugin's own objects, linked straight into two of the programs
$minhook = $objects | Where-Object { (Split-Path $_ -Leaf) -in 'buffer.o', 'hook.o', 'trampoline.o', 'hde64.o' }
$libs = @('-lgdiplus', '-lgdi32', '-luser32', '-lhid', '-lshell32', '-lole32')
Invoke-Tool $cxx ($flags + @("$root\tests\test_filters.cpp") + $minhook + @('-municode', '-static', '-o', "$out\test_filters.exe",
        '-luser32', '-lhid', '-lsetupapi', '-lxinput1_4', '-lgdi32'))
foreach ($t in 'test_presets', 'test_texts', 'preview') {
    Invoke-Tool $cxx ($flags + @("$root\tests\$t.cpp") + $parts + @('-municode', '-static', '-o', "$out\$t.exe") + $libs)
}
if ($Test -or $TestPad) {
    # Each run gets its own copy of the plugin, so its settings never mix with the next one's.
    function New-Run([string]$name, [string]$ini) {
        $d = Join-Path $out "run-$name"
        if (Test-Path $d) { Remove-Item $d -Recurse -Force }
        New-Item -ItemType Directory -Force "$d\ForceInput" | Out-Null
        Copy-Item $asi $d
        if ($ini) { "[ForceInput]`r`n$ini" | Set-Content "$d\ForceInput\ForceInput.ini" -Encoding ascii }
        return $d
    }
    $d = New-Run 'texts'; Invoke-Tool "$out\test_texts.exe" @($d)
    $d = New-Run 'presets'; Invoke-Tool "$out\test_presets.exe" @($d)
    $d = New-Run 'filters'; $a = @("$d\ForceInput.asi"); if ($TestPad) { $a += '--pad' }
    Invoke-Tool "$out\test_filters.exe" $a
    $d = New-Run 'xbox' "DeadZoneLeft=20`r`nMouseGuard=1`r`nIfUnplugged=1"
    $a = @("$d\ForceInput.asi", '--xbox'); if ($Proxy) { $a += $Proxy }
    Invoke-Tool "$out\test_filters.exe" $a
    if ($TestPad) { $d = New-Run 'menu'; Invoke-Tool "$out\test_filters.exe" @("$d\ForceInput.asi", '--menu', $d) }
}
# Zip laid out like the launcher's folder: extract it next to vise_core.dll. The pages go in ForceInput's own folder,
# so that they never replace the launcher's README or LICENSE.
$stage = Join-Path $out 'zip'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force "$stage\plugins\ForceInput" | Out-Null
Copy-Item $asi "$stage\plugins\"
foreach ($f in 'README.md', 'README.fr.md', 'LICENSE', 'THIRD-PARTY-NOTICES.md', 'CHANGELOG.md') { if (Test-Path "$root\$f") { Copy-Item "$root\$f" "$stage\plugins\ForceInput" } }
$zip = Join-Path $dist "ForceInput-$version.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path "$stage\*" -DestinationPath $zip

Get-ChildItem $dist -File | Where-Object Name -ne 'SHA256SUMS.txt' | Sort-Object Name | ForEach-Object {
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)"
} | Set-Content (Join-Path $dist 'SHA256SUMS.txt') -Encoding ascii
Get-Content (Join-Path $dist 'SHA256SUMS.txt')
