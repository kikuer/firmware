param([switch]$ReplaceBootloader)
$ErrorActionPreference = 'Stop'
$stm32Root = Join-Path $PSScriptRoot '../../..'
& (Join-Path $stm32Root 'flash.ps1') -Target key_test -ReplaceBootloader:$ReplaceBootloader
