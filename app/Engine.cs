// The extracter's engine: builds the new program from the player's own one and writes "ctw-3d1.1.iso" next to the game. Same result as eboot/patch.py + eboot/mkiso.py.
using System; using System.Collections.Generic; using System.Globalization; using System.IO; using System.Linq; using System.Security.Cryptography; using System.Text;
class Problem : Exception { public Problem(string m) : base(m) { } }
class NeedProgram : Exception { }
delegate byte[] PartSource(string name);
static class Engine {
    public const string NAME = "ctw-3d1.1.iso", WRONG = "This is not the US version of GTA: Chinatown Wars for PSP (ULUS10490). Only that version works.";
    const string ELF_SHA = "f873499426d72dcd1ada1e54ec4528d0912a707330f9994de13293028edef9c9", EBOOT = "/PSP_GAME/SYSDIR/EBOOT.BIN", SFO = "/PSP_GAME/PARAM.SFO"; const int ELF_SIZE = 3692160;
    public class Entry { public long At; public int Size; public long Rec; }
    public static byte[] Read(Stream f, long at, int n) { var b = new byte[n]; f.Position = at; int k = 0; while (k < n) { int r = f.Read(b, k, n - k); if (r <= 0) throw new Problem("The game file is incomplete."); k += r; } return b; }
    static uint U32(byte[] b, int o) { return BitConverter.ToUInt32(b, o); } static int U16(byte[] b, int o) { return BitConverter.ToUInt16(b, o); }
    static void Set(byte[] b, int o, uint v) { BitConverter.GetBytes(v).CopyTo(b, o); }
    static byte[] Both(uint v) { var a = BitConverter.GetBytes(v); return a.Concat(a.Reverse()).ToArray(); }
    public static Dictionary<string, Entry> Files(Stream f) {
        var o = new Dictionary<string, Entry>(); if (f.Length < 0x9000) throw new Problem("This is not the original game. Please use an .iso made from your own disc."); var v = Read(f, 0x8000, 2048);
        if (Encoding.ASCII.GetString(v, 1, 5) != "CD001") throw new Problem("This is not the original game. Please use an .iso made from your own disc.");
        Walk(f, U32(v, 158), U32(v, 166), "", o, 0); return o; }
    static void Walk(Stream f, uint lba, uint size, string path, Dictionary<string, Entry> o, int depth) {
        if (depth > 8 || size > 1 << 20) return; var d = Read(f, (long)lba * 2048, (int)size);
        for (int i = 0; i < d.Length; ) { int n = d[i]; if (n == 0) { i = (i / 2048 + 1) * 2048; continue; } if (n < 34 || i + n > d.Length) throw new Problem("The game file is damaged."); int l = d[i + 32]; string name = Encoding.ASCII.GetString(d, i + 33, l).Split(';')[0]; uint a = U32(d, i + 2), s = U32(d, i + 10);
            if (!(l == 1 && d[i + 33] < 2)) { if ((d[i + 25] & 2) != 0) Walk(f, a, s, path + "/" + name, o, depth + 1); else o[path + "/" + name] = new Entry { At = (long)a * 2048, Size = (int)s, Rec = (long)lba * 2048 + i }; } i += n; } }
    public static byte[] Unlocked(string p) { // the unlocked game program, or null
        try { var i = new FileInfo(p); if (!i.Exists || i.Length < ELF_SIZE || i.Length > 1 << 23) return null; byte[] d; using (var f = File.OpenRead(p)) d = Read(f, 0, ELF_SIZE);
            using (var h = SHA256.Create()) return BitConverter.ToString(h.ComputeHash(d)).Replace("-", "").ToLower() == ELF_SHA ? d : null; } catch (IOException) { return null; } catch (UnauthorizedAccessException) { return null; } catch (Problem) { return null; } }
    public static byte[] Program(byte[] elf, string recipe, PartSource part) {
        byte[] b = null; Func<string, int> hex = s => int.Parse(s, NumberStyles.HexNumber); int size = 0;
        foreach (var line in recipe.Split('\n')) { var w = line.Trim().Split(' ');
            if (w[0] == "size") { size = int.Parse(w[1]); b = new byte[size]; }
            else if (w[0] == "elf") { if (elf.Length != int.Parse(w[1])) throw new Problem(WRONG); elf.CopyTo(b, 0); }
            else if (w[0] == "word") { int o = hex(w[1]); if (U32(elf, o) != Convert.ToUInt32(w[2], 16)) throw new Problem(WRONG); Set(b, o, Convert.ToUInt32(w[3], 16)); }
            else if (w[0] == "same") Array.Copy(elf, hex(w[2]), b, hex(w[1]), hex(w[3]));
            else if (w[0] == "part") { var d = part(w[1]); if (d == null || d.Length != hex(w[3])) throw new Problem("A part of the mod is missing (" + w[1] + ")."); d.CopyTo(b, hex(w[2])); } }
        return b; }
    static byte[] MoreMemory(byte[] d) { // asks a PSP-2000/3000 for its extra memory; a PSP-1000 ignores it
        int ko = (int)U32(d, 8), dof = (int)U32(d, 12), n = (int)U32(d, 16); var E = new List<Tuple<string, int, int, byte[]>>();
        for (int i = 0; i < n; i++) { int q = 20 + 16 * i, k = ko + U16(d, q), e = k; while (d[e] != 0) e++; var x = new byte[U32(d, q + 8)]; Array.Copy(d, dof + U32(d, q + 12), x, 0, x.Length); E.Add(Tuple.Create(Encoding.ASCII.GetString(d, k, e - k), U16(d, q + 2), (int)U32(d, q + 4), x)); }
        if (E.Any(x => x.Item1 == "MEMSIZE")) return null; E.Add(Tuple.Create("MEMSIZE", 0x404, 4, new byte[] { 1, 0, 0, 0 })); E.Sort((a, c) => string.CompareOrdinal(a.Item1, c.Item1));
        MemoryStream K = new MemoryStream(), D = new MemoryStream(), T = new MemoryStream(); var t = new BinaryWriter(T);
        foreach (var x in E) { t.Write((ushort)K.Length); t.Write((ushort)x.Item2); t.Write(x.Item3); t.Write(x.Item4.Length); t.Write((int)D.Length); var s = Encoding.ASCII.GetBytes(x.Item1 + "\0"); K.Write(s, 0, s.Length); D.Write(x.Item4, 0, x.Item4.Length); }
        while (K.Length % 4 != 0) K.WriteByte(0); var M = new MemoryStream(); var w = new BinaryWriter(M); w.Write(d, 0, 8); w.Write(20 + (int)T.Length); w.Write(20 + (int)(T.Length + K.Length)); w.Write(E.Count); w.Write(T.ToArray()); w.Write(K.ToArray()); w.Write(D.ToArray()); return M.ToArray(); }
    static long Copy(Stream f, Stream g, long total, long done, Action<int, string> say) { var buf = new byte[4 << 20]; int n; while ((n = f.Read(buf, 0, buf.Length)) > 0) { g.Write(buf, 0, n); done += n; say(5 + (int)(80 * done / total), "Writing the new game file..."); } return done; }
    static void Pad(Stream g) { if (g.Position % 2048 != 0) g.Write(new byte[2048 - g.Position % 2048], 0, (int)(2048 - g.Position % 2048)); }
    // city: the sharper city for a PSP-2000/3000, or null for a PSP-1000. Never changes the player's own file; an unfinished new one is removed.
    public static string Write(string src, byte[] neu, Action<Stream, Action<int, string>> city, Action<int, string> say) {
        string dst = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(src)), NAME), tmp = dst + ".part"; if (File.Exists(dst)) throw new Problem("\"" + NAME + "\" already exists next to your game. Move or delete it first.");
        bool mine = false; try {
            using (var f = File.OpenRead(src)) { var L = Files(f); if (!L.ContainsKey(EBOOT) || !L.ContainsKey(SFO) || f.Length % 2048 != 0) throw new Problem(WRONG); long extra = city == null ? 0 : City.SIZE, need = f.Length + extra + neu.Length + 8192;
                if (new DriveInfo(Path.GetPathRoot(dst)).AvailableFreeSpace < need + (32 << 20)) throw new Problem("Not enough free space next to your game. It needs " + Math.Ceiling(need / 1e8) / 10 + " GB.");
                using (var g = new FileStream(tmp, FileMode.Create, FileAccess.ReadWrite)) { mine = true; f.Position = 0; Copy(f, g, f.Length, 0, (p, t) => say(city == null ? p : 5 + (p - 5) / 8, t)); if (city != null) { city(g, (p, t) => say(15 + p * 70 / 100, t)); Pad(g); }
                    uint lba = (uint)(g.Position / 2048); g.Write(neu, 0, neu.Length); Pad(g); uint total = (uint)(g.Position / 2048);
                    g.Position = L[EBOOT].Rec + 2; g.Write(Both(lba), 0, 8); g.Write(Both((uint)neu.Length), 0, 8);
                    var s = MoreMemory(Read(f, L[SFO].At, L[SFO].Size)); if (s != null) { if (s.Length > 2048) throw new Problem(WRONG); g.Position = L[SFO].At; g.Write(s, 0, s.Length); g.Write(new byte[2048 - s.Length], 0, 2048 - s.Length); g.Position = L[SFO].Rec + 10; g.Write(Both((uint)s.Length), 0, 8); }
                    g.Position = 0x8000 + 80; g.Write(Both(total), 0, 8); g.Flush(true); } }
            say(90, "Checking the new game file..."); using (var g = File.OpenRead(tmp)) { var e = Files(g)[EBOOT]; if (!Read(g, e.At, e.Size).SequenceEqual(neu)) throw new Problem("The new file did not read back correctly. Is the disk full?"); }
            File.Move(tmp, dst); mine = false;
        } finally { if (mine && File.Exists(tmp)) File.Delete(tmp); }
        say(100, "Done"); return dst; }
}
