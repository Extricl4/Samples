# Uses the real app with a real mouse on Windows: clicks, scrolls, drags sounds into a
# real folder window, and drags one onto Favourites.
param([string]$exe, [string]$root)
$ErrorActionPreference = 'Stop'
function Say($t) { "::notice::$t"; $t }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class M {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint x, uint y, int d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int hh, uint f);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
  public struct R { public int L, T, Rt, B; } public struct P { public int X, Y; }
}
"@
[M]::SetProcessDPIAware() | Out-Null
if (-not (Test-Path $root)) { 1..30 | ForEach-Object { $d = "$root/Test Pack/Kicks"; New-Item -ItemType Directory -Force $d | Out-Null; $n = 4000 + $_ * 200; $m = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter $m; $e = [Text.Encoding]::ASCII; $w.Write($e.GetBytes('RIFF')); $w.Write([int](36 + $n)); $w.Write($e.GetBytes('WAVEfmt ')); $w.Write([int]16); $w.Write([int16]1); $w.Write([int16]1); $w.Write([int]8000); $w.Write([int]8000); $w.Write([int16]1); $w.Write([int16]8); $w.Write($e.GetBytes('data')); $w.Write([int]$n); for ($i = 0; $i -lt $n; $i++) { $w.Write([byte](128 + 100 * [Math]::Exp(-$i / 1500) * [Math]::Sin($i / 9))) }; [IO.File]::WriteAllBytes("$pwd/$d/Kick $_.wav", $m.ToArray()) } }
$data = "$env:APPDATA/Obsidian Samples"; New-Item -ItemType Directory -Force $data, pictures | Out-Null
$r = (Resolve-Path $root).Path.Replace('\', '\\')
Set-Content "$data/settings.json" "{ ""samples"": [ ""$r"" ], ""window"": ""0 40 780 640"" }"
$app = Start-Process $exe -PassThru; Start-Sleep 12; $app.Refresh()
function Shot($n) { $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; [System.Drawing.Graphics]::FromImage($i).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $i.Save("$pwd/pictures/$n.png") }
$h = $app.MainWindowHandle; [M]::SetForegroundWindow($h) | Out-Null; $o = New-Object M+P; [M]::ClientToScreen($h, [ref]$o) | Out-Null
Say "window inside starts at $($o.X), $($o.Y), screen $([System.Windows.Forms.Screen]::PrimaryScreen.Bounds.Size)"
function Go($x, $y) { [M]::SetCursorPos($o.X + $x, $o.Y + $y) | Out-Null; Start-Sleep -Milliseconds 60 }
function Btn($f, $d = 0) { [M]::mouse_event($f, 0, 0, $d, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }
function Pull($x0, $y0, $x1, $y1) { Go $x0 $y0; Btn 2; for ($i = 1; $i -le 24; $i++) { Go ($x0 + ($x1 - $x0) * $i / 24) ($y0 + ($y1 - $y0) * $i / 24) }; Start-Sleep -Milliseconds 500; Shot "real-drag-$($x1 -gt 700)"; Btn 4; Start-Sleep 1 }
$bad = 0
Shot 'real-app'
Go 400 262; Btn 2; Btn 4; Start-Sleep -Milliseconds 700; Shot 'real-click'
1..3 | ForEach-Object { Btn 0x800 -120 }; Start-Sleep 1; Shot 'real-scroll'; 1..3 | ForEach-Object { Btn 0x800 120 }; Start-Sleep 1
function Front { (New-Object -ComObject Shell.Application).Windows() | ForEach-Object { $_.Quit() }; Start-Sleep 1; [M]::SetForegroundWindow($h) | Out-Null; Start-Sleep 1 }
function OpenFolder($n) { $script:into = "$pwd\drop here $n"; New-Item -ItemType Directory -Force $script:into | Out-Null; Start-Process explorer.exe "`"$script:into`""; Start-Sleep 4 }
# the very first drag goes into a real folder window, the way a sound goes into a project
OpenFolder 1; [M]::SetForegroundWindow($h) | Out-Null; Start-Sleep 1; Shot 'real-before-folder'
Pull 400 262 (870 - $o.X) (560 - $o.Y); Start-Sleep 2; Shot 'real-folder'
$c = @(Get-ChildItem $into); if ($c.Count -eq 1) { Say "First drag, into a folder, works: $($c[0].Name)" } else { Say "FAILED: $($c.Count) files arrived in the folder"; $bad++ }
Front
Pull 400 262 100 88; Start-Sleep 2; Shot 'real-favourite'
$fav = @((Get-Content "$data/settings.json" -Raw | ConvertFrom-Json).favourites)
if ($fav.Count -eq 1) { Say "Dragging onto Favourites works: $($fav[0])" } else { Say "FAILED: $($fav.Count) favourites were saved"; $bad++ }
OpenFolder 2; [M]::SetForegroundWindow($h) | Out-Null; Start-Sleep 1
Pull 400 314 (870 - $o.X) (560 - $o.Y); Start-Sleep 2
$c = @(Get-ChildItem $into); if ($c.Count -eq 1) { Say "And again: $($c[0].Name)" } else { Say "FAILED: $($c.Count) files in the folder after the second drag"; $bad++ }
Front
# buttons 4 and 5 on the side of the mouse: Drums, then Bass, back, forward
function Lit($y) { $i = New-Object System.Drawing.Bitmap 1, 1; [System.Drawing.Graphics]::FromImage($i).CopyFromScreen(($o.X + 170), ($o.Y + $y), 0, 0, $i.Size); $i.GetPixel(0, 0).R -gt 150 }
Go 100 143; Btn 2; Btn 4; Start-Sleep 1; Go 100 183; Btn 2; Btn 4; Go 400 314; Start-Sleep 1; $was = Lit 183
Btn 0x80 1; Btn 0x100 1; Start-Sleep 1; $back = (Lit 143) -and -not (Lit 183); Shot 'real-back'; Btn 0x80 2; Btn 0x100 2; Start-Sleep 1; $forth = (Lit 183) -and -not (Lit 143); Shot 'real-forward'
if ($was -and $back -and $forth) { Say 'The side buttons go back and forward' } else { Say "FAILED: side buttons: $was $back $forth"; $bad++ }
$app.Refresh(); if ($app.HasExited) { Say "FAILED: the app stopped with code $($app.ExitCode)"; $bad++ } else { Say "The app uses $([math]::Round($app.WorkingSet64 / 1MB)) MB of memory"; $app.CloseMainWindow() | Out-Null; if (-not $app.WaitForExit(8000)) { Say 'FAILED: the app did not close'; $app.Kill(); $bad++ } else { "and closes, code $($app.ExitCode)" } }
exit $bad
