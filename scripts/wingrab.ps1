param(
  [Parameter(Mandatory=$true)][string]$Window,
  [string]$OutFile,
  [switch]$Stream,
  [string]$Backend = "auto"
)
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "..\tools\wingrab\WinGrab.exe"
if (-not (Test-Path $exe)) { $exe = Join-Path $here "..\..\tools\wingrab\WinGrab.exe" }
if (Test-Path $exe) {
  if ($Stream) {
    & $exe -Window $Window -Stream -Backend $Backend -IntervalMs 0 -Count 0
    exit $LASTEXITCODE
  }
  if (-not $OutFile) { throw "OutFile required unless -Stream" }
  & $exe -Window $Window -OutFile $OutFile -Backend $Backend
  exit $LASTEXITCODE
}

# Fallback: inline PrintWindow to BMP/SVBGRA when WinGrab.exe is not built.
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

function Get-SnapWindow([string]$needle) {
  $script:found = [IntPtr]::Zero
  [void][SvGrab]::EnumWindows({ param($h,$l)
    if (-not [SvGrab]::IsWindowVisible($h)) { return $true }
    $sb = New-Object System.Text.StringBuilder 512
    [void][SvGrab]::GetWindowText($h, $sb, $sb.Capacity)
    if ($sb.ToString().IndexOf($needle, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
      $script:found = $h; return $false
    }
    return $true
  }, [IntPtr]::Zero)
  return $script:found
}

function Grab-Bmp([IntPtr]$hwnd, [string]$path) {
  $rc = New-Object SvGrab+RECT
  [void][SvGrab]::GetClientRect($hwnd, [ref]$rc)
  $w = $rc.Right - $rc.Left; $h = $rc.Bottom - $rc.Top
  if ($w -le 0 -or $h -le 0) { throw "empty client" }
  $hdc = [SvGrab]::GetDC($hwnd)
  $mem = [SvGrab]::CreateCompatibleDC($hdc)
  $bmp = [SvGrab]::CreateCompatibleBitmap($hdc, $w, $h)
  $old = [SvGrab]::SelectObject($mem, $bmp)
  $ok = [SvGrab]::PrintWindow($hwnd, $mem, 2)
  if (-not $ok) { [void][SvGrab]::BitBlt($mem, 0, 0, $w, $h, $hdc, 0, 0, 0x00CC0020) }
  [void][SvGrab]::SelectObject($mem, $old)
  $img = [System.Drawing.Image]::FromHbitmap($bmp)
  $img.Save($path, [System.Drawing.Imaging.ImageFormat]::Bmp)
  $img.Dispose()
  [void][SvGrab]::DeleteObject($bmp); [void][SvGrab]::DeleteDC($mem); [void][SvGrab]::ReleaseDC($hwnd, $hdc)
  return @{ W = $w; H = $h }
}

if ($Stream) {
  throw "WinGrab.exe is required for BGRA streaming; build tools/wingrab first"
}
if (-not $OutFile) { throw "OutFile required" }
$hwnd = Get-SnapWindow $Window
if ($hwnd -eq [IntPtr]::Zero) { throw "window not found: $Window" }
$sz = Grab-Bmp $hwnd $OutFile
Write-Output ("OK {0}x{1} -> {2}" -f $sz.W, $sz.H, $OutFile)
