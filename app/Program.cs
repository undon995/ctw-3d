// CTW 3D as a Windows program: pick your own copy of the game, get "CTW 3D.iso" next to it. Does the same as build.py.
using System; using System.Collections.Generic; using System.Drawing; using System.Drawing.Drawing2D; using System.IO; using System.Linq; using System.Reflection; using System.Security.Cryptography; using System.Text; using System.Text.RegularExpressions; using System.Threading; using System.Windows.Forms;
[assembly: AssemblyTitle("CTW 3D")] [assembly: AssemblyProduct("CTW 3D")] [assembly: AssemblyVersion("1.0.0.0")]
class Problem : Exception { public Problem(string m) : base(m) { } }
class NeedProgram : Exception { }
static class Maker {
    const string ELF_SHA = "f873499426d72dcd1ada1e54ec4528d0912a707330f9994de13293028edef9c9", EBOOT = "/PSP_GAME/SYSDIR/EBOOT.BIN", PAK = "/PSP_GAME/USRDIR/WAD/GAME.PAK", WRONG = "This is not the US version of GTA: Chinatown Wars (ULUS10490). Only that version works.";
    const int ELF_SIZE = 3692160; const uint T0 = 0x08804040, CODE = 0x08DA3C00, ROOM = 0xE000;
    class Entry { public long At; public int Size; public long Rec; }
    static byte[] Read(Stream f, long at, int n) { var b = new byte[n]; f.Position = at; int k = 0; while (k < n) { int r = f.Read(b, k, n - k); if (r <= 0) throw new Problem("The game file is incomplete."); k += r; } return b; }
    static uint U32(byte[] b, int o) { return BitConverter.ToUInt32(b, o); }
    static void Set(byte[] b, int o, uint v) { BitConverter.GetBytes(v).CopyTo(b, o); }
    static Dictionary<string, Entry> Files(Stream f) {
        var o = new Dictionary<string, Entry>(); if (f.Length < 0x9000) throw new Problem("This is not a PSP game file."); var v = Read(f, 0x8000, 2048);
        if (Encoding.ASCII.GetString(v, 1, 5) != "CD001") throw new Problem("This is not a plain .iso file. (A .cso has to be unpacked to .iso first.)");
        Walk(f, U32(v, 158), U32(v, 166), "", o, 0); return o;
    }
    static void Walk(Stream f, uint lba, uint size, string path, Dictionary<string, Entry> o, int depth) {
        if (depth > 8 || size > 1 << 20) return; var d = Read(f, (long)lba * 2048, (int)size);
        for (int i = 0; i < d.Length; ) { int n = d[i]; if (n == 0) { i = (i / 2048 + 1) * 2048; continue; } int l = d[i + 32]; string name = Encoding.ASCII.GetString(d, i + 33, l).Split(';')[0]; uint a = U32(d, i + 2), s = U32(d, i + 10);
            if (!(l == 1 && d[i + 33] < 2)) { if ((d[i + 25] & 2) != 0) Walk(f, a, s, path + "/" + name, o, depth + 1); else o[path + "/" + name] = new Entry { At = (long)a * 2048, Size = (int)s, Rec = (long)lba * 2048 + i }; } i += n; }
    }
    public static byte[] Unlocked(string p) { // the unlocked game program, or null
        try { var i = new FileInfo(p); if (!i.Exists || i.Length < ELF_SIZE || i.Length > 1 << 23) return null; byte[] d; using (var f = File.OpenRead(p)) d = Read(f, 0, ELF_SIZE);
            using (var h = SHA256.Create()) return BitConverter.ToString(h.ComputeHash(d)).Replace("-", "").ToLower() == ELF_SHA ? d : null; } catch (IOException) { return null; } catch (UnauthorizedAccessException) { return null; } catch (Problem) { return null; }
    }
    public static byte[] FindUnlocked(string iso) { // PPSSPP saves it in PSP\SYSTEM\DUMP; look in the usual places and next to the game and this program
        const string N = "ULUS10490_EBOOT.BIN", D = @"PSP\SYSTEM\DUMP"; string here = AppDomain.CurrentDomain.BaseDirectory, home = Path.GetDirectoryName(Path.GetFullPath(iso)), docs = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), user = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        var dirs = new List<string> { here, home, Path.Combine(docs, "PPSSPP", D), Path.Combine(user, "Documents", "PPSSPP", D) };
        foreach (var pr in System.Diagnostics.Process.GetProcesses()) try { if (pr.ProcessName.StartsWith("PPSSPP", StringComparison.OrdinalIgnoreCase)) dirs.Add(Path.Combine(Path.GetDirectoryName(pr.MainModule.FileName), "memstick", D)); } catch (Exception) { }
        foreach (var root in new[] { here, home, docs, Path.Combine(user, "Downloads"), Path.Combine(user, "Desktop"), Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles) }) try { foreach (var s in Directory.GetDirectories(root, "*ppsspp*")) dirs.Add(Path.Combine(s, "memstick", D)); } catch (Exception) { }
        foreach (var d in dirs.Distinct()) { var b = Unlocked(Path.Combine(d, N)); if (b != null) return b; } return null;
    }
    static byte[] Res(string n) { using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(n)) { var m = new MemoryStream(); s.CopyTo(m); return m.ToArray(); } }
    static byte[] Hook(byte[] pak, Dictionary<string, uint> at) {
        var sheets = new Dictionary<int, byte[]>(); int[] o = { 0xeb800, 0x10c000, 0x12c800, 0x14d000, 0x16d800, 0x18e000 };
        for (int k = 0; k < 6; k++) { var b = new byte[16 + 0x20000]; Array.Copy(pak, o[k], b, 0, b.Length); if (b[4] != 9 || b[5] != 9) throw new Problem(WRONG); sheets[203 + k] = b; }
        var fr = new byte[0xf754]; Array.Copy(pak, 0xdc000, fr, 0, fr.Length); People.Load(sheets, fr);
        byte[] index, data, h = Res("hook.bin"), skin = People.Skins(); People.Poses(out index, out data);
        if (skin.Length != 0x1020 || index.Length != 0x450 || data.Length != 23358) throw new Problem(WRONG);
        skin.CopyTo(h, at["skin"] - CODE); index.CopyTo(h, at["pose_index"] - CODE); data.CopyTo(h, at["pose_data"] - CODE); return h;
    }
    static byte[] Patch(byte[] elf, byte[] h, Dictionary<string, uint> at) {
        Func<uint, int> o = a => (int)(a - T0 + 0x1018); Func<uint, uint, uint> jump = (op, a) => op << 26 | (a >> 2 & 0x3FFFFFF); var b = (byte[])elf.Clone();
        Action<uint, uint, uint> put = (a, old, neu) => { if (U32(b, o(a)) != old) throw new Problem(WRONG); Set(b, o(a), neu); };
        put(0x088559AC, 0x27BDFE50, jump(2, CODE)); put(0x088559B0, 0xAFB00194, 0); // camera
        put(0x8B74A50 + 68, 0x88CA5C4, at["process"]); put(0x8B749D8 + 68, 0x88C91C0, at["process"]); put(0x8B74AC8 + 68, 0x88CD17C, at["process"]); put(0x8B7E00C + 68, 0x89AF35C, at["process"]);
        put(0x89B1F8C, jump(3, 0x89B1AFC), jump(3, at["tilt_site"])); put(0x89B2770, jump(3, 0x89E1824), jump(3, at["finish"])); // people
        put(0x8A617D8, jump(3, 0x89E06E4), jump(3, at["visible"])); put(0x8A61D50, jump(3, 0x8A616FC), jump(3, at["cuts"])); put(0x8A61D68, jump(3, 0x89E0720), jump(3, at["cutter"])); put(0x8A61C40, 0x12C00005, 0x12C00035); // water
        put(0x8921C34, jump(3, 0x8B35374), jump(3, at["pads"])); // buttons: the D-pad looks around
        put(0x88D2318, jump(3, 0x8A8DF20), jump(3, at["haze"])); // no white fog at night
        uint off = U32(b, 88), va = U32(b, 92), fs = U32(b, 100); if (off != 0x385000 || va != 0x08BC7FA0 || fs != 0x110 || U32(b, 104) != 0x1DBC28 || h.Length > ROOM) throw new Problem(WRONG);
        int len = (int)(CODE + ROOM - va), pos = (b.Length + 0xFFF) & ~0xFFF; var n = new byte[pos + len]; b.CopyTo(n, 0); Array.Copy(b, off, n, pos, fs); h.CopyTo(n, pos + (int)(CODE - va));
        Set(n, 88, (uint)pos); Set(n, 100, (uint)len); Set(n, 104, (uint)len); return n;
    }
    static byte[] Both(uint v) { var a = BitConverter.GetBytes(v); return a.Concat(a.Reverse()).ToArray(); }
    public static string Make(string src, byte[] elf, Action<int, string> say) {
        string dst = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(src)), "CTW 3D.iso"), tmp = dst + ".part"; say(0, "Checking your game..."); byte[] neu; long rec;
        using (var f = File.OpenRead(src)) { var L = Files(f); if (!L.ContainsKey(EBOOT) || !L.ContainsKey(PAK)) throw new Problem(WRONG); if (File.Exists(dst)) throw new Problem("\"CTW 3D.iso\" already exists next to your game. Move or delete it first.");
            if (elf == null) elf = FindUnlocked(src); if (elf == null) throw new NeedProgram(); rec = L[EBOOT].Rec; say(2, "Making the 3D people from your game's pictures..."); var pak = Read(f, L[PAK].At, 0x240000);
            var at = new Dictionary<string, uint>(); foreach (Match m in Regex.Matches(Encoding.ASCII.GetString(Res("hook.json")), "\"(\\w+)\": \"0x(\\w+)\"")) at[m.Groups[1].Value] = Convert.ToUInt32(m.Groups[2].Value, 16);
            neu = Patch(elf, Hook(pak, at), at); if (new DriveInfo(Path.GetPathRoot(dst)).AvailableFreeSpace < f.Length + (64 << 20)) throw new Problem("Not enough free space next to your game. It needs about 1 GB."); }
        try {
            using (var f = File.OpenRead(src)) using (var g = new FileStream(tmp, FileMode.Create, FileAccess.ReadWrite)) { var buf = new byte[4 << 20]; long done = 0; int n; while ((n = f.Read(buf, 0, buf.Length)) > 0) { g.Write(buf, 0, n); done += n; say(5 + (int)(90 * done / f.Length), "Writing the new game file..."); }
                if (done % 2048 != 0) g.Write(new byte[2048 - done % 2048], 0, (int)(2048 - done % 2048)); long end = g.Position; g.Write(neu, 0, neu.Length); if (neu.Length % 2048 != 0) g.Write(new byte[2048 - neu.Length % 2048], 0, 2048 - neu.Length % 2048); long total = g.Position / 2048;
                g.Position = rec + 2; g.Write(Both((uint)(end / 2048)), 0, 8); g.Write(Both((uint)neu.Length), 0, 8); g.Position = 0x8000 + 80; g.Write(Both((uint)total), 0, 8); g.Flush(true); }
            say(97, "Checking the new game file..."); using (var g = File.OpenRead(tmp)) { var e = Files(g)[EBOOT]; if (!Read(g, e.At, e.Size).SequenceEqual(neu)) throw new Problem("The new file did not read back correctly. Is the disk full?"); }
            File.Move(tmp, dst);
        } finally { if (File.Exists(tmp)) File.Delete(tmp); }
        say(100, "Done"); return dst;
    }
}
class Window : Form {
    static readonly Color INK = Color.FromArgb(18, 14, 24), DUSK = Color.FromArgb(58, 20, 34), RED = Color.FromArgb(196, 30, 42), DARKRED = Color.FromArgb(132, 16, 30), GOLD = Color.FromArgb(236, 186, 84), CREAM = Color.FromArgb(250, 238, 214);
    const int W = 640, H = 460; Button go = new Button(); string iso, made, msg = ""; byte[] elf; int percent = -1; float k = 1;
    const string START = "Choose your own copy of GTA: Chinatown Wars\n(US version, .iso), or drop it on this window.\n\nYou get \"CTW 3D.iso\" next to it. Your original is not changed.";
    [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    public static void Sharp() { SetProcessDPIAware(); }
    public Window(string file) {
        using (var g = CreateGraphics()) k = g.DpiX / 96f; AutoScaleMode = AutoScaleMode.None; Text = "CTW 3D"; ClientSize = new Size((int)(W * k), (int)(H * k)); FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen; AllowDrop = true; DoubleBuffered = true; BackColor = INK; Icon = Lantern();
        go.SetBounds((int)(150 * k), (int)(352 * k), (int)(340 * k), (int)(50 * k)); go.FlatStyle = FlatStyle.Flat; go.FlatAppearance.BorderColor = GOLD; go.FlatAppearance.BorderSize = Math.Max(1, (int)(1.5f * k)); go.FlatAppearance.MouseOverBackColor = Color.FromArgb(220, 44, 54); go.FlatAppearance.MouseDownBackColor = DARKRED; go.BackColor = RED; go.ForeColor = CREAM; go.Font = F(12.5f, FontStyle.Bold); go.Cursor = Cursors.Hand; AcceptButton = go;
        Controls.Add(go); go.Click += (s, e) => Next(); Show(START, "Choose game file");
        DragEnter += (s, e) => { if (e.Data.GetDataPresent(DataFormats.FileDrop) && go.Visible) e.Effect = DragDropEffects.Copy; }; DragDrop += (s, e) => Take(((string[])e.Data.GetData(DataFormats.FileDrop))[0]);
        if (file != null) Shown += (s, e) => Take(file);
    }
    Font F(float pt, FontStyle s = FontStyle.Regular, string n = "Segoe UI") { return new Font(n, pt * 96 / 72 * k, s, GraphicsUnit.Pixel); }
    static void Lamp(Graphics g, float x, float y, float r) { // one paper lantern hanging at x, y
        using (var glow = new GraphicsPath()) { glow.AddEllipse(x - r * 2.6f, y - r * 1.4f, r * 5.2f, r * 5.2f); using (var b = new PathGradientBrush(glow) { CenterColor = Color.FromArgb(90, 255, 120, 50), SurroundColors = new[] { Color.Transparent } }) g.FillPath(b, glow); }
        var body = new RectangleF(x - r * 1.15f, y + r * .3f, r * 2.3f, r * 1.8f); using (var b = new LinearGradientBrush(body, Color.FromArgb(240, 70, 50), DARKRED, 90f)) g.FillEllipse(b, body);
        using (var p = new Pen(Color.FromArgb(120, GOLD), Math.Max(.8f, r * .06f))) { g.DrawEllipse(p, body); g.DrawEllipse(p, x - r * .6f, body.Y, r * 1.2f, body.Height); g.DrawLine(p, x, body.Y, x, body.Bottom); g.DrawLine(p, x, body.Bottom, x, body.Bottom + r * .9f); g.DrawLine(p, x - r * .16f, body.Bottom, x - r * .16f, body.Bottom + r * .75f); g.DrawLine(p, x + r * .16f, body.Bottom, x + r * .16f, body.Bottom + r * .75f); }
        using (var b = new SolidBrush(GOLD)) { g.FillRectangle(b, x - r * .5f, body.Y - r * .12f, r, r * .24f); g.FillRectangle(b, x - r * .5f, body.Bottom - r * .12f, r, r * .24f); }
    }
    static Icon Lantern() { using (var b = new Bitmap(32, 32)) { using (var g = Graphics.FromImage(b)) { g.SmoothingMode = SmoothingMode.AntiAlias; Lamp(g, 16, 0, 11.5f); } return Icon.FromHandle(b.GetHicon()); } }
    static void Roof(Graphics g, Brush b, float x, float y, float w, float h, int floors) { // a house with curved eaves
        for (int i = 0; i < floors; i++) { float s = i * w * .11f, t = y - i * h, l = x + s, r = x + w - s, o = w * .11f; g.FillRectangle(b, l, t - h * .7f, r - l, h * .75f);
            using (var p = new GraphicsPath()) { p.AddBezier(l - o, t - h * .86f, l + o * .4f, t - h * .72f, l + (r - l) * .25f, t - h * .9f, l + (r - l) * .32f, t - h * 1.12f); p.AddLine(l + (r - l) * .68f, t - h * 1.12f, l + (r - l) * .68f, t - h * 1.12f); p.AddBezier(l + (r - l) * .68f, t - h * 1.12f, r - (r - l) * .25f, t - h * .9f, r - o * .4f, t - h * .72f, r + o, t - h * .86f); p.AddLine(r, t - h * .62f, l, t - h * .62f); p.CloseFigure(); g.FillPath(b, p); } }
    }
    protected override void OnPaint(PaintEventArgs e) {
        var g = e.Graphics; g.SmoothingMode = SmoothingMode.AntiAlias; g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.ClearTypeGridFit; var st = g.Save(); g.ScaleTransform(k, k);
        using (var b = new LinearGradientBrush(new Rectangle(0, 0, W, H + 1), INK, DUSK, 90f)) g.FillRectangle(b, 0, 0, W, H);
        using (var b = new SolidBrush(Color.FromArgb(40, 16, 32))) { Roof(g, b, 20, H, 120, 44, 3); Roof(g, b, 190, H, 90, 34, 2); Roof(g, b, 400, H, 80, 32, 2); Roof(g, b, 505, H, 120, 46, 3); }
        using (var b = new SolidBrush(Color.FromArgb(24, 10, 20))) { Roof(g, b, -40, H, 110, 38, 2); Roof(g, b, 110, H, 110, 30, 1); Roof(g, b, 280, H, 130, 30, 1); Roof(g, b, 580, H, 110, 38, 2); }
        using (var b = new SolidBrush(Color.FromArgb(170, GOLD))) foreach (var p in new[] { new Point(60, 432), new Point(92, 432), new Point(548, 430), new Point(580, 430), new Point(150, 446), new Point(330, 446), new Point(356, 446) }) g.FillRectangle(b, p.X, p.Y, 6, 8);
        using (var p = new Pen(Color.FromArgb(150, GOLD), 1.2f)) g.DrawBezier(p, -10, 6, 150, 60, 490, 60, W + 10, 6); // the string, and lanterns on it
        foreach (int x in new[] { 52, 128, 512, 588 }) { double t = (x + 10.0) / (W + 20), y = 6 + 162 * t * (1 - t); Lamp(g, x, (float)y, x == 52 || x == 588 ? 15 : 18); }
        g.Restore(st); var mid = new StringFormat { Alignment = StringAlignment.Center };
        using (var f = F(34, FontStyle.Bold)) using (var b = new SolidBrush(GOLD)) g.DrawString("CTW 3D", f, b, new RectangleF(0, 58 * k, W * k, 60 * k), mid);
        using (var f = F(11.5f, FontStyle.Regular, "Microsoft YaHei")) using (var b = new SolidBrush(Color.FromArgb(200, CREAM))) g.DrawString("\u5510 \u4eba \u8857   street view", f, b, new RectangleF(0, 120 * k, W * k, 28 * k), mid); // "Chinatown"
        var box = new RectangleF(60 * k, 160 * k, 520 * k, 176 * k); using (var b = new SolidBrush(Color.FromArgb(150, 12, 8, 16))) g.FillRectangle(b, box); using (var p = new Pen(Color.FromArgb(110, GOLD), k)) g.DrawRectangle(p, box.X, box.Y, box.Width, box.Height);
        mid.LineAlignment = StringAlignment.Center; box.Inflate(-14 * k, -6 * k); using (var f = F(step == Step.Program ? 9.5f : 10.5f)) using (var b = new SolidBrush(CREAM)) g.DrawString(msg, f, b, box, mid);
        if (percent >= 0) { var r = new RectangleF(150 * k, 368 * k, 340 * k, 16 * k); using (var b = new SolidBrush(Color.FromArgb(60, 24, 36))) g.FillRectangle(b, r); if (percent > 0) { var q = r; q.Width *= percent / 100f; using (var b = new LinearGradientBrush(r, RED, GOLD, 0f)) g.FillRectangle(b, q); } using (var p = new Pen(GOLD, k)) g.DrawRectangle(p, r.X, r.Y, r.Width, r.Height); }
        using (var f = F(8)) using (var b = new SolidBrush(Color.FromArgb(150, CREAM))) g.DrawString("Fan project. No game files included. Not made by Rockstar Games.", f, b, new RectangleF(0, 410 * k, W * k, 20 * k), new StringFormat { Alignment = StringAlignment.Center });
    }
    enum Step { Game, Program, Done } Step step = Step.Game;
    void Show(string t, string b) { msg = t; go.Text = b; percent = -1; go.Visible = true; go.Focus(); Invalidate(); }
    string Pick(string title, string filter) { using (var d = new OpenFileDialog { Title = title, Filter = filter }) return d.ShowDialog(this) == DialogResult.OK ? d.FileName : null; }
    void Next() {
        if (step == Step.Done) { System.Diagnostics.Process.Start("explorer.exe", "/select,\"" + made + "\""); return; }
        if (step == Step.Program) { if ((elf = Maker.FindUnlocked(iso)) != null) { Run(); return; } Take(Pick("Choose ULUS10490_EBOOT.BIN", "ULUS10490_EBOOT.BIN|*.BIN;*.elf|All files|*.*")); return; }
        Take(Pick("Choose your GTA: Chinatown Wars game file", "PSP game (*.iso)|*.iso|All files|*.*"));
    }
    void Take(string f) {
        if (f == null) return; if (step != Step.Program || f.EndsWith(".iso", StringComparison.OrdinalIgnoreCase)) { iso = f; Run(); return; }
        if ((elf = Maker.Unlocked(f)) != null) Run(); else MessageBox.Show(this, "That is not the right file. It should be ULUS10490_EBOOT.BIN, saved by PPSSPP from the US version of the game.", "CTW 3D");
    }
    void Run() {
        go.Visible = false; percent = 0; Invalidate(); var use = elf;
        new Thread(() => { string d = null, err = null; bool need = false; try { d = Maker.Make(iso, use, (p, t) => BeginInvoke((Action)(() => { percent = p; msg = t; Invalidate(); }))); } catch (NeedProgram) { need = true; } catch (Problem x) { err = x.Message; } catch (Exception x) { err = "Something went wrong: " + x.Message; }
            BeginInvoke((Action)(() => { if (d != null) { made = d; step = Step.Done; Show("Done!\n\nYour new game file is:\n" + d + "\n\nCopy it to the ISO folder on your PSP, or open it in PPSSPP.", "Show the file"); }
                else if (need) { step = Step.Program; Show("One step is needed, only once: PPSSPP has to unlock the game's program.\n\n1. In PPSSPP: Settings > Tools > Developer tools > Dump files, turn on the decrypted EBOOT.\n2. Start your original game once, then close it.\n3. Press the button. If I can't find the file by myself, choose it: ULUS10490_EBOOT.BIN in PPSSPP's PSP\\SYSTEM\\DUMP folder.", "I did that, continue"); }
                else { step = Step.Game; Show(err + "\n\n" + START, "Choose game file"); } })); }) { IsBackground = true }.Start();
    }
    [STAThread] static int Main(string[] a) {
        if (a.Length > 1 && a[0] == "--quiet") { // for scripts: CTW3D.exe --quiet game.iso [unlocked program]
            try { Maker.Make(a[1], a.Length > 2 ? Maker.Unlocked(a[2]) : null, (p, t) => { }); return 0; } catch (NeedProgram) { return 2; } catch (Exception) { return 1; } }
        Window.Sharp(); Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false); Application.Run(new Window(a.Length > 0 ? a[0] : null)); return 0;
    }
}
