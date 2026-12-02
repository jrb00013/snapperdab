// WinGrab — BitBlt a window client area to a 32-bit BMP (StillVault companion)
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;

class WinGrab {
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumWindowsProc lp, IntPtr l);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr hdc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr hdc, int w, int h);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr hdc, IntPtr obj);
  [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, int rop);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr hdc);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdcBlt, uint nFlags);
  [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);

  delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] struct RECT { public int Left, Top, Right, Bottom; }
  [StructLayout(LayoutKind.Sequential)] struct POINT { public int X, Y; }
  const int SRCCOPY = 0x00CC0020;

  static IntPtr FindWindow(string needle) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      if (!IsWindowVisible(h)) return true;
      var sb = new StringBuilder(512);
      GetWindowText(h, sb, sb.Capacity);
      if (sb.ToString().IndexOf(needle, StringComparison.OrdinalIgnoreCase) >= 0) {
        found = h; return false;
      }
      return true;
    }, IntPtr.Zero);
    return found;
  }

  static int Main(string[] args) {
    string window = null, outfile = null;
    for (int i = 0; i < args.Length; i++) {
      if (args[i] == "-Window" && i + 1 < args.Length) window = args[++i];
      else if (args[i] == "-OutFile" && i + 1 < args.Length) outfile = args[++i];
    }
    if (string.IsNullOrEmpty(window) || string.IsNullOrEmpty(outfile)) {
      Console.Error.WriteLine("WinGrab -Window NEEDLE -OutFile path.bmp");
      return 2;
    }
    var hwnd = FindWindow(window);
    if (hwnd == IntPtr.Zero) { Console.Error.WriteLine("window not found: " + window); return 1; }
    RECT rc; GetClientRect(hwnd, out rc);
    int w = rc.Right - rc.Left, h = rc.Bottom - rc.Top;
    if (w <= 0 || h <= 0) { Console.Error.WriteLine("empty client"); return 1; }

    var hdc = GetDC(hwnd);
    var mem = CreateCompatibleDC(hdc);
    var bmp = CreateCompatibleBitmap(hdc, w, h);
    var old = SelectObject(mem, bmp);
    // PrintWindow works better for GPU/D3D/Vulkan presenters than BitBlt alone
    bool ok = PrintWindow(hwnd, mem, 2 /* PW_RENDERFULLCONTENT */);
    if (!ok) BitBlt(mem, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(mem, old);

    using (var gdi = Image.FromHbitmap(bmp)) {
      gdi.Save(outfile, ImageFormat.Bmp);
    }
    DeleteObject(bmp); DeleteDC(mem); ReleaseDC(hwnd, hdc);
    Console.WriteLine("OK " + w + "x" + h + " -> " + outfile);
    return 0;
  }
}
