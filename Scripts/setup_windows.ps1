param(
    [switch] $ElevatedBySetup
)

$ErrorActionPreference = 'Stop'

function Refresh-ToolPath {
    $paths = @(
        $env:Path
        [Environment]::GetEnvironmentVariable('Path', 'Machine')
        [Environment]::GetEnvironmentVariable('Path', 'User')
        (Join-Path $env:ProgramFiles 'CMake\bin')
        (Join-Path $env:ProgramFiles 'Git\cmd')
    )
    $env:Path = ($paths | Where-Object { $_ }) -join ';'
}

function Invoke-Checked {
    param([string] $File, [string[]] $Arguments)
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$File failed with exit code $LASTEXITCODE. If a reboot is required, restart Windows and run setup again."
    }
}

function Find-Vs2022 {
    param([switch] $RequireCpp)
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { return $null }

    $args = @('-latest', '-products', '*', '-version', '[17.0,18.0)', '-property', 'installationPath')
    if ($RequireCpp) { $args += @('-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64') }
    $path = & $vswhere @args
    if ($LASTEXITCODE -ne 0) { throw "vswhere failed with exit code $LASTEXITCODE." }
    return $path
}

function Install-Package {
    param([string] $Id, [string[]] $ExtraArguments = @())
    $winget = Get-Command winget.exe -ErrorAction SilentlyContinue
    if (-not $winget) {
        throw 'winget was not found. Install or update App Installer from Microsoft Store, then run setup again.'
    }
    Write-Host "Installing $Id..."
    Invoke-Checked $winget.Source (@('install', '-e', '--id', $Id, '--source', 'winget',
        '--accept-package-agreements', '--accept-source-agreements') + $ExtraArguments)
    Refresh-ToolPath
}

$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object Security.Principal.WindowsPrincipal($identity)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    try {
        Write-Host 'Requesting administrator permission...'
        $process = Start-Process -FilePath 'powershell.exe' -Verb RunAs -PassThru `
            -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -ElevatedBySetup"
        $process.WaitForExit()
        exit $process.ExitCode
    }
    catch {
        Write-Error "Could not start elevated setup: $_"
        exit 1
    }
}

$result = 1
try {
    Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
    Refresh-ToolPath

    if (-not (Find-Vs2022 -RequireCpp)) {
        $existingVs = Find-Vs2022
        if ($existingVs) {
            $installer = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\setup.exe'
            if (-not (Test-Path -LiteralPath $installer)) {
                throw 'Visual Studio Installer was not found. Add the Desktop development with C++ workload manually and run setup again.'
            }
            Write-Host "Adding the C++ workload to Visual Studio 2022 at $existingVs..."
            $modify = Start-Process -FilePath $installer -Wait -PassThru -ArgumentList @(
                'modify', '--installPath', "`"$existingVs`"", '--add',
                'Microsoft.VisualStudio.Workload.VCTools', '--includeRecommended', '--passive', '--wait')
            if ($modify.ExitCode -ne 0) {
                throw "Visual Studio Installer failed with exit code $($modify.ExitCode). If a reboot is required, restart Windows and run setup again."
            }
        }
        else {
            Install-Package 'Microsoft.VisualStudio.2022.BuildTools' @('--override',
                '--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended')
        }
        if (-not (Find-Vs2022 -RequireCpp)) {
            throw 'Visual Studio 2022 C++ tools were not detected after installation. Check the Visual Studio Installer and restart Windows if required.'
        }
    }
    else { Write-Host 'Visual Studio 2022 C++ tools are already installed.' }

    if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) {
        Install-Package 'Kitware.CMake'
    }
    if (-not (Get-Command git.exe -ErrorAction SilentlyContinue)) {
        Install-Package 'Git.Git'
    }

    $cmake = Get-Command cmake.exe -ErrorAction SilentlyContinue
    $git = Get-Command git.exe -ErrorAction SilentlyContinue
    if (-not $cmake -or -not $git) {
        throw 'CMake or Git could not be found after installation. Restart Windows if required, then run setup again.'
    }
    $versionLine = & $cmake.Source --version | Select-Object -First 1
    if ($LASTEXITCODE -ne 0 -or $versionLine -notmatch 'cmake version (\d+\.\d+\.\d+)') {
        throw 'Could not determine the installed CMake version.'
    }
    if ([version]$Matches[1] -lt [version]'3.22.0') {
        throw "CMake $($Matches[1]) is too old; install CMake 3.22 or newer and run setup again."
    }

    Invoke-Checked $cmake.Source @('-S', '.', '-B', 'build-windows')
    $cache = Join-Path (Get-Location) 'build-windows\CMakeCache.txt'
    if (Select-String -LiteralPath $cache -Pattern '^OBELISK_(RENDER_ONLY|STANDALONE_ONLY):BOOL=(ON|TRUE|YES|1)$') {
        throw 'The existing build-windows configuration excludes the standalone or VST3. Set OBELISK_RENDER_ONLY and OBELISK_STANDALONE_ONLY to OFF and run setup again.'
    }
    Invoke-Checked $cmake.Source @('--build', 'build-windows', '--config', 'Release', '--parallel', '2')
    Write-Host 'Setup complete.'
    Write-Host 'Standalone: build-windows\Obelisk_artefacts\Release\Standalone\Obelisk.exe'
    Write-Host 'VST3: C:\Program Files\Common Files\VST3\Obelisk.vst3'
    $result = 0
}
catch {
    Write-Host "Setup failed: $_" -ForegroundColor Red
}
finally {
    if ($ElevatedBySetup) {
        Read-Host 'Press Enter to close this window'
    }
}
exit $result
