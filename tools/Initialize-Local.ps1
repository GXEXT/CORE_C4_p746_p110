# Run once per checkout. Keep this header private and out of source control.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$path = Join-Path (Split-Path -Parent $PSScriptRoot) 'L2Ext\GXSecurityILKey.local.h'
if (Test-Path -LiteralPath $path) {
    Write-Host 'Local header already exists. Nothing changed.'
    return
}
$bytes = New-Object byte[] 32
$rng = [Security.Cryptography.RandomNumberGenerator]::Create()
try {
    $rng.GetBytes($bytes)
    $values = ($bytes | ForEach-Object { '0x{0:X2}' -f $_ }) -join ', '
    $content = "#pragma once" + [Environment]::NewLine +
        "namespace GXSecurityIL { static const Byte kBootstrapRoot[32] = { $values }; }" + [Environment]::NewLine
    $stream = [IO.File]::Open($path, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try {
        $data = [Text.Encoding]::ASCII.GetBytes($content)
        $stream.Write($data,0,$data.Length)
    } finally {
        $stream.Dispose()
    }
} finally {
    $rng.Dispose()
    [Array]::Clear($bytes,0,$bytes.Length)
}
Write-Host 'Created a private header for this checkout. Keep it out of Git.'
