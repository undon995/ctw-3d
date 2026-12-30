// Reads the game's own pictures of people and turns them into the two skins and all the poses. Same results as tools/*.py.
using System; using System.Collections.Generic; using System.Linq;
static class People {
    // ---- the game's pictures (4 bits per pixel) and animation table
    static byte[] F; static Dictionary<int, byte[]> TX = new Dictionary<int, byte[]>(); static Dictionary<int, int> TW = new Dictionary<int, int>(), TH = new Dictionary<int, int>();
    public static void Load(Dictionary<int, byte[]> sheets, byte[] frames) {
        F = frames; TX.Clear(); TW.Clear(); TH.Clear();
        foreach (var kv in sheets) { var d = kv.Value; int W = 1 << d[4], H = 1 << d[5], rb = W / 2, n = 16; var px = new byte[W * H];
            for (int by = 0; by < H; by += 8) for (int bx = 0; bx < rb; bx += 16) for (int y = 0; y < 8; y++) for (int x = 0; x < 16; x++) { byte b = d[n++]; int q = (by + y) * W + (bx + x) * 2; px[q] = (byte)(b & 15); px[q + 1] = (byte)(b >> 4); }
            TX[kv.Key] = px; TW[kv.Key] = W; TH[kv.Key] = H; }
    }
    static int U16(int o) { return F[o] | F[o + 1] << 8; }
    static int Off(int f) { return U16(f * 2 + 2) * 4; }
    static int Count(int f) { return F[Off(f)]; }
    struct Pt : IEquatable<Pt> { public int X, Y; public Pt(int x, int y) { X = x; Y = y; } public bool Equals(Pt o) { return X == o.X && Y == o.Y; } public override int GetHashCode() { return X * 4099 + Y; } public override bool Equals(object o) { return o is Pt && Equals((Pt)o); } }
    static Dictionary<Pt, int> One(int f, int fr, int l) {
        int h = Off(f), o = h + 8 + 8 * (fr * F[h + 7] + l), t = U16(o), a = F[o + 2], b = F[o + 3], x0 = (a & 127) * 2 - 32, y0 = (b & 127) * 2 - 32, u = F[o + 4] + ((a & 128) << 1), v = F[o + 5] + ((b & 128) << 1), w = F[o + 6], hh = F[o + 7];
        var g = new Dictionary<Pt, int>(); if (w == 0 || hh == 0) return g; var px = TX[t]; int W = TW[t], H = TH[t];
        for (int j = 0; j < hh; j++) for (int i = 0; i < w; i++) { int c = px[(v + j) % H * W + (u + i) % W]; if (c != 0) g[new Pt(x0 / 2 + i, y0 / 2 + j)] = c; }
        return g;
    }
    // ---- skins
    static Dictionary<Pt, int> Grid(int b, int fr) {
        var G = new Dictionary<Pt, int>();
        foreach (int f in new[] { b + 1, b }) { int k = Count(f); if (k == 0) continue; foreach (int l in new[] { 1, 0 }) foreach (var kv in One(f, Math.Min(fr, k - 1), l)) G[kv.Key] = kv.Value; }
        return G;
    }
    static int Get(Dictionary<Pt, int> g, int x, int y) { int c; return g.TryGetValue(new Pt(x, y), out c) ? c : 0; }
    static int[] R(int a, int b) { return a <= b ? Enumerable.Range(a, b - a + 1).ToArray() : Enumerable.Range(b, a - b + 1).Reverse().ToArray(); }
    static List<int[]> Art(int t, int fr, int[] rows, int c0, int c1) {
        var G = Grid(t, fr); int x0 = G.Keys.Min(p => p.X), y1 = G.Keys.Max(p => p.Y); var o = new List<int[]>();
        foreach (int r in rows) { var l = R(c0, c1).Select(c => Get(G, x0 + c, y1 - r)).ToArray(); int a = Array.FindIndex(l, c => c > 1); if (a < 0) continue; int z = Array.FindLastIndex(l, c => c > 1); l = l.Skip(a).Take(z - a + 1).ToArray();
            var m = new int[l.Length]; for (int n = 0; n < l.Length; n++) { if (l[n] > 1) { m[n] = l[n]; continue; } int best = -1; for (int q = 0; q < l.Length; q++) if (l[q] > 1 && (best < 0 || Math.Abs(q - n) < Math.Abs(best - n))) best = q; m[n] = l[best]; } o.Add(m); }
        return o;
    }
    static List<int[]> Turn(int t, int fr, int[] rows, int[] cols) {
        var G = Grid(t, fr); int x0 = G.Keys.Min(p => p.X), y1 = G.Keys.Max(p => p.Y); var o = new List<int[]>();
        foreach (int c in cols.Reverse()) { var l = rows.Select(r => Get(G, x0 + c, y1 - r)).ToArray(); int a = Array.FindIndex(l, q => q > 1); if (a < 0) continue; int z = Array.FindLastIndex(l, q => q > 1); o.Add(l.Skip(a).Take(z - a + 1).Select(q => q == 0 ? 1 : q).ToArray()); }
        return o;
    }
    static List<int[]> Fit(List<int[]> rows, int w, int h, bool mirror) {
        var o = new List<int[]>(); for (int j = 0; j < h; j++) { var r = rows[(int)((j + .5) * rows.Count / h)]; var s = new int[w]; for (int q = 0; q < w; q++) s[q] = r[(int)((q + .5) * r.Length / w)]; if (mirror) Array.Reverse(s); o.Add(s); } return o; }
    static void Paste(int[,] T, int x, int y, List<int[]> rows) { for (int j = 0; j < rows.Count; j++) for (int q = 0; q < rows[j].Length; q++) T[y + rows.Count - 1 - j, x + q] = rows[j][q]; }
    static List<int[]> Around(List<int[]> front, List<int[]> back, int w, int h) { var f = Fit(front, w / 2, h, true); var b = Fit(back, w / 2, h, true); int q = w / 4; return f.Select((a, n) => b[n].Skip(q).Concat(a).Concat(b[n].Take(q)).ToArray()).ToList(); }
    static List<int[]> Dbl(List<int[]> rows, int w, int h) { return Fit(rows, w / 2, h, false).Select(a => a.Concat(a.Reverse()).ToArray()).ToList(); }
    static List<int[]> Sleeve(List<int[]> rows) { var o = rows.Where(r => !r.Any(c => c != 3 && c != 4)).ToList(); return o.Count > 0 ? o : rows; }
    static List<int[]> Cloth(List<int[]> rows) { var o = rows.Where(r => r.Count(c => c == 10 || c == 11) * 2 < r.Length).ToList(); return o.Count > 0 ? o : rows; }
    static byte[] Skin(bool woman) {
        const int W = 64, H = 64; var T = new int[H, W]; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) T[y, x] = 1;
        List<int[]> front, back, face, hair, arm, fore, hand, leg, neck; int m = 276;
        if (woman) { front = Art(88, 99, R(25, 14), 6, 14); back = Art(90, 99, R(14, 22), 5, 10); face = Turn(26, 99, R(1, 4), R(21, 26)); hair = Art(90, 99, R(8, 13), 6, 10); arm = Art(26, 99, R(11, 16), 21, 26); fore = Art(26, 99, R(14, 17), 21, 26); hand = Art(26, 99, R(18, 20), 21, 26); leg = Art(88, 99, R(16, 3), 2, 8); neck = Art(88, 99, R(26, 27), 10, 14); }
        else { front = Art(m + 88, 99, R(26, 15), 7, 20); back = Art(m + 84, 0, R(8, 18), 4, 15); face = Turn(m + 26, 99, R(1, 5), R(23, 28)); hair = Art(m + 84, 0, R(2, 8), 7, 11); arm = Art(m + 26, 99, R(13, 16), 21, 28); fore = Art(m + 26, 99, R(14, 17), 21, 28); hand = Art(m + 26, 99, R(18, 20), 21, 28); leg = Art(m + 88, 99, R(12, 3), 1, 9); neck = Art(m + 88, 99, R(26, 27), 12, 15); }
        arm = Sleeve(arm); if (!woman) fore = Sleeve(fore);
        hand = hand.Where(r => r.Any(c => c > 11)).Select(r => { int k = r.Where(c => c > 11).Min(); return r.Select(c => c > 11 ? c : k).ToArray(); }).ToList(); front = Cloth(front); back = Cloth(back);
        Paste(T, 0, 0, Around(front, back, 32, 14)); Paste(T, 32, 0, Around(face, hair, 20, 9)); Paste(T, 52, 0, Dbl(neck, 8, 4)); Paste(T, 52, 4, Dbl(hand, 8, 4)); Paste(T, 0, 22, Dbl(arm, 8, 8)); Paste(T, 0, 16, Dbl(fore, 8, 6)); Paste(T, 8, 16, Dbl(leg, 12, 16));
        var o = new List<byte> { 4, 0, 0, 0, 6, 6, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0 };
        for (int by = 0; by < H; by += 8) for (int bx = 0; bx < W / 2; bx += 16) for (int y = 0; y < 8; y++) for (int x = 0; x < 16; x++) o.Add((byte)(T[by + y, (bx + x) * 2] | T[by + y, (bx + x) * 2 + 1] << 4));
        return o.ToArray();
    }
    public static byte[] Skins() { return Skin(true).Concat(Skin(false)).ToArray(); }
    // ---- poses: metres per picture pixel, limb lengths, hip to shoulder, hip to neck
    const double M = .062, ARM = .54, LEG = .86, HIP = .93, SH = .50, NECK = .55;
    static double Hy(double a, double b) { return Math.Sqrt(a * a + b * b); }
    static double Di(double[] a, double[] b) { return Hy(a[0] - b[0], a[1] - b[1]); }
    static double[] D(params double[] v) { return v; }
    static double[] Mix(double[] a, double[] b, double t) { return a.Select((p, i) => p + (b[i] - p) * t).ToArray(); }
    static bool Sk(int c) { return c >= 12 && c <= 14; }
    static double[] Cen(ICollection<Pt> c) { return D((double)c.Sum(p => p.X) / c.Count + .5, (double)c.Sum(p => p.Y) / c.Count + .5); }
    static List<List<Pt>> Comps(IEnumerable<Pt> pts) {
        var P = new HashSet<Pt>(pts); var o = new List<List<Pt>>();
        foreach (var s in pts) { if (!P.Remove(s)) continue; var q = new Stack<Pt>(); q.Push(s); var c = new List<Pt>(); while (q.Count > 0) { var a = q.Pop(); c.Add(a); for (int dx = -1; dx < 2; dx++) for (int dy = -1; dy < 2; dy++) { var n = new Pt(a.X + dx, a.Y + dy); if (P.Remove(n)) q.Push(n); } } o.Add(c); }
        return o.OrderByDescending(c => c.Count).ThenByDescending(c => c.Max(p => p.X)).ThenByDescending(c => { int m = c.Max(p => p.X); return c.Where(p => p.X == m).Max(p => p.Y); }).ToList();
    }
    class Leg { public double[] P, V1, F2; } class Up { public double[] Hc; public double Face; public List<double[]> Hands; public List<Pt> Dark; }
    class Pose { public List<double[]> L, U; public Pose(List<double[]> l, List<double[]> u) { L = l; U = u; } }
    static bool Anim(int V, int i, List<Leg> legs, List<Up> ups) {
        int U0 = 276 * V + i, L0 = 276 * V + (i < 220 ? i + 1 : 1), nu = Count(U0), nl = Count(L0); if (nu == 0 || nl == 0) return false;
        for (int fr = 0; fr < nl; fr++) { var a = One(L0, fr, 0); var b = One(L0, fr, 1); if (a.Count == 0) a = b; if (a.Count == 0) return false; var p = Cen(a.Keys);
            var far = a.Keys.Union(b.Keys).OrderByDescending(q => Math.Round(Hy(q.X + .5 - p[0], q.Y + .5 - p[1]), 6)).ThenBy(q => q.X).ThenBy(q => q.Y).ToList(); var f1 = far[0]; var v1 = D(f1.X + .5 - p[0], f1.Y + .5 - p[1]); double d1 = Hy(v1[0], v1[1]); double[] f2 = null;
            foreach (var q in far) { var v = D(q.X + .5 - p[0], q.Y + .5 - p[1]); double d = Hy(v[0], v[1]); if (d < 4.5) break; if ((v[0] * v1[0] + v[1] * v1[1]) / (d * d1) < .3 || Hy(q.X - f1.X, q.Y - f1.Y) > 7.5) { f2 = v; break; } }
            legs.Add(new Leg { P = p, V1 = v1, F2 = f2 }); }
        for (int fr = 0; fr < nu; fr++) { var h = One(U0, fr, 0); var b = One(U0, fr, 1); if (h.Count == 0) return false;
            var core = b.Where(kv => { if (kv.Value > 2) return false; for (int dx = -1; dx < 2; dx++) for (int dy = -1; dy < 2; dy++) if (Get(b, kv.Key.X + dx, kv.Key.Y + dy) > 2 || Get(h, kv.Key.X + dx, kv.Key.Y + dy) > 2) return false; return true; }).Select(kv => kv.Key).ToList();
            ups.Add(new Up { Hc = Cen(h.Keys), Face = (double)h.Values.Count(Sk) / h.Count, Hands = Comps(b.Where(kv => Sk(kv.Value)).Select(kv => kv.Key).ToList()).Where(c => c.Count >= 2).Take(2).Select(c => Cen(c)).ToList(), Dark = Comps(core).Where(c => c.Count >= 3).SelectMany(c => c).ToList() }); }
        return true;
    }
    static Pose Build(int V, int i) {
        var legs = new List<Leg>(); var ups = new List<Up>(); if (!Anim(V, i, legs, ups)) return null; int nl = legs.Count, nu = ups.Count; var LO = new List<double[]>(); var UO = new List<double[]>(); bool gait = i == 2 || i == 4;
        for (int fr = 0; fr < nl; fr++) { var p = legs[fr].P; var hc = ups[Math.Min(nu - 1, fr * nu / nl)].Hc; var sp = D(hc[0] - p[0], hc[1] - p[1]); bool lying = Hy(sp[0], sp[1]) * M / (NECK + .14) > .62; var feet = new double[2][];
            for (int q = 0; q < 2; q++) { var v = q == 0 ? legs[fr].V1 : legs[fr].F2; if (v == null) continue; double d = Hy(v[0], v[1]), e = Math.Max(0, d - (lying ? 1.5 : 4.2)) * M * (lying ? 1 : .75); feet[q] = D(v[0] / d * e * (lying ? 1 : .35), v[1] / d * e); }
            double r = feet.Where(f => f != null).Max(f => Hy(f[0], f[1])); r = Math.Min(r, LEG * .99); double hz = lying ? .13 : Math.Max(.35, Math.Sqrt(Math.Max(0, LEG * LEG - Math.Min(r, .72) * Math.Min(r, .72))) + (HIP - LEG)); if (gait) hz = HIP - (i == 2 ? .045 : .07);
            var rt = lying ? D(sp[1], -sp[0]) : D(-1, 0); double n = Hy(rt[0], rt[1]); rt = D(rt[0] / n, rt[1] / n); if (feet[1] == null) feet[1] = lying ? feet[0] : D(0, 0);
            double s0 = feet[0][0] * rt[0] + feet[0][1] * rt[1], s1 = feet[1][0] * rt[0] + feet[1][1] * rt[1]; var Rr = s0 >= s1 ? feet[0] : feet[1]; var Ll = s0 >= s1 ? feet[1] : feet[0];
            LO.Add(D(p[0] * M, p[1] * M, hz, p[0] * M + rt[0] * .09 + Rr[0], p[1] * M + rt[1] * .09 + Rr[1], .07, p[0] * M - rt[0] * .09 + Ll[0], p[1] * M - rt[1] * .09 + Ll[1], .07)); }
        for (int fr = 0; fr < nu; fr++) { var u = ups[fr]; int lf = Math.Min(nl - 1, fr * nl / nu); var p = legs[lf].P; double hz = LO[lf][2]; var sp = D(u.Hc[0] - p[0], u.Hc[1] - p[1]); double Dd = Hy(sp[0], sp[1]) * M; bool lying = Dd / (NECK + .14) > .62, up = lying && u.Face > .22;
            double k = Math.Min(Dd / (NECK + .14), .98); var s2 = Dd > 1e-6 ? D(sp[0] * M / Dd, sp[1] * M / Dd) : D(0, 1); double sz = lying ? .12 : Math.Sqrt(1 - k * k); if (i >= 220 && !lying) { k = Math.Min(.10, k * .35); sz = Math.Sqrt(1 - k * k); }
            var spine = D(s2[0] * k, s2[1] * k, sz); var rt = lying ? (up ? D(sp[1], -sp[0]) : D(-sp[1], sp[0])) : D(-1, 0); double n = Hy(rt[0], rt[1]); rt = D(rt[0] / n, rt[1] / n);
            var S = new[] { 1, -1 }.Select(q => D(p[0] * M + spine[0] * SH + q * rt[0] * .2, p[1] * M + spine[1] * SH + q * rt[1] * .2, hz + spine[2] * SH)).ToArray(); var H = new double[2][]; var pts = u.Hands.Select(h => D(h[0] * M, h[1] * M)).ToArray();
            if (pts.Length == 2) { bool same = Di(pts[0], S[0]) + Di(pts[1], S[1]) <= Di(pts[1], S[0]) + Di(pts[0], S[1]); H[0] = same ? pts[0] : pts[1]; H[1] = same ? pts[1] : pts[0]; } else if (pts.Length == 1) H[Di(pts[0], S[0]) <= Di(pts[0], S[1]) ? 0 : 1] = pts[0];
            var o = new List<double> { p[0] * M, p[1] * M, hz, spine[0], spine[1], spine[2] };
            for (int q = 0; q < 2; q++) { if (H[q] == null) { o.AddRange(D(S[q][0] + rt[0] * (1 - 2 * q) * .05, S[q][1] + rt[1] * (1 - 2 * q) * .05 + (lying ? 0 : .02), Math.Max(.06, S[q][2] - ARM * .97))); continue; }
                double dx = H[q][0] - S[q][0], dy = H[q][1] - S[q][1], d = Hy(dx, dy), L = ARM * (i == 4 ? .80 : .97), e = Math.Min(d * (i == 4 ? .62 : i == 2 ? .75 : 1), L * .99), z = S[q][2] - Math.Sqrt(L * L - e * e), g = d > 1e-6 ? e / d : 0;
                if (i >= 220 && !lying) { e = Math.Min(d, .50); g = d > 1e-6 ? e / d : 0; z = S[q][2] - .10 - .32 * Math.Max(0, 1 - e / .42); } o.AddRange(D(S[q][0] + dx * g, S[q][1] + dy * g, Math.Max(.07, z))); }
            double td = -1, tq = 0, tx = 0, ty = 0; bool tip = false;
            for (int q = 0; q < 2; q++) if (H[q] != null) { var hp = D(H[q][0] / M, H[q][1] / M); var ch = D(p[0] + spine[0] * SH / M, p[1] + spine[1] * SH / M);
                foreach (var a0 in u.Dark.OrderBy(w => w.X).ThenBy(w => w.Y)) { var a = D(a0.X + .5, a0.Y + .5); double d = Di(a, hp); if ((i >= 220 ? 1.9 : 3.4) < d && d < 13 && Di(a, ch) > Di(hp, ch) + (i >= 220 ? 1 : 1.5) && (!tip || d > td + 1e-6)) { tip = true; td = d; tq = q; tx = (a[0] - hp[0]) * M; ty = (a[1] - hp[1]) * M; } } }
            o.AddRange(tip ? D(tx, ty, tq) : D(0, 0, 0)); o.Add(up ? 2 : lying ? 1 : 0); UO.Add(o.ToArray()); }
        if (gait) { double c = 0, s = 0; for (int j = 0; j < nu; j++) { double v = UO[j][7] - UO[j][10]; c += v * Math.Cos(2 * Math.PI * j / nu); s += v * Math.Sin(2 * Math.PI * j / nu); } double ph = Math.Atan2(s, c), st = i == 2 ? .26 : .36, lift = i == 2 ? .10 : .24, duty = i == 2 ? .60 : .38;
            for (int j = 0; j < nl; j++) { var o = LO[j]; double t = 2 * Math.PI * j / nl - ph, bob = (i == 2 ? .018 : .04) * Math.Cos(2 * t); o[0] = 0; o[1] = 0; o[2] += -bob;
                for (int w = 0; w < 2; w++) { int q = w == 0 ? 3 : 6, sg = w == 0 ? 1 : -1; double f = t / (2 * Math.PI) + (sg > 0 ? .5 : 0), y, z; f -= Math.Floor(f);
                    if (f < duty) { y = st * (1 - 2 * f / duty); z = .05 * Math.Max(0, f / duty - .75) * 4; } else { double g = (f - duty) / (1 - duty); y = -st * Math.Cos(Math.PI * g); z = .05 * (1 - g) + lift * Math.Sin(Math.PI * Math.Pow(g, .75)); }
                    o[q] = -sg * .085; o[q + 1] = y; o[q + 2] = .07 + z; } }
            for (int j = 0; j < nu; j++) { var u = UO[j]; u[0] = u[1] = 0; u[2] = LO[Math.Min(nl - 1, j * nl / nu)][2]; u[3] = 0; u[4] = i == 2 ? .05 : .17; u[5] = .99; double t = 2 * Math.PI * j / nu - ph, n = Hy(u[4], u[5]), sy = u[4] / n * .455, sz = u[2] + u[5] / n * .455;
                for (int w = 0; w < 2; w++) { int q = w == 0 ? 6 : 9, sg = w == 0 ? 1 : -1; double cc = sg * Math.Cos(t), a, e; if (i == 2) { a = .40 * cc + .06; e = a + .22 + .12 * Math.Max(0, cc); } else { a = .70 * cc - .22; e = a + 1.45; }
                    u[q] = -sg * (i == 2 ? .235 : .20); u[q + 1] = sy + .285 * Math.Sin(a) + .275 * Math.Sin(e); u[q + 2] = sz - .285 * Math.Cos(a) - .275 * Math.Cos(e); } } }
        if (i == 0) { LO = new List<double[]> { D(0, 0, HIP - .01, -.115, .03, .07, .11, -.03, .07) }; UO = new List<double[]> { D(0, 0, HIP - .01, 0, .02, .999, -.235, .05, HIP - .095, .235, .05, HIP - .095, 0, 0, 0, 0) }; }
        return new Pose(LO, UO);
    }
    static Pose Water(int V, int i) {
        const double HZ = -.30; var LO = new List<double[]>(); var UO = new List<double[]>(); int nu = Count(276 * V + i), nl = Math.Max(1, Count(276 * V + i + 1)); var keep = new double[2][];
        for (int fr = 0; fr < nu; fr++) { var h = One(276 * V + i, fr, 0); var b = One(276 * V + i, fr, 1); var hc = h.Count > 0 ? Cen(h.Keys) : D(0, 0); var o = new List<double> { 0, 0, HZ, 0, .13, .99 }; var pts = Comps(b.Where(kv => Sk(kv.Value)).Select(kv => kv.Key).ToList()).Where(c => c.Count >= 2).Take(2).Select(c => Cen(c)).ToList();
            for (int q = 0; q < 2; q++) { int sg = q == 0 ? -1 : 1; var m = pts.FirstOrDefault(p => (p[0] - hc[0]) * sg > 1); var S = D(sg * .2, .06, HZ + .455); if (m != null) keep[q] = D((m[0] - hc[0]) * M, (m[1] - hc[1]) * M); var t = keep[q] ?? D(sg * .55, .12); double dx = t[0] - S[0], dy = t[1] - S[1], d = Hy(dx, dy); if (d == 0) d = 1; double e = Math.Min(d, ARM * .9); o.AddRange(D(S[0] + dx / d * e, S[1] + dy / d * e, S[2] - (m != null ? .05 : .16))); }
            o.AddRange(D(0, 0, 0, 0)); UO.Add(o.ToArray()); }
        for (int fr = 0; fr < nl; fr++) { double t = 2 * Math.PI * fr / nl; LO.Add(D(0, 0, HZ, -.13, .20 * Math.Sin(t) - .05, HZ - .70, .13, -.20 * Math.Sin(t) - .05, HZ - .70)); }
        return new Pose(LO, UO);
    }
    static List<double[]> Fists(int i, int n) { // fighting: right fist at the cheek, left one in front
        double HZ = HIP - .07; var UO = new List<double[]>(); double[] R = D(-.10, .21, .55), L = D(.09, .37, .49), RP = D(-.03, .72, .50), LP = D(.03, .72, .50), no = new double[Math.Max(n, 7)], jab = i == 233 ? D(.6, .9, 1, 1, .7, .35, 0) : no, cross = i == 243 ? D(0, .45, 1, 1, .9, .5, .1) : no;
        for (int f = 0; f < n; f++) { double b = i == 104 ? .012 * Math.Sin(2 * Math.PI * f / Math.Max(1, n - 1)) : 0, s = .15 + .14 * Math.Max(jab[f], cross[f]); var r = Mix(R, RP, cross[f]); var l = Mix(L, LP, jab[f]); UO.Add(D(0, 0, HZ + b, 0, s, Math.Sqrt(1 - s * s), r[0], r[1], HZ + r[2] + b, l[0], l[1], HZ + l[2] + b, 0, 0, 0, 0)); }
        return UO;
    }
    static List<double[]> Stance(int n) { return Enumerable.Range(0, n).Select(f => D(0, 0, HIP - .07 + .012 * Math.Sin(2 * Math.PI * f / Math.Max(1, n - 1)), -.15, -.20, .07, .12, .22, .07)).ToList(); }
    static List<double[]> Leap(int i, int n, bool legs) { // the dodge button as a jump: up, land, run on
        var o = new List<double[]>(); var B = Build(1, 4) ?? Build(0, 4);
        for (int f = 0; f < n; f++) { double up = i == 60 ? D(0, .72, 1)[Math.Min(f, 2)] : f < 3 ? D(.78, .30, 0)[f] : 0, hz = (i == 58 && f >= 2 ? .72 : .84) + .52 * up, k = Math.Pow(up, .5); var L = D(0, 0, hz, -.09, -.12 - .20 * up, .07 + .60 * up, .09, .12 + .20 * up, .07 + .76 * up); var U = D(0, 0, hz, 0, .14 + .10 * k, 0, -.26 - .10 * k, .10 + .12 * k, hz + .10 + .38 * k, .26 + .10 * k, .10 + .22 * k, hz + .10 + .38 * k);
            if (i == 58 && f > 2) { double q = Math.Min(1, (f - 2) / 2.0), t = (double)(f - 2) / Math.Max(1, n - 3); q = q * q * (3 - 2 * q); L = Mix(L, B.L[(int)(t * 1.1 * B.L.Count) % B.L.Count], q); U = Mix(U, B.U[(int)(t * 1.1 * B.U.Count) % B.U.Count], q); }
            U[5] = Math.Sqrt(1 - Math.Min(.9, U[3] * U[3] + U[4] * U[4])); o.Add(legs ? L : U.Concat(D(0, 0, 0, 0)).ToArray()); }
        return o;
    }
    static Pose Car(int i) { // getting in and out, made by hand: hip; spine; right and left hand from the hip; right and left foot from the ground
        var seat = D(0, -.10, .50, 0, -.10, -.14, .40, .34, .14, .40, .34, -.11, .55, .20, .11, .58, .20);
        var F = i == 6 ? new[] { D(0, 0, .90, -.06, .06, -.42, .30, .10, .25, .05, -.08, -.10, -.05, .07, .11, .10, .07), D(-.02, .02, .88, -.16, .12, -.52, .20, .06, .26, .04, -.07, -.12, -.04, .07, .11, .14, .07), D(.03, -.03, .88, -.08, .10, -.46, .12, .08, .26, .06, -.07, -.12, -.04, .07, .14, -.12, .07), D(.06, -.04, .89, -.02, .06, -.30, .20, .12, .26, .08, -.06, -.08, -.10, .07, .20, -.08, .07), D(.03, 0, .90, 0, .05, -.22, .32, .18, .25, .10, -.04, -.10, .06, .07, .13, -.06, .07) }
            : i == 12 ? new[] { D(-.02, 0, .88, -.08, .12, -.25, .34, .24, .26, .25, .10, -.14, .14, .10, .12, -.06, .07), D(-.26, 0, .74, -.24, .28, -.24, .40, .28, .30, .30, .22, -.52, .34, .26, .02, .02, .07), D(-.66, -.05, .53, -.06, .10, -.14, .40, .34, .26, .36, .30, -.76, .50, .20, -.46, .34, .22), D(-.75, -.08, .50, 0, -.05, -.14, .40, .34, .14, .40, .34, -.86, .55, .20, -.64, .56, .20), seat }
            : new[] { seat, D(0, -.08, .54, .06, .06, -.14, .38, .32, .26, .36, .28, -.11, .52, .20, .26, .30, .18), D(0, -.02, .64, .14, .26, -.16, .34, .26, .34, .30, .22, -.12, .40, .18, .24, .10, .07), D(.02, 0, .78, .12, .26, -.20, .30, .18, .34, .26, .18, -.14, .20, .16, .20, .10, .07), D(.03, 0, .88, .04, .12, -.24, .22, .04, .30, .18, .06, -.08, .02, .07, .16, .10, .07), D(.03, 0, .90, -.04, .05, -.34, .24, .16, .26, .06, -.05, -.09, -.04, .07, .14, .08, .07), D(.02, .02, .89, -.12, .14, -.50, .26, .14, .26, .02, -.06, -.10, .10, .07, .12, -.10, .07), D(0, 0, .90, -.03, .05, -.27, .10, -.04, .25, .04, -.08, -.10, .03, .07, .11, -.02, .07) };
        if (i == 14) { var sh = D(-.40, -.62, -.78, -.62, -.25); for (int q = 0; q < 5; q++) F[q] = F[q].Select((v, k) => v + (k == 0 || k == 11 || k == 14 ? sh[q] : 0)).ToArray(); }
        return new Pose(F.Select(a => a.Take(3).Concat(a.Skip(11).Take(6)).ToArray()).ToList(), F.Select(a => D(a[0], a[1], a[2], a[3], a[4], Math.Sqrt(1 - a[3] * a[3] - a[4] * a[4]), a[5] + a[0], a[6] + a[1], a[7] + a[2], a[8] + a[0], a[9] + a[1], a[10] + a[2], 0, 0, 0, 0)).ToList());
    }
    static Pose Ride(int i, int n, int legs) { // on a motorcycle: hips on the seat, hands on the bars, feet on the pegs
        double lean = i == 164 || i == 166 ? .46 : i == 90 ? .45 : .58; var L = D(0, -.76, .63, -.22, -.72, .02, .22, -.72, .02); var U = D(0, -.76, .63, 0, lean, Math.Sqrt(1 - lean * lean), -.45, .13, 1.08, .45, .13, 1.08, 0, 0, 0, 0);
        if (i != 90) return new Pose(Enumerable.Repeat(L, Math.Max(1, legs)).ToList(), Enumerable.Repeat(U, n).ToList());
        var l0 = D(-.45, -.67, .55, -.55, -.70, -.25, -.05, -.70, .30); var u0 = D(-.45, -.67, .55, .10, .40, .91, -.45, .13, 1.08, .40, .13, 1.08, 0, 0, 0, 0);
        Func<int, double> s = f => { double t = (double)f / Math.Max(1, n - 1); return t * t * (3 - 2 * t); };
        return new Pose(Enumerable.Range(0, n).Select(f => Mix(l0, L, s(f))).ToList(), Enumerable.Range(0, n).Select(f => Mix(u0, U, s(f))).ToList());
    }
    static byte B8(double v) { return (byte)((int)Math.Max(-127, Math.Min(127, Math.Round(v * 64))) & 255); }
    public static void Poses(out byte[] index, out byte[] data) {
        var d = new List<byte>(); var at = Enumerable.Repeat(0xFFFF, 276).ToArray(); var cnt = new int[276];
        Action<int, int, List<byte>> keep = (k, n, b) => { // the same poses are stored only once
            int o = -1; for (int q = 0; q + b.Count <= d.Count && o < 0; q++) { int e = 0; while (e < b.Count && d[q + e] == b[e]) e++; if (e == b.Count) o = q; }
            if (o < 0) { o = d.Count; d.AddRange(b); } at[k] = o; cnt[k] = n; };
        Action<int, List<double[]>> legsOut = (k, L) => keep(k, L.Count, L.SelectMany(o => o.Select(B8)).ToList());
        Action<int, List<double[]>> upsOut = (k, U) => { var b = new List<byte>(); foreach (var u in U) { for (int q = 0; q < 14; q++) b.Add(q >= 3 && q < 6 ? (byte)((int)Math.Round(u[q] * 127) & 255) : B8(u[q])); b.Add((byte)((int)u[14] | (int)u[15] << 1)); } keep(k, U.Count, b); };
        for (int i = 0; i < 275; i += i < 220 ? 2 : 1) { Pose r = null; foreach (int V in new[] { 1, 0 }) if (r == null && Count(276 * V + i) != 0) r = i == 144 || i == 152 || i == 218 ? Water(V, i) : Build(V, i); if (r == null) continue;
            if (i == 6 || i == 8 || i == 12 || i == 14) r = Car(i == 8 ? 6 : i); if (i == 58 || i == 60) r = new Pose(Leap(i, r.L.Count, true), Leap(i, r.U.Count, false)); if (i == 90 || i == 92 || i == 164 || i == 166 || i == 212) r = Ride(i, r.U.Count, Count(i + 1)); if (i == 104 || i == 233 || i == 243) r = new Pose(Stance(r.L.Count), Fists(i, r.U.Count)); if (i < 220) legsOut(i + 1, r.L); upsOut(i, r.U); }
        int z = 276 + 275; if (Count(z) != 0) { var o = new List<double[]>(); for (int fr = 0; fr < Count(z); fr++) { var a = One(z, fr, 0); var b = One(z, fr, 1); var p = Cen((a.Count > 0 ? a : b).Keys); var q = b.Keys.Where(c => Hy(c.X + .5 - p[0], c.Y + .5 - p[1]) > 4).ToList(); var f = new double[2];
                for (int s = 0; s < 2; s++) { var c = q.Where(e => e.X + .5 < p[0] == (s == 0)).Select(e => D(e.X, e.Y)).ToList(); if (c.Count == 0) c.Add(D(p[0] + (s == 0 ? -2 : 2), p[1])); f[s] = Math.Max(-.28, Math.Min(.28, (c.OrderByDescending(e => Math.Round(Di(e, p), 6)).ThenBy(e => e[0]).ThenBy(e => e[1]).First()[1] - p[1]) * M * .7)); } o.Add(D(0, 0, HIP - .03, -.13, f[0], .07, .13, f[1], .07)); } legsOut(275, o); }
        var ix = new List<byte>(); for (int k = 0; k < 276; k++) { ix.AddRange(BitConverter.GetBytes((ushort)at[k])); ix.AddRange(BitConverter.GetBytes((ushort)cnt[k])); } index = ix.ToArray(); data = d.ToArray();
    }
}
