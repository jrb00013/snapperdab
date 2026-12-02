param(
  [Parameter(Mandatory=$true)][string]$Window,
  [Parameter(Mandatory=$true)][string]$OutFile
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public class SvGrab {
  public delegate bool Cb(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(Cb lp, IntPtr l);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdcBlt, uint nFlags);
  [DllImport("gdi32.dll")] public static extern IntPtr CreateCompatibleDC(IntPtr hdc);
  [DllImport("gdi32.dll")] public static extern IntPtr CreateCompatibleBitmap(IntPtr hdc, int w, int h);
  [DllImport("gdi32.dll")] public static extern IntPtr SelectObject(IntPtr hdc, IntPtr obj);
  [DllImport("gdi32.dll")] public static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, int rop);
  [DllImport("gdi32.dll")] public static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")] public static extern bool DeleteDC(IntPtr hdc);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
}
"@
$script:found = [IntPtr]::Zero
[void][SvGrab]::EnumWindows({ param($h,$l)
  if (-not [SvGrab]::IsWindowVisible($h)) { return $true }
  $sb = New-Object System.Text.StringBuilder 512
  [void][SvGrab]::GetWindowText($h, $sb, $sb.Capacity)
  if ($sb.ToString().IndexOf($Window, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
    $script:found = $h; return $false
  }
  return $true
}, [IntPtr]::Zero)
if ($script:found -eq [IntPtr]::Zero) { throw "window not found: $Window" }
$rc = New-Object SvGrab+RECT
[void][SvGrab]::GetClientRect($script:found, [ref]$rc)
$w = $rc.Right - $rc.Left; $h = $rc.Bottom - $rc.Top
if ($w -le 0 -or $h -le 0) { throw "empty client" }
$hdc = [SvGrab]::GetDC($script:found)
$mem = [SvGrab]::CreateCompatibleDC($hdc)
$bmp = [SvGrab]::CreateCompatibleBitmap($hdc, $w, $h)
$old = [SvGrab]::SelectObject($mem, $bmp)
$ok = [SvGrab]::PrintWindow($script:found, $mem, 2)
if (-not $ok) { [void][SvGrab]::BitBlt($mem, 0, 0, $w, $h, $hdc, 0, 0, 0x00CC0020) }
[void][SvGrab]::SelectObject($mem, $old)
$img = [System.Drawing.Image]::FromHbitmap($bmp)
$img.Save($OutFile, [System.Drawing.Imaging.ImageFormat]::Bmp)
$img.Dispose()
[void][SvGrab]::DeleteObject($bmp); [void][SvGrab]::DeleteDC($mem); [void][SvGrab]::ReleaseDC($script:found, $hdc)
Write-Output "OK ${w}x${h} -> $OutFile"
