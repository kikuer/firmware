$ErrorActionPreference = 'Stop'
$stm32Root = Join-Path $PSScriptRoot '../../..'
& (Join-Path $stm32Root 'build.ps1') -Target beep_test
