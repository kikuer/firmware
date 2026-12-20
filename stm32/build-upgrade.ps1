$ErrorActionPreference = 'Stop'
foreach ($tool in @('cmake', 'ninja', 'arm-none-eabi-gcc', 'arm-none-eabi-objcopy')) {
    if (-not (Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue)) { throw "Required tool not found: $tool" }
}
$ninjaPath = (Get-Command ninja -CommandType Application | Select-Object -First 1).Source
Push-Location -LiteralPath $PSScriptRoot
try {
    $configureArgs = @('-S', '.', '-B', 'build/upgrade', '-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$ninjaPath", '-DINDUSTRIAL_BOOT_APP=ON')
    if (-not (Test-Path -LiteralPath 'build/upgrade/CMakeCache.txt')) { $configureArgs += '-DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake' }
    & cmake @configureArgs
    if ($LASTEXITCODE -ne 0) { throw "CMake failed: $LASTEXITCODE" }
    & cmake --build build/upgrade --target bootloader.elf industrial_device.elf
    if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
    Write-Host 'Upgrade image: stm32/build/upgrade/industrial_device.bin'
    Write-Host 'Bootloader: stm32/build/upgrade/bootloader.elf'
} finally { Pop-Location }
