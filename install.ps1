# KVMLink installer for Windows. Downloads tools/flash.py and runs it, which flashes the latest release to a board over USB:
#   irm https://kvmlink.dane.gg/install.ps1 | iex
$ErrorActionPreference = 'Stop'

# Wrapped in a function that is only called on the last line, so a download that is cut short never runs half a script.
function Install-KVMLink {
    $url = 'https://raw.githubusercontent.com/danewrx/esp32-kvmlink/main/tools/flash.py'
    $dir = Join-Path $env:USERPROFILE '.kvmlink'
    $check = 'import sys; sys.exit(sys.version_info < (3, 12))'

    $py = $null
    if (Get-Command py -ErrorAction SilentlyContinue) {
        & py -3 -c $check 2>$null
        if ($LASTEXITCODE -eq 0) { $py = @('py', '-3') }
    }
    if (-not $py -and (Get-Command python -ErrorAction SilentlyContinue)) {
        & python -c $check 2>$null
        if ($LASTEXITCODE -eq 0) { $py = @('python') }
    }
    if (-not $py) {
        throw 'KVMLink: Python 3.12 or newer is required. Install it from https://www.python.org/downloads/ and run this again.'
    }

    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $part = Join-Path $dir 'flash.py.part'
    $script = Join-Path $dir 'flash.py'
    Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $part
    Move-Item -Force $part $script

    $rest = @($py | Select-Object -Skip 1)
    & $py[0] @rest $script
}

Install-KVMLink
