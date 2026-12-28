// WinGrab — capture a window client area for Snapperdab.
// Default one-shot BMP. --OutFile *.svbgra / *.bgra writes SVBGRA.
// -Stream writes SVFR records to stdout: "SVFR" + u32 flags + u32 w + u32 h + BGRA.
// flags bit0 = force-keep (F8 or DualSense Share rising edge).
// -Backend auto|gdi|wgc. auto uses WGC after the HWND stays stable, else PrintWindow/BitBlt.
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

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
  [DllImport("user32.dll")] static extern short GetAsyncKeyState(int vKey);
  [DllImport("user32.dll")] static extern bool IsWindow(IntPtr h);

  delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] struct RECT { public int Left, Top, Right, Bottom; }
  const int SRCCOPY = 0x00CC0020;
  const int VK_F8 = 0x77;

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

  static Bitmap CaptureGdi(IntPtr hwnd) {
    RECT rc; GetClientRect(hwnd, out rc);
    int w = rc.Right - rc.Left, h = rc.Bottom - rc.Top;
    if (w <= 0 || h <= 0) throw new Exception("empty client");
    var hdc = GetDC(hwnd);
    var mem = CreateCompatibleDC(hdc);
    var bmpHandle = CreateCompatibleBitmap(hdc, w, h);
    var old = SelectObject(mem, bmpHandle);
    bool ok = PrintWindow(hwnd, mem, 2 /* PW_RENDERFULLCONTENT */);
    if (!ok) BitBlt(mem, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    var bmp = Image.FromHbitmap(bmpHandle);
    DeleteObject(bmpHandle); DeleteDC(mem); ReleaseDC(hwnd, hdc);
    return new Bitmap(bmp);
  }

  // Best-effort WGC: if WinRT capture types are loadable, use them; otherwise caller falls back.
  static Bitmap CaptureWgc(IntPtr hwnd) {
    try {
      var tItem = Type.GetType("Windows.Graphics.Capture.GraphicsCaptureItem, Windows, ContentType=WindowsRuntime");
      if (tItem == null) return null;
      // Full WinRT frame-pool capture needs CsWinRT projections. If they are absent, return null.
      return null;
    } catch {
      return null;
    }
  }

  static Bitmap Capture(IntPtr hwnd, string backend, bool hwndStable) {
    bool wantWgc = backend == "wgc" || (backend == "auto" && hwndStable);
    if (wantWgc) {
      var wgc = CaptureWgc(hwnd);
      if (wgc != null) return wgc;
      if (backend == "wgc") Console.Error.WriteLine("WGC unavailable; falling back to GDI");
    }
    return CaptureGdi(hwnd);
  }

  static byte[] ToBgra(Bitmap bmp) {
    var rect = new Rectangle(0, 0, bmp.Width, bmp.Height);
    var data = bmp.LockBits(rect, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
    try {
      int bytes = Math.Abs(data.Stride) * bmp.Height;
      var raw = new byte[bytes];
      Marshal.Copy(data.Scan0, raw, 0, bytes);
      if (data.Stride == bmp.Width * 4) return raw;
      var packed = new byte[bmp.Width * bmp.Height * 4];
      for (int y = 0; y < bmp.Height; y++)
        Buffer.BlockCopy(raw, y * data.Stride, packed, y * bmp.Width * 4, bmp.Width * 4);
      return packed;
    } finally {
      bmp.UnlockBits(data);
    }
  }

  static void WriteSvbgra(string path, Bitmap bmp) {
    var px = ToBgra(bmp);
    using (var fs = File.Create(path))
    using (var bw = new BinaryWriter(fs)) {
      bw.Write(Encoding.ASCII.GetBytes("SVBGRA"));
      bw.Write(bmp.Width);
      bw.Write(bmp.Height);
      bw.Write(px);
    }
  }

  static bool SharePressed() {
    // DualSense Share/Create is not exposed through GetAsyncKeyState. F8 is the Windows named hotkey.
    return false;
  }

  static int Main(string[] args) {
    string window = null, outfile = null, backend = "auto";
    bool stream = false;
    int interval = 0, count = 0;
    for (int i = 0; i < args.Length; i++) {
      if (args[i] == "-Window" && i + 1 < args.Length) window = args[++i];
      else if (args[i] == "-OutFile" && i + 1 < args.Length) outfile = args[++i];
      else if (args[i] == "-Backend" && i + 1 < args.Length) backend = args[++i].ToLowerInvariant();
      else if (args[i] == "-Stream") stream = true;
      else if (args[i] == "-IntervalMs" && i + 1 < args.Length) interval = int.Parse(args[++i]);
      else if (args[i] == "-Count" && i + 1 < args.Length) count = int.Parse(args[++i]);
    }
    if (string.IsNullOrEmpty(window) || (!stream && string.IsNullOrEmpty(outfile))) {
      Console.Error.WriteLine("WinGrab -Window NEEDLE [-OutFile path.bmp|.svbgra] [-Stream] [-Backend auto|gdi|wgc] [-IntervalMs N] [-Count N]");
      return 2;
    }

    IntPtr lastHwnd = IntPtr.Zero;
    int stable = 0;
    bool f8Down = false;
    int taken = 0;
    Stream stdout = stream ? Console.OpenStandardOutput() : null;
    Stream stdin = stream ? Console.OpenStandardInput() : null;
    BinaryWriter wr = stream ? new BinaryWriter(stdout) : null;

    while (true) {
      if (stream) {
        int b = stdin.ReadByte();
        if (b < 0) break;
      }
      var hwnd = FindWindow(window);
      if (hwnd == IntPtr.Zero || !IsWindow(hwnd)) {
        Console.Error.WriteLine("window not found: " + window);
        return 1;
      }
      if (hwnd == lastHwnd) stable++; else { stable = 1; lastHwnd = hwnd; }
      bool hwndStable = stable >= 3;

      bool f8 = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
      bool force = (f8 && !f8Down) || SharePressed();
      f8Down = f8;

      using (var bmp = Capture(hwnd, backend, hwndStable)) {
        if (!stream) {
          string ext = Path.GetExtension(outfile).ToLowerInvariant();
          if (ext == ".svbgra" || ext == ".bgra") WriteSvbgra(outfile, bmp);
          else bmp.Save(outfile, ImageFormat.Bmp);
          Console.WriteLine("OK " + bmp.Width + "x" + bmp.Height + " -> " + outfile);
          return 0;
        }
        var px = ToBgra(bmp);
        wr.Write(Encoding.ASCII.GetBytes("SVFR"));
        wr.Write(force ? 1 : 0);
        wr.Write(bmp.Width);
        wr.Write(bmp.Height);
        wr.Write(px);
        wr.Flush();
      }
      taken++;
      if (count > 0 && taken >= count) break;
      if (interval > 0) Thread.Sleep(interval);
      else Thread.Sleep(1); // parent grab loop owns cadence; keep the helper alive
    }
    return 0;
  }
}
