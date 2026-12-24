# Opens the built plug-in in the SDK's editorhost on a Windows desktop, operates it and saves what is on the screen.
# usage: pwsh tools/scripts/windows_editor_check.ps1 -Bundle <NINAIVU.vst3> -HostExe <editorhost.exe> -Out <dir>
# Fails when no editor window appears, when the window is one flat colour, or when a click changes nothing.
param([string]$Bundle, [string]$HostExe, [string]$Out)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $Out | Out-Null
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class U {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rr, B; }
  [StructLayout(LayoutKind.Sequential)] public struct P { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool r);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
"@
[U]::SetProcessDPIAware() | Out-Null
if (Get-Command Set-DisplayResolution -ErrorAction SilentlyContinue) { Set-DisplayResolution -Width 1920 -Height 1080 -Force; Start-Sleep 2 }
$p = Start-Process $HostExe -ArgumentList "`"$Bundle`"" -PassThru -RedirectStandardError "$Out/editorhost.err.txt"
for ($i = 0; $i -lt 60 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 500; $p.Refresh(); if ($p.HasExited) { throw "editorhost exited ($($p.ExitCode))" } }
$h = $p.MainWindowHandle
if ($h -eq 0) { throw "no editor window" }
Start-Sleep 3
[U]::SetForegroundWindow($h) | Out-Null
$r = New-Object U+R; [U]::GetClientRect($h, [ref]$r) | Out-Null
$s = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
Write-Host "client $($r.Rr) x $($r.B), screen $($s.Width) x $($s.Height)"
$script:o = New-Object U+P; [U]::ClientToScreen($h, [ref]$script:o) | Out-Null
if ($script:o.X + $r.Rr -gt $s.Width -or $script:o.Y + $r.B -gt $s.Height) {   # keep the client area on a small screen
  [U]::MoveWindow($h, -$script:o.X + 0, -$script:o.Y + 0, $r.Rr + 16, $r.B + 39, $true) | Out-Null; Start-Sleep 1
  $script:o = New-Object U+P; [U]::ClientToScreen($h, [ref]$script:o) | Out-Null
}
$z = $r.Rr / 1200.0
function Shot($n) {
  $b = New-Object System.Drawing.Bitmap $r.Rr, $r.B
  $g = [System.Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($script:o.X, $script:o.Y, 0, 0, $b.Size); $g.Dispose()
  $b.Save((Join-Path (Resolve-Path $Out) "$n.png")); $b
}
function Point($x, $y) { [U]::SetCursorPos([int]($script:o.X + $x * $z), [int]($script:o.Y + $y * $z)) | Out-Null; Start-Sleep -Milliseconds 120 }
function Click($x, $y) { Point $x $y; [U]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60; [U]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 900 }
$a = Shot "1_default"
$c = @{}; for ($x = 20; $x -lt $r.Rr; $x += 37) { for ($y = 60; $y -lt $r.B; $y += 29) { $c[$a.GetPixel($x, $y).ToArgb()] = 1 } }
Write-Host "distinct colours on a sparse grid: $($c.Count)"
if ($r.Rr -ne 1200 -or $r.B -ne 544) { throw "the window is $($r.Rr) x $($r.B), not 1200 x 544" }
if ($c.Count -lt 40) { throw "the editor is blank" }
function Light($b, $x, $y) {   # the brightest pixel within 2 px
  $best = 0
  foreach ($i in -2..2) { foreach ($j in -2..2) { $c = $b.GetPixel([int]($x * $z) + $i, [int]($y * $z) + $j); $best = [math]::Max($best, [int]($c.R * .3 + $c.G * .59 + $c.B * .11)) } }
  $best
}
# the painted lines of the round knobs, where Saturation 12 % and Duck 0 % put them
foreach ($k in @(@(112, 448, -102.6), @(616, 448, -135))) {
  $w = $k[2] * [math]::PI / 180
  $v = Light $a ($k[0] + 16 * [math]::Sin($w)) ($k[1] - 16 * [math]::Cos($w)); Write-Host "knob line at $($k[0]): $v"
  if ($v -lt 170) { throw "a round knob has no pointer line" }
}
Click 166 76; Click 874 76; $d = Shot "2_dual_resonance"
$q = [int](1000 * $z), [int](350 * $z)
if ($a.GetPixel($q[0], $q[1]).ToArgb() -eq $d.GetPixel($q[0], $q[1]).ToArgb()) { throw "the Resonance cartridge did not appear" }
$m = $d.GetPixel([int](790 * $z), [int](302 * $z)); Write-Host "Tune marker: $m"
if ($m.R - $m.B -lt 80) { throw "the Tune meter has no marker" }
Click 1143 76; Click 388 76; Shot "3_pitch_free" | Out-Null
Point 616 218; Start-Sleep 1; $h0 = Shot "4_hover"
# right-click a knob, type, Enter: the pointer must move (Mix 16 % -> 75 %)
Point 616 218; [U]::mouse_event(8, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60; [U]::mouse_event(16, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 500
Shot "4b_right_click" | Out-Null
[System.Windows.Forms.SendKeys]::SendWait("75"); Start-Sleep -Milliseconds 300; Shot "4c_typed" | Out-Null
[System.Windows.Forms.SendKeys]::SendWait("{ENTER}"); Point 660 330; Start-Sleep -Milliseconds 700; $h1 = Shot "4d_entered"
$moved = 0; for ($x = 580; $x -lt 652; $x += 3) { for ($y = 182; $y -lt 254; $y += 3) { if ($h0.GetPixel([int]($x * $z), [int]($y * $z)).ToArgb() -ne $h1.GetPixel([int]($x * $z), [int]($y * $z)).ToArgb()) { $moved++ } } }
Write-Host "Mix knob samples changed by typing: $moved"
if ($moved -lt 60) { throw "right-click entry did not move the Mix knob" }
Click 348 20; Shot "5_presets" | Out-Null
if ($p.HasExited) { throw "editorhost ended early ($($p.ExitCode))" }
Stop-Process $p
Write-Host "editor check passed"
