<#
.SYNOPSIS
  Run idf.py for one ghost-beam role with ESP-IDF v5.4.1.
.EXAMPLE
  powershell -File tools/idf.ps1 -Role node-a build
  powershell -File tools/idf.ps1 -Role node-b -Port COM5 flash monitor
  powershell -File tools/idf.ps1 -Role node-b -Deploy -Port COM5 flash   # home install: no test hooks
#>
[CmdletBinding(PositionalBinding = $false)]
param(
    [Parameter(Mandatory = $true)][ValidateSet('node-a', 'node-b')][string]$Role,
    [string]$Port,
    [switch]$Deploy,
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$IdfArgs
)
$ErrorActionPreference = 'Stop'

# Git Bash sets MSYSTEM, which makes ESP-IDF refuse to run.
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
$env:IDF_PATH = 'C:\Espressif\frameworks\esp-idf-v5.4.1'
$env:IDF_TOOLS_PATH = 'C:\Espressif'
$env:IDF_PYTHON_ENV_PATH = 'C:\Espressif\python_env\idf5.4_py3.11_env'
# An MSYS2 python earlier on PATH also makes the activation refuse to run.
$env:PATH = "$env:IDF_PYTHON_ENV_PATH\Scripts;$env:PATH"
# export.ps1 prints progress on stderr; PowerShell 5.1 would turn that into an error under Stop.
$ErrorActionPreference = 'Continue'
. "$env:IDF_PATH\export.ps1" *> $null
if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) { throw "ESP-IDF export failed (idf.py not on PATH)" }

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$dir = if ($Deploy) { "$Role-deploy" } else { $Role }
$build = Join-Path $root "build\$dir"

$cmd = @('-B', $build, '-D', "SDKCONFIG=$build\sdkconfig", '-D', "GB_ROLE=$Role", '-D', 'IDF_TARGET=esp32')
if ($Deploy) { $cmd += @('-D', 'GB_DEPLOY=1') }
if ($Port) { $cmd += @('-p', $Port) }
idf.py @cmd @IdfArgs
exit $LASTEXITCODE
