param(
    [ValidateSet('industrial_device', 'beep_test', 'key_test', 'adc_test', 'can_loopback_test', 'can_link_test', 'dht11_test', 'uart_test', 'rs232_test', 'rs485_test', 'spi_test', 'i2c_test', 'pwm_test', 'dma_test', 'timer_irq_test', 'exti_test', 'watchdog_test', 'lcd_test')]
    [string]$Target = 'industrial_device'
)

$ErrorActionPreference = 'Stop'

foreach ($tool in @('cmake', 'ninja', 'arm-none-eabi-gcc', 'arm-none-eabi-ar', 'arm-none-eabi-ranlib', 'arm-none-eabi-objcopy')) {
    if (-not (Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue)) {
        throw "Required tool not found: $tool. Install it and add it to PATH."
    }
}

$ninjaPath = (Get-Command ninja -CommandType Application | Select-Object -First 1).Source
Push-Location -LiteralPath $PSScriptRoot
try {
    $configureArgs = @('-S', '.', '-B', 'build', '-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$ninjaPath")
    if (-not (Test-Path -LiteralPath 'build/CMakeCache.txt' -PathType Leaf)) {
        $configureArgs += '-DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake'
    }
    & cmake @configureArgs
    if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed (exit $LASTEXITCODE)." }

    & cmake --build build --target "${Target}.elf"
    if ($LASTEXITCODE -ne 0) { throw "Firmware build failed (exit $LASTEXITCODE)." }

    foreach ($file in @("${Target}.elf", "${Target}.hex", "${Target}.bin")) {
        if (-not (Test-Path -LiteralPath (Join-Path 'build' $file) -PathType Leaf)) {
            throw "Build completed but the expected output is missing: build/$file"
        }
    }
    Write-Host "Build complete: stm32/build/${Target}.elf, .hex and .bin"
}
finally {
    Pop-Location
}
