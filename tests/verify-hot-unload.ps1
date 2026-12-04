# Run from PowerShell 7 on Windows with the Windhawk compiler installed.
[CmdletBinding()]
param(
    [string]$WindhawkRoot = (Join-Path $env:ProgramFiles 'Windhawk'),
    [string]$OutputDirectory = (Join-Path ([IO.Path]::GetTempPath()) ('ntmc-unload-' + [guid]::NewGuid()))
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot
$source = Join-Path $repo 'native-taskbar-media-controller.wh.cpp'
$compiler = Join-Path $WindhawkRoot 'Compiler'
$clang = Join-Path $compiler 'bin/clang++.exe'
$include = '-I' + (Join-Path $compiler 'include')
$flags = Get-Content (Join-Path $compiler 'compile_flags.txt') | Where-Object { $_ -notin '-x', 'c++' }
$options = ((Select-String -Path $source -Pattern '^// @compilerOptions (.+)').Matches[0].Groups[1].Value -split ' ')
$version = (Select-String -Path $source -Pattern '^// @version\s+(\S+)').Matches[0].Groups[1].Value
$engine = Get-ChildItem (Join-Path $WindhawkRoot 'Engine') -Directory |
    Where-Object { Test-Path (Join-Path $_.FullName '64/windhawk.lib') } |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
if (!$engine) { throw 'Could not find the Windhawk x64 engine import library.' }
$output = [IO.Directory]::CreateDirectory($OutputDirectory).FullName
$production = Join-Path $output 'native-taskbar-media-controller.dll'
$fixture = Join-Path $output 'hot-unload-fixture.dll'
$hostExe = Join-Path $output 'hot-unload-host.exe'

$realFlags = $flags | Where-Object { $_ -ne '-DWH_EDITING' }
& $clang @realFlags '-DWH_MOD_ID=L"native-taskbar-media-controller"' ('-DWH_MOD_VERSION=L"' + $version + '"') $include -shared $source (Join-Path $engine.FullName '64/windhawk.lib') @options -o $production
if ($LASTEXITCODE) { throw "Production build failed ($LASTEXITCODE)" }
& $clang @flags $include -shared (Join-Path $PSScriptRoot 'hot-unload-fixture.cpp') @options -o $fixture
if ($LASTEXITCODE) { throw "Fixture build failed ($LASTEXITCODE)" }
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'hot-unload-host.exe.manifest') -Destination ($hostExe + '.manifest') -Force
& $clang -std=c++23 -target x86_64-w64-mingw32 -municode $include (Join-Path $PSScriptRoot 'hot-unload-host.cpp') -lwindowsapp -lole32 -luser32 -o $hostExe
if ($LASTEXITCODE) { throw "Host build failed ($LASTEXITCODE)" }

$start = [Diagnostics.ProcessStartInfo]::new($hostExe)
$start.UseShellExecute = $false
$start.CreateNoWindow = $true
$start.RedirectStandardOutput = $true
$start.RedirectStandardError = $true
$start.ArgumentList.Add($fixture)
$start.Environment['PATH'] = (Join-Path $WindhawkRoot 'ModsRuntime/64') + ';' + $env:PATH
$process = [Diagnostics.Process]::Start($start)
try {
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    if (!$process.WaitForExit(60000)) {
        $process.Kill()
        $process.WaitForExit()
        Write-Output $stdout.GetAwaiter().GetResult()
        throw 'The offline unload host exceeded its 60-second watchdog.'
    }
    Write-Output $stdout.GetAwaiter().GetResult()
    $errors = $stderr.GetAwaiter().GetResult()
    if ($errors) { Write-Output $errors }
    if ($process.ExitCode) { throw "Offline host failed ($($process.ExitCode))" }
} finally {
    $process.Dispose()
}
Write-Output "Verified x64 build and offline unload tests. Artifacts in $output."
