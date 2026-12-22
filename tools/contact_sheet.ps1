# contact_sheet.ps1 - the shots of a run in one image, each labelled with its file name.
#   powershell -File tools\contact_sheet.ps1 -Dir work\boot\<time> [-Cols 3] [-Width 640]
param([Parameter(Mandatory = $true)][string]$Dir, [int]$Cols = 3, [int]$Width = 640, [string]$Filter = "shot_*.png")
Add-Type -AssemblyName System.Drawing
$files = Get-ChildItem -LiteralPath $Dir -Filter $Filter | Sort-Object Name
if (-not $files) { throw "no $Filter in $Dir" }
$h = [int]($Width * 9 / 16); $rows = [Math]::Ceiling($files.Count / $Cols)
$sheet = New-Object System.Drawing.Bitmap ($Cols * $Width), ($rows * $h)
$g = [System.Drawing.Graphics]::FromImage($sheet)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBilinear
$font = New-Object System.Drawing.Font "Segoe UI", 14, ([System.Drawing.FontStyle]::Bold)
for ($i = 0; $i -lt $files.Count; $i++) {
    $img = [System.Drawing.Image]::FromFile($files[$i].FullName)
    $x = ($i % $Cols) * $Width; $y = [Math]::Floor($i / $Cols) * $h
    $g.DrawImage($img, $x, $y, $Width, $h); $img.Dispose()
    $g.FillRectangle([System.Drawing.Brushes]::Black, $x, $y + $h - 26, 150, 26)
    $g.DrawString($files[$i].BaseName, $font, [System.Drawing.Brushes]::Yellow, $x + 4, $y + $h - 26)
}
$out = Join-Path $Dir "sheet.png"
$sheet.Save($out, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $sheet.Dispose()
$out
