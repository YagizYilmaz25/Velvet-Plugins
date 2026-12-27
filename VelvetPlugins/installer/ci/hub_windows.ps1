# Installs the freshly built Velvet Hub, drives it with real mouse and keyboard events, installs and removes
# one published plugin (SlowMo) and prints pictures of the window. Any broken step fails the job.
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public struct RECT { public int L, T, R, B; } public struct PT { public int X, Y; }
public static class U {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT p);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint f, UIntPtr e);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
  // like a real keyboard, with scan codes
  public static void Key(byte vk, bool down) { keybd_event(vk, (byte) MapVirtualKey(vk, 0), down ? 0u : 2u, UIntPtr.Zero); System.Threading.Thread.Sleep(25); }
  public static void Type(string s) { foreach (char c in s.ToUpperInvariant()) { Key((byte) c, true); Key((byte) c, false); } }
  public static void Ctrl(char c) { Key(0x11, true); Key((byte) c, true); Key((byte) c, false); Key(0x11, false); }
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int w, int h);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint op);
  // a plain copy of the screen. Graphics.CopyFromScreen drops every pixel of the colour (13, 11, 12), GDI+'s own
  // marker for "not drawn", and so leaves black holes in dark pictures
  public static IntPtr Grab(int x, int y, int w, int h) {
    IntPtr s = GetDC(IntPtr.Zero), d = CreateCompatibleDC(s), b = CreateCompatibleBitmap(s, w, h), o = SelectObject(d, b);
    BitBlt(d, 0, 0, w, h, s, x, y, 0x00CC0020); SelectObject(d, o); DeleteDC(d); ReleaseDC(IntPtr.Zero, s); return b;
  }
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint x, uint y, int d, UIntPtr e);
}
"@
[U]::SetProcessDPIAware() | Out-Null
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force } catch { Write-Host "resolution: $_" }
Start-Sleep 2
$script:fails = @()
function Check($ok, $what) { if ($ok) { Write-Host "PASS  $what" } else { Write-Host "FAIL  $what"; $script:fails += $what } }

# (Start-Process -Wait would also wait for the Hub that setup opens at the end, so wait for setup alone)
$setup = Start-Process dist\Velvet-Hub-Setup.exe -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART" -PassThru
Check ($setup.WaitForExit(90000)) "setup finishes"
$exe = "C:\Program Files\Velvet Audio\Velvet Hub\Velvet Hub.exe"
Check (Test-Path $exe) "setup installs the Hub"
Start-Sleep 3
$p = Get-Process "Velvet Hub" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($p) { Write-Host "setup opened the Hub itself" } else { $p = Start-Process $exe -PassThru }
$null = $p.Handle   # keeps the exit code readable later
for ($i = 0; $i -lt 40 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 250; $p.Refresh() }
$h = $p.MainWindowHandle
Check ($h -ne 0) "window opens"
[U]::SetForegroundWindow($h) | Out-Null
Start-Sleep 5

function Shot($name) {
  $r = New-Object RECT; [U]::GetWindowRect($h, [ref]$r) | Out-Null
  $sb = [System.Windows.Forms.SystemInformation]::VirtualScreen
  $x = [Math]::Max(0, $r.L); $y = [Math]::Max(0, $r.T); $w = [Math]::Min($sb.Width, $r.R) - $x; $t = [Math]::Min($sb.Height, $r.B) - $y
  $b = [System.Drawing.Image]::FromHbitmap([U]::Grab($x, $y, $w, $t))
  $enc = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq "image/jpeg"
  $ep = New-Object System.Drawing.Imaging.EncoderParameters 1; $ep.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter ([System.Drawing.Imaging.Encoder]::Quality), 82L
  $m = New-Object System.IO.MemoryStream; $b.Save($m, $enc, $ep)
  Write-Host "SHOT-BEGIN $name"; [Convert]::ToBase64String($m.ToArray(), "InsertLineBreaks") -split "`r`n" | ForEach-Object { Write-Host $_ }; Write-Host "SHOT-END $name"
}
# an exact (lossless) piece of the window, in client coordinates
function Piece($name, $x, $y, $w, $t) {
  $q = New-Object PT; $q.X = $x; $q.Y = $y; [U]::ClientToScreen($h, [ref]$q) | Out-Null
  $b = [System.Drawing.Image]::FromHbitmap([U]::Grab($q.X, $q.Y, $w, $t))
  $m = New-Object System.IO.MemoryStream; $b.Save($m, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Host "SHOT-BEGIN $name"; [Convert]::ToBase64String($m.ToArray(), "InsertLineBreaks") -split "`r`n" | ForEach-Object { Write-Host $_ }; Write-Host "SHOT-END $name"
}
function Click($x, $y) { $q = New-Object PT; $q.X = $x; $q.Y = $y; [U]::ClientToScreen($h, [ref]$q) | Out-Null; [U]::SetCursorPos($q.X, $q.Y) | Out-Null; Start-Sleep -Milliseconds 250; [U]::mouse_event(2,0,0,0,[UIntPtr]::Zero); [U]::mouse_event(4,0,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 900 }
function Keys($k, $ms = 900) { [System.Windows.Forms.SendKeys]::SendWait($k); Start-Sleep -Milliseconds $ms }
function Version($id) { (Get-ItemProperty "HKLM:\SOFTWARE\Velvet Audio\Products\$id" -ErrorAction SilentlyContinue).Version }
function WaitFor($secs, $test) { for ($i = 0; $i -lt $secs * 4; $i++) { if (& $test) { return $true }; Start-Sleep -Milliseconds 250 }; return $false }

$c = New-Object RECT; [U]::GetClientRect($h, [ref]$c) | Out-Null; $W = $c.R; $mid = [int]($W / 2); Write-Host "client $W x $($c.B)"
Shot "library"
# light at rest?
$q = New-Object PT; [U]::ClientToScreen($h, [ref]$q) | Out-Null; [U]::SetCursorPos(2, 2) | Out-Null; Start-Sleep 2
$p.Refresh(); $a = $p.TotalProcessorTime.TotalMilliseconds; Start-Sleep 6; $p.Refresh(); $cpu = ($p.TotalProcessorTime.TotalMilliseconds - $a) / 60
Write-Host ("idle: {0:N2} % of one core, {1:N0} MB" -f $cpu, ($p.WorkingSet64 / 1MB))
Check ($cpu -lt 8) "light at rest"

Click ($W - 58) 34; Shot "menu"; Keys "{ESC}" 400
[U]::Ctrl("F"); Start-Sleep -Milliseconds 300; [U]::Type("slowmo"); Start-Sleep -Milliseconds 700; Shot "search"; Keys "{ENTER}" 1600; Shot "product"; Piece "glow" 160 50 420 300; Write-Host "colour depth $([System.Windows.Forms.Screen]::PrimaryScreen.BitsPerPixel)"
Write-Host "in front: $([U]::GetForegroundWindow() -eq $h)"
# a music program is open: the Hub must warn before it touches anything
Copy-Item C:\Windows\System32\PING.EXE "$env:TEMP\FL64.exe"
$daw = Start-Process "$env:TEMP\FL64.exe" -ArgumentList "-t","127.0.0.1" -PassThru -WindowStyle Hidden
Start-Sleep 1; [U]::SetForegroundWindow($h) | Out-Null; Write-Host "in front: $([U]::GetForegroundWindow() -eq $h)"
Click ($mid - 90) 384; Start-Sleep 1; Shot "music-program-open"
Check (-not (Version "halftime")) "nothing is installed while the warning is up"
Stop-Process -Id $daw.Id; Start-Sleep 1; Keys "{ESC}" 900
Click ($mid - 90) 384
Check (WaitFor 60 { Version "halftime" }) "SlowMo installs from the Hub"
Start-Sleep 3; Shot "installed-product"
Write-Host "version $(Version 'halftime')"; Get-ChildItem "C:\Program Files\Common Files\VST3" -Recurse -ErrorAction SilentlyContinue -Filter *.vst3 | ForEach-Object { Write-Host "  $($_.FullName)" }
Check ([bool](Get-ChildItem "C:\Program Files\Common Files\VST3" -Recurse -ErrorAction SilentlyContinue -Filter "*HalfTime*.vst3")) "the VST3 is in place"
Keys "^2" 1500; Shot "installed-list"
Click ($mid + 416) 237; Shot "row-menu"; Keys "{DOWN}{DOWN}{ENTER}" 1200; Shot "remove-question"; Keys "{ENTER}"
Check (WaitFor 40 { -not (Version "halftime") }) "SlowMo is removed from the Hub"
Start-Sleep 3; Shot "removed"
Check (-not (Get-ChildItem "C:\Program Files\Common Files\VST3" -Recurse -ErrorAction SilentlyContinue -Filter "*HalfTime*.vst3")) "the VST3 is gone"
$p.CloseMainWindow() | Out-Null
Check ($p.WaitForExit(8000)) "closes"
Write-Host "exit code $($p.ExitCode)"; Check ($p.ExitCode -eq 0) "closes cleanly"
if ($script:fails.Count) { Write-Host "FAILED: $($script:fails -join '; ')"; exit 1 }
