param(
  [string]$InputImage = (Join-Path $PSScriptRoot '..\assets\bm200_dashboard_bg_320x170.png'),
  [string]$OutputHeader = (Join-Path $PSScriptRoot '..\assets\bm200_dashboard_bg.h')
)

$InputImage = [IO.Path]::GetFullPath($InputImage)
$OutputHeader = [IO.Path]::GetFullPath($OutputHeader)
Add-Type -AssemblyName System.Drawing

$image = [System.Drawing.Bitmap]::FromFile($InputImage)
try {
  if ($image.Width -ne 320 -or $image.Height -ne 170) {
    throw "Expected a 320x170 PNG, got $($image.Width)x$($image.Height)."
  }

  $lines = [System.Collections.Generic.List[string]]::new()
  $lines.Add('#pragma once')
  $lines.Add('')
  $lines.Add('// Generated from bm200_dashboard_bg_320x170.png by tools/generate_rgb565_background.ps1')
  $lines.Add('#include <Arduino.h>')
  $lines.Add('')
  $lines.Add('constexpr int16_t BM200_DASHBOARD_BG_WIDTH = 320;')
  $lines.Add('constexpr int16_t BM200_DASHBOARD_BG_HEIGHT = 170;')
  $lines.Add('const uint16_t BM200_DASHBOARD_BG[] PROGMEM = {')

  for ($y = 0; $y -lt $image.Height; $y++) {
    $values = for ($x = 0; $x -lt $image.Width; $x++) {
      $pixel = $image.GetPixel($x, $y)
      $rgb565 = (($pixel.R -band 0xF8) -shl 8) -bor (($pixel.G -band 0xFC) -shl 3) -bor ($pixel.B -shr 3)
      ('0x{0:X4}' -f $rgb565)
    }
    $lines.Add(('  ' + ($values -join ', ') + ','))
  }
  $lines.Add('};')

  [IO.File]::WriteAllLines($OutputHeader, $lines, [Text.UTF8Encoding]::new($false))
  Write-Host "Wrote $OutputHeader ($($image.Width)x$($image.Height))"
} finally {
  $image.Dispose()
}
