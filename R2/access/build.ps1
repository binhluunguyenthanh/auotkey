param([string]$IdfPath=$env:IDF_PATH,[string]$ToolsPath=$env:IDF_TOOLS_PATH)
$ErrorActionPreference='Stop'
if (!$IdfPath) { $IdfPath='C:/esp/v5.5.1/esp-idf' }
if (!$ToolsPath) { $ToolsPath='C:/Espressif' }
$env:IDF_PATH=(Resolve-Path -LiteralPath $IdfPath).Path
$env:IDF_TOOLS_PATH=(Resolve-Path -LiteralPath $ToolsPath).Path
if (!$env:IDF_PYTHON_ENV_PATH) { $env:IDF_PYTHON_ENV_PATH=Join-Path $ToolsPath 'tools/python/v5.5.1/venv' }
$python=Join-Path $env:IDF_PYTHON_ENV_PATH 'Scripts/python.exe'
$env:Path=(Split-Path -Parent $python)+';'+$env:Path
$toolBins=@('cmake/3.30.2/bin','ninja/1.12.1','xtensa-esp-elf/esp-14.2.0_20241119/xtensa-esp-elf/bin')
foreach($bin in $toolBins){$env:Path=(Join-Path $ToolsPath "tools/$bin")+';'+$env:Path}
$env:ESP_ROM_ELF_DIR=Join-Path $ToolsPath 'tools/esp-rom-elfs/20241011'
if (Test-Path -LiteralPath (Join-Path $ToolsPath 'tools/espidf.constraints.v5.5.txt')) {
    $env:IDF_TOOLS_PATH=Join-Path $ToolsPath 'tools'
}
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    node build.mjs --ecu
    if($LASTEXITCODE -ne 0){throw 'Build JS'}
    Set-Location $PSScriptRoot
    & $python (Join-Path $IdfPath 'tools/idf.py') build
    exit $LASTEXITCODE
} finally {Pop-Location}
