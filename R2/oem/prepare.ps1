param(
    [Parameter(Mandatory=$true)][string]$Vehicle,
    [Parameter(Mandatory=$true)][string]$Owner,
    [Parameter(Mandatory=$true)][string]$EcuPublicKey,
    [switch]$Rotate,
    [string]$IdfPath='C:/esp/v5.5.1/esp-idf',
    [string]$Python='C:/Espressif/tools/python/v5.5.1/venv/Scripts/python.exe'
)
$ErrorActionPreference='Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try{
    $action=if($Rotate){'rotate'}else{'provision'}
    $csv=& node oem/server.mjs $action $Vehicle $Owner $EcuPublicKey
    if($LASTEXITCODE -ne 0){throw 'OEM provision failed'}
    $out=Join-Path (Split-Path -Parent $csv) 'factory.bin'
    & $Python (Join-Path $IdfPath 'components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py') generate $csv $out 0x6000
    if($LASTEXITCODE -ne 0 -or (Get-Item -LiteralPath $out).Length -ne 24576){throw 'NVS generation failed'}
    Write-Output "Factory image for $Vehicle at 0x530000 -> $out"
}finally{Pop-Location}
