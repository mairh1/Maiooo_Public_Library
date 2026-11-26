[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Target,

    [switch]$Force
)

$ErrorActionPreference = 'Stop'

trap {
    Write-Output "ERROR INIT_FAILED | $($_.Exception.Message)"
    exit 1
}

try {
    [Console]::OutputEncoding = [System.Text.Encoding]::UTF8
    $OutputEncoding = [System.Text.Encoding]::UTF8
}
catch {
}

$skillRoot = Split-Path -Parent $PSScriptRoot
$templateRoot = Join-Path $skillRoot 'assets\workspace-template'

if (-not (Test-Path -LiteralPath $templateRoot)) {
    Write-Output "ERROR TEMPLATE_MISSING | $templateRoot"
    exit 1
}

$targetPath = [System.IO.Path]::GetFullPath($Target)

if (Test-Path -LiteralPath $targetPath) {
    $existing = Get-ChildItem -LiteralPath $targetPath -Force | Select-Object -First 1
    if ($null -ne $existing -and -not $Force) {
        Write-Output "ERROR TARGET_NOT_EMPTY | $targetPath"
        Write-Output "HINT use -Force to merge/overwrite after user confirmation."
        exit 1
    }
}
else {
    New-Item -ItemType Directory -Path $targetPath -Force | Out-Null
}

Get-ChildItem -LiteralPath $templateRoot -Force | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $targetPath -Recurse -Force
}

$requiredDirs = @('products', 'assets', 'knowledge', 'prompts', 'output', 'data', 'scripts')
foreach ($dir in $requiredDirs) {
    $path = Join-Path $targetPath $dir
    if (-not (Test-Path -LiteralPath $path)) {
        New-Item -ItemType Directory -Path $path -Force | Out-Null
    }
}

$validatorSource = Join-Path $PSScriptRoot 'validate-products.ps1'
$validatorDest = Join-Path (Join-Path $targetPath 'scripts') 'validate-products.ps1'
if ((Test-Path -LiteralPath $validatorSource) -and ((-not (Test-Path -LiteralPath $validatorDest)) -or $Force)) {
    Copy-Item -LiteralPath $validatorSource -Destination $validatorDest -Force
}

Write-Output "OK workspace=$targetPath"
Write-Output "NEXT copy products\_template.md to products\<sku>.md and fill the facts."
