param([switch]$ReplaceBootloader)
$ErrorActionPreference = 'Stop'
$stm32Root = Join-Path $PSScriptRoot '../../..'
& (Join-Path $stm32Root 'flash.ps1') -Target can_loopback_test -ReplaceBootloader:$ReplaceBootloader
