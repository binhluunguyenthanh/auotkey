param([string]$Cube="$env:USERPROFILE/STM32Cube/Repository/STM32Cube_FW_F1_V1.8.7",[string]$Compiler)
$ErrorActionPreference='Stop'
if(!$Compiler){
    $cmd=Get-Command 'arm-none-eabi-gcc.exe' -ErrorAction SilentlyContinue
    if($cmd){$Compiler=$cmd.Source}
    else{$Compiler=(Get-ChildItem 'C:/ST' -Filter 'arm-none-eabi-gcc.exe' -File -Recurse | Select-Object -First 1).FullName}
}
$cmsis=Join-Path $Cube 'Drivers/CMSIS'
$device=Join-Path $cmsis 'Device/ST/STM32F1xx'
Push-Location $PSScriptRoot
try{
    New-Item -ItemType Directory -Force -Path build | Out-Null
    & $Compiler -mcpu=cortex-m3 -mthumb -Os -Wall -Wextra -Werror -DSTM32F103xB -ffunction-sections -fdata-sections "-I$cmsis/Include" "-I$device/Include" "$device/Source/Templates/gcc/startup_stm32f103xb.s" "$device/Source/Templates/system_stm32f1xx.c" bluepill.c logic.c '-Tbluepill.ld' '-Wl,--gc-sections' '--specs=nosys.specs' -nostartfiles -o build/body.elf
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    & (Join-Path (Split-Path $Compiler) 'arm-none-eabi-objcopy.exe') -O binary build/body.elf build/body.bin
    exit $LASTEXITCODE
}finally{Pop-Location}
