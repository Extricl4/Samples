# A whole update on real Windows: the app finds a newer version on a small web server on this
# computer, replaces itself and the plugin (while a "music program" has it open) and starts again.
param([string]$exe, [string]$vst)
$ErrorActionPreference = 'Stop'
function Say($t) { "::notice::$t"; $t }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class U {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint x, uint y, int d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern IntPtr LoadLibrary(string f);
  public struct P { public int X, Y; } public struct R { public int L, T, Rt, B; }
}
"@
[U]::SetProcessDPIAware() | Out-Null
$bad = 0; function Check($ok, $t) { if ($ok) { Say "good: $t" } else { Say "FAILED: $t"; $script:bad++ } }
function Print($f) { if (Test-Path $f) { (Get-FileHash $f -Algorithm SHA256).Hash.ToLower() } else { 'missing' } }
function Shot($n) { $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; [System.Drawing.Graphics]::FromImage($i).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $i.Save("$pwd\pictures\$n.png") }
$inner = 'Contents\x86_64-win\Obsidian Samples.vst3'; $home1 = "$pwd\my app"; $new = "$pwd\new version"; $web = "$pwd\web"; $place = "$env:CommonProgramFiles\VST3\Obsidian Samples.vst3"; $data = "$env:APPDATA\Obsidian Samples"
New-Item -ItemType Directory -Force $home1, $new, $web, $data, pictures, (Split-Path $place) | Out-Null
Get-ChildItem $data -Filter update | Remove-Item -Recurse -Force
$app1 = "$home1\Obsidian Samples.exe"; Copy-Item $exe $app1 -Force; if (Test-Path $place) { Remove-Item $place -Recurse -Force }; Copy-Item $vst $place -Recurse
# the "new version" is the same one with a few bytes added at the end, so it runs and can be told apart
Copy-Item $exe "$new\Obsidian Samples.exe" -Force; Copy-Item $vst "$new\Obsidian Samples.vst3" -Recurse -Force
foreach ($f in "$new\Obsidian Samples.exe", "$new\Obsidian Samples.vst3\$inner") { $s = [IO.File]::Open($f, 'Append'); $s.Write([Text.Encoding]::ASCII.GetBytes('the new version '), 0, 16); $s.Close() }
$wantApp = Print "$new\Obsidian Samples.exe"; $wantVst = Print "$new\Obsidian Samples.vst3\$inner"
Compress-Archive -Path "$new\*" -DestinationPath "$web\update-9999.zip" -Force
@{ build = 9999; zip = 'update-9999.zip'; sha256 = (Print "$web\update-9999.zip"); size = (Get-Item "$web\update-9999.zip").Length; notes = @('This is a test of the update.', 'It has two lines.') } | ConvertTo-Json | Set-Content "$web\update.json" -Encoding ASCII
$server = Start-Process python -ArgumentList '-m http.server 8123 --bind 127.0.0.1 --directory web' -PassThru -WindowStyle Hidden; Start-Sleep 3
Set-Content "$data\settings.json" '{ "samples": [], "window": "0 40 780 640" }'
$host1 = [U]::LoadLibrary("$place\$inner"); Check ($host1 -ne [IntPtr]::Zero) 'a program has the plugin open'
$env:OBS_UPDATE_TEST = 'http://127.0.0.1:8123/update.json'
$p = Start-Process $app1 -PassThru; for ($i = 0; $i -lt 60 -and -not (Test-Path "$data\update\9999\complete.txt"); $i++) { Start-Sleep 1 }; Start-Sleep 2
Check (Test-Path "$data\update\9999\complete.txt") 'the new version is fetched by itself'; Check ((Print $app1) -ne $wantApp) 'and nothing is changed before the button is pressed'
$p.Refresh(); $h = $p.MainWindowHandle; [U]::SetForegroundWindow($h) | Out-Null; $o = New-Object U+P; [U]::ClientToScreen($h, [ref]$o) | Out-Null; $r = New-Object U+R; [U]::GetClientRect($h, [ref]$r) | Out-Null; $H1 = $r.B; Say "the window is $($r.Rt) x $H1"
function Press($x, $y) { [U]::SetCursorPos($o.X + $x, $o.Y + $y) | Out-Null; Start-Sleep -Milliseconds 200; [U]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80; [U]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep 1 }
Shot 'update-1-ready'; Press 90 ($H1 - 29); Shot 'update-2-card'; Press 244 ($H1 - 137)
for ($i = 0; $i -lt 40 -and (Print $app1) -ne $wantApp; $i++) { Start-Sleep 1 }; Start-Sleep 2; Shot 'update-3-done'
Check ((Print $app1) -eq $wantApp) 'the app is the new one'; Check ((Print "$place\$inner") -eq $wantVst) 'the plugin is the new one, though it was open'; Check (-not $p.HasExited) 'and the old app still runs'
Press 244 ($H1 - 107); for ($i = 0; $i -lt 20 -and -not $p.HasExited; $i++) { Start-Sleep 1 }; Start-Sleep 5
Check $p.HasExited 'Restart closes the old one'; $q = @(Get-Process | Where-Object { $_.Path -eq $app1 -and $_.Id -ne $p.Id }); Check ($q.Count -eq 1) 'and starts the new one'; Shot 'update-4-restarted'
if ($q.Count -eq 1) { Check ($q[0].MainWindowHandle -ne [IntPtr]::Zero) 'with its window'; $q[0].CloseMainWindow() | Out-Null; Check ($q[0].WaitForExit(10000)) 'and it closes normally' }
Check (@(Get-ChildItem $home1).Count -eq 1) 'no leftovers next to the app'; $s = Get-Content "$data\settings.json" -Raw | ConvertFrom-Json; Check ($s.app -eq $app1) 'the app remembers where it is'
Stop-Process $server.Id -Force; Get-ChildItem $data -Filter update | Remove-Item -Recurse -Force; Remove-Item "$data\settings.json" -Force
exit $bad
