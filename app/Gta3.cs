// The player's own GTA III for PS2, as an .iso: reads the moves out of it. Nothing from it is part of this program.
using System; using System.Collections.Generic; using System.IO; using System.Linq; using System.Text;
class Gta3 {
    class Key { public double T; public double[] Q, P; }
    public const string NOT = Window.REAL, WHY = "GTA III (PS2) is needed because its animations and player go into Chinatown Wars.";
    static readonly string[] BONES = { "Swaist", "Smid", "Storso", "Shead", "Supperarmr", "Slowerarmr", "SRhand", "Supperarml", "Slowerarml", "SLhand", "Supperlegr", "Slowerlegr", "Sfootr", "Supperlegl", "Slowerlegl", "Sfootl" };
    Dictionary<string, Dictionary<string, List<Key>>> A = new Dictionary<string, Dictionary<string, List<Key>>>();
    // moves.txt: "move <name> <anim> <first frame> <frames> <loop 0|1> <from> <to>", and the body's joints
    static IEnumerable<string[]> Lines(string plan, string kind) { return plan.Split('\n').Select(l => l.Trim().Split(' ')).Where(w => w[0] == kind); }
    static double D(string s) { return double.Parse(s, System.Globalization.CultureInfo.InvariantCulture); }
    public static Gta3 Open(string iso, string plan) {
        using (var f = File.OpenRead(iso)) { var L = Engine.Files(f); foreach (var n in new[] { "/SYSTEM.CNF", "/ANIM/PED.IFP", "/MODELS/GTA3.IMG" }) if (!L.ContainsKey(n)) throw new Problem(Window.REAL);
            var e = L["/ANIM/PED.IFP"]; if (e.Size < 1000 || e.Size > 32 << 20) throw new Problem(NOT); var g = new Gta3(); try { g.Parse(Engine.Read(f, e.At, e.Size)); } catch (ArgumentException) { throw new Problem("The animations on this GTA III can not be read."); } catch (IndexOutOfRangeException) { throw new Problem("The animations on this GTA III can not be read."); }
            var gone = Lines(plan, "move").Select(w => w[2]).Where(n => !g.A.ContainsKey(n)).ToList(); if (gone.Count > 0) throw new Problem("This GTA III does not have all the animations. Missing: " + string.Join(", ", gone.Take(3))); return g; } }
    void Parse(byte[] d) { int o = 0; Func<string, int> head = want => { if (Encoding.ASCII.GetString(d, o, 4) != want) throw new ArgumentException(); int n = BitConverter.ToInt32(d, o + 4); o += 8; if (n < 0 || n > d.Length) throw new ArgumentException(); return n; }; Func<int, int> up = n => (n + 3) & ~3; Func<int, int, string> text = (a, n) => Encoding.ASCII.GetString(d, a, n).Split('\0')[0];
        head("ANPK"); int k = head("INFO"), count = BitConverter.ToInt32(d, o); o += up(k);
        for (int i = 0; i < count; i++) { k = head("NAME"); string name = text(o, k); o += up(k); head("DGAN"); k = head("INFO"); int nb = BitConverter.ToInt32(d, o); o += up(k); var B = new Dictionary<string, List<Key>>();
            for (int b = 0; b < nb; b++) { head("CPAN"); k = head("ANIM"); string bone = text(o, 28); int fr = BitConverter.ToInt32(d, o + 28); o += up(k); var K = new List<Key>();
                if (fr > 0) { string t = Encoding.ASCII.GetString(d, o, 4); int c = t == "KR00" ? 5 : t == "KRT0" ? 8 : t == "KRTS" ? 11 : 0; if (c == 0) throw new ArgumentException(); k = BitConverter.ToInt32(d, o + 4); o += 8; if (fr * (long)c * 4 > k) throw new ArgumentException();
                    for (int j = 0; j < fr; j++) { var v = new double[c]; for (int x = 0; x < c; x++) v[x] = BitConverter.ToSingle(d, o + (j * c + x) * 4); K.Add(new Key { T = v[c - 1], Q = new[] { v[0], v[1], v[2], v[3] }, P = c > 5 ? new[] { v[4], v[5], v[6] } : null }); } o += up(k); }
                B[bone] = K; } A[name] = B; } }
    static Key At(List<Key> K, double t) { Key a = K[K.Count - 1], b = a; for (int i = 0; i + 1 < K.Count; i++) if (t <= K[i + 1].T) { a = K[i]; b = K[i + 1]; break; }
        double k = b.T > a.T ? (t - a.T) / (b.T - a.T) : 0, dot = 0, l = 0; k = Math.Max(0, Math.Min(1, k)); for (int i = 0; i < 4; i++) dot += a.Q[i] * b.Q[i]; double s = dot >= 0 ? 1 : -1; var q = new double[4]; for (int i = 0; i < 4; i++) { q[i] = a.Q[i] + (s * b.Q[i] - a.Q[i]) * k; l += q[i] * q[i]; } l = Math.Sqrt(l); for (int i = 0; i < 4; i++) q[i] /= l;
        return new Key { Q = q, P = a.P == null ? null : Enumerable.Range(0, 3).Select(i => a.P[i] + (b.P[i] - a.P[i]) * k).ToArray() }; }
    List<Key> Of(string anim, string bone) { List<Key> K; return A[anim].TryGetValue(bone, out K) && K.Count > 0 ? K : null; }
    static void Put(byte[] b, int o, double v) { BitConverter.GetBytes((short)Math.Round(v)).CopyTo(b, o); }
    static double[] M33(double[] a, int ao, double[] b, int bo) { var r = new double[9]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) r[i * 3 + j] += a[ao + i * 3 + k] * b[bo + k * 3 + j]; return r; }
    // fills the empty places in the player's part: all his moves, and the same moves as directions for the people on the street
    public void Fill(byte[] part, string plan) { int keys = int.Parse(Lines(plan, "keys").First()[1]), steps = int.Parse(Lines(plan, "steps").First()[1]);
        foreach (var w in Lines(plan, "move")) { string nm = w[1], an = w[2]; int at = int.Parse(w[3]), n = int.Parse(w[4]); bool loop = w[5] == "1"; double from = D(w[6]), to = D(w[7]), L = A[an].Values.Where(K => K.Count > 0).Max(K => K[K.Count - 1].T);
            for (int i = 0; i < n; i++) { double t = loop ? L * i / n : to > 0 ? from + (to - from) * i / (n - 1) : L * i / Math.Max(1, n - 1); int o = keys + 134 * (at + i);
                for (int b = 0; b < 16; b++) { var K = Of(an, BONES[b]); var q = K != null ? At(K, t).Q : At(Of("idle_stance", BONES[b]), 0).Q; for (int j = 0; j < 4; j++) Put(part, o + 8 * b + 2 * j, (j < 3 ? -q[j] : q[j]) * 32767); }
                var W = Of(an, "Swaist") ?? Of("idle_stance", "Swaist").Take(1).ToList(); var p = At(W, t).P ?? new double[3];
                if (loop) { var first = W[0].P; var last = W[W.Count - 1].P; int ax = 0; for (int j = 1; j < 3; j++) if (Math.Abs(last[j] - first[j]) > Math.Abs(last[ax] - first[ax])) ax = j; if (nm != "idle" && nm != "fight") p[ax] -= first[ax] + (last[ax] - first[ax]) * t / L; }
                if (Array.IndexOf(new[] { "launch", "glide", "land", "getin_l", "getin_r", "out_l", "out_r" }, nm) >= 0) p[0] = p[1] = 0;
                for (int j = 0; j < 3; j++) Put(part, o + 128 + 2 * j, p[j] * 4096); } }
        double[] axes = Lines(plan, "axes").First().Skip(1).Select(D).ToArray(), rest = Lines(plan, "rest").First().Skip(1).Select(D).ToArray(); int[] up = Lines(plan, "up").First().Skip(1).Select(int.Parse).ToArray(), show = { 2, 3, 4, 5, 7, 8, 10, 11, 13, 14 }; double C0 = 0; int z = steps;
        foreach (var w in Lines(plan, "street")) { int m = int.Parse(w[1]), at = int.Parse(w[2]), n = int.Parse(w[3]); var F = new List<Tuple<double[][], double[]>>(); double low = 1e9;
            for (int f = 0; f < n; f++) { int o = keys + 134 * (at + f); var R = new double[16][]; var N = new double[16][]; var hp = new double[3]; for (int j = 0; j < 3; j++) hp[j] = BitConverter.ToInt16(part, o + 128 + 2 * j) / 4096.0;
                for (int b = 0; b < 16; b++) { var q = new double[4]; double l = 0; for (int j = 0; j < 4; j++) { q[j] = BitConverter.ToInt16(part, o + 8 * b + 2 * j) / 32767.0; l += q[j] * q[j]; } l = Math.Sqrt(l); double x = q[0] / l, y = q[1] / l, v = q[2] / l, u = q[3] / l;
                    var T = new[] { 1 - 2 * (y * y + v * v), 2 * (x * y + v * u), 2 * (x * v - y * u), 2 * (x * y - v * u), 1 - 2 * (x * x + v * v), 2 * (y * v + x * u), 2 * (x * v + y * u), 2 * (y * v - x * u), 1 - 2 * (x * x + y * y) }; R[b] = up[b] < 0 ? T : M33(T, 0, R[up[b]], 0); N[b] = M33(axes, 12 * b, M33(rest, 9 * b, R[b], 0), 0); }
                double lo = Math.Min(-.045 * N[2][8] - .42 * N[10][8] - .38 * N[11][8] - .07, -.045 * N[2][8] - .42 * N[13][8] - .38 * N[14][8] - .07); low = Math.Min(low, hp[2] + lo); F.Add(Tuple.Create(N, hp)); }
            double c = -low; if (m == 0) C0 = c; if (m > 2) c = C0 + 0.02;
            foreach (var q in F) { foreach (int b in show) for (int j = 0; j < 9; j++) part[z++] = (byte)(sbyte)Math.Max(-127, Math.Min(127, Math.Round(q.Item1[b][j] * 127))); for (int j = 0; j < 3; j++) { Put(part, z, (q.Item2[j] + (j == 2 ? c : 0)) * 4096); z += 2; } } } }
}
