param(
    [ValidateSet('industrial_device', 'beep_test', 'key_test', 'adc_test', 'can_loopback_test', 'can_link_test', 'dht11_test', 'uart_test', 'rs232_test', 'rs485_test', 'spi_test', 'i2c_test', 'pwm_test', 'dma_test', 'timer_irq_test', 'exti_test', 'watchdog_test', 'lcd_test')]
    [string]$Target = 'industrial_device',
    [switch]$ReplaceBootloader
)

$ErrorActionPreference = 'Stop'

if (-not $ReplaceBootloader) {
    throw 'Standalone images overwrite the bootloader. To intentionally replace it, rerun with -ReplaceBootloader. For online updates see docs/08-firmware-upgrade.md.'
}

if (-not (Get-Command openocd -CommandType Application -ErrorAction SilentlyContinue)) {
    throw 'OpenOCD not found. Install it and add openocd to PATH.'
}

# Always build first so a failed build cannot be followed by flashing old code.
& (Join-Path $PSScriptRoot 'build.ps1') -Target $Target
if ($Target -eq 'industrial_device' -and (Select-String -LiteralPath (Join-Path $PSScriptRoot 'build/CMakeCache.txt') -Pattern '^INDUSTRIAL_BOOT_APP:BOOL=ON$' -Quiet)) {
    throw 'This build is linked for the bootloader and cannot be flashed alone. Configure INDUSTRIAL_BOOT_APP=OFF for a standalone image.'
}

Push-Location -LiteralPath $PSScriptRoot
try {
    Write-Host "Programming $Target on STM32F407ZGT6 using CMSIS-DAP / SWD..."
    # Relative paths also work with tools that cannot open Unicode Windows paths.
    & openocd -f openocd.cfg -c "program {build/${Target}.elf} verify reset exit"
    if ($LASTEXITCODE -ne 0) { throw "OpenOCD programming or verification failed (exit $LASTEXITCODE)." }
    Write-Host 'Programming and verification complete; target reset.'
}
finally {
    Pop-Location
}
