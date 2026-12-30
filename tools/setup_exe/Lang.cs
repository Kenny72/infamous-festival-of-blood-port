// The language of Setup's and the launcher's own window: the same as the F2 menu's (settings.ini PS3_MENU_LANG), from
// the same files, assets/lang/<code>.txt (their README.md says how they work). build.cmd puts the files in Setup.exe,
// so the language can be chosen before anything is downloaded; a file in the port's folder adds to them, so a
// correction shows without building Setup again. The lookup is engine/libs/video/vk_overlay_lang.cpp's.
//
// The code keeps every text in English and translates it where it is shown (T). The log stays in English.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace Inf2Setup
{
    // a control that shows a text of ours: told when the language changes
    interface ITranslated { void LangChanged(); }

    static class Lang
    {
        public const string Key = "PS3_MENU_LANG";
        public static readonly string[] Codes = { "en", "fr", "de", "it", "es-es", "es-419", "pt-pt", "pt-br", "nl", "pl", "ru", "ko", "ja", "zh-s" };
        public static readonly string[] Native = { "English", "Fran\u00e7ais", "Deutsch", "Italiano", "Espa\u00f1ol (Espa\u00f1a)",
            "Espa\u00f1ol (Latinoam\u00e9rica)", "Portugu\u00eas (Portugal)", "Portugu\u00eas (Brasil)", "Nederlands", "Polski",
            "\u0420\u0443\u0441\u0441\u043a\u0438\u0439", "\ud55c\uad6d\uc5b4", "\u65e5\u672c\u8a9e", "\u7b80\u4f53\u4e2d\u6587" };

        public static int Cur;               // which of Codes
        public static bool Picked;           // chosen by hand in this window: Setup writes it to settings.ini
        static bool isChecked;               // the file says a person went over it
        static string folder;                // the port's folder, for its assets\lang

        sealed class Tpl { public string[] Lit; public int[] Arg; public string Out; public int Weight; }
        static readonly Dictionary<string, string> exact = new Dictionary<string, string>(StringComparer.Ordinal);
        static readonly Dictionary<string, string> cache = new Dictionary<string, string>(StringComparer.Ordinal);
        static readonly List<Tpl> tpls = new List<Tpl>();

        public static string Code { get { return Codes[Cur]; } }
        public static bool Cjk { get { return Code == "ko" || Code == "ja" || Code == "zh-s"; } }

        public static int Find(string code)
        {
            for (int i = 0; i < Codes.Length; i++) if (string.Equals(Codes[i], code, StringComparison.OrdinalIgnoreCase)) return i;
            return -1;
        }

        // Windows' own language when it is one of these, else English
        static int OfWindows()
        {
            try
            {
                string n = CultureInfo.CurrentUICulture.Name.ToLowerInvariant();
                if (n.StartsWith("fr")) return Find("fr");
                foreach (string c in new string[] { "de", "it", "nl", "pl" }) if (n.StartsWith(c + "-") || n == c) return Find(c);
                if (n.StartsWith("es")) return Find(n == "es-es" || n == "es-es_tradnl" ? "es-es" : "es-419");
                if (n.StartsWith("pt")) return Find(n == "pt-br" || n == "pt" ? "pt-br" : "pt-pt");
                if (n.StartsWith("ru")) return Find("ru");
                if (n.StartsWith("ko")) return Find("ko");
                if (n.StartsWith("ja")) return Find("ja");
                if (n == "zh-cn" || n == "zh-sg" || n.StartsWith("zh-hans")) return Find("zh-s");
            }
            catch (Exception) { }
            return 0;
        }

        // At start: --lang, else the one saved in this folder's settings, else Windows' own.
        public static void Start(string told, string root)
        {
            folder = root;
            int i = Picked ? Cur : told != null ? Find(told) : -1;
            if (i < 0 && root != null) i = Find(new SettingsIni(root).Get(Key));
            if (i < 0) i = OfWindows();
            Select(i);
        }

        public static void Select(int i)
        {
            if (i < 0 || i >= Codes.Length) i = 0;
            exact.Clear(); cache.Clear(); tpls.Clear(); isChecked = false;
            Cur = i;
            if (i == 0) return;
            string n = Codes[i] + ".txt";
            try { using (Stream s = typeof(Lang).Assembly.GetManifestResourceStream("lang." + n)) if (s != null) Read(s); } catch (Exception) { }
            try
            {
                string f = folder == null ? null : Path.Combine(folder, "assets\\lang\\" + n);
                if (f != null && File.Exists(f)) using (Stream s = File.OpenRead(f)) Read(s);
            }
            catch (Exception) { }
            if (exact.Count == 0) Cur = 0;
        }

        // "= English" lines, each followed by its translation; "# ..." comments; "checked: yes"
        static void Read(Stream s)
        {
            isChecked = false;
            string en = null, l;
            using (StreamReader r = new StreamReader(s, new UTF8Encoding(false)))
                while ((l = r.ReadLine()) != null)
                {
                    l = l.Trim(' ', '\t', '\r');
                    if (l.Length == 0) { en = null; continue; }
                    if (l[0] == '#') continue;
                    if (l[0] == '=') { en = l.Substring(1).Trim(' ', '\t').Replace("\\n", "\n"); continue; }
                    if (!string.IsNullOrEmpty(en)) { AddLine(en, l.Replace("\\n", "\n")); en = null; continue; }
                    if (l.StartsWith("checked:", StringComparison.Ordinal)) isChecked = l.Substring(8).Trim() == "yes";
                }
        }

        static int PlaceAt(string s, int i, out int len)
        {
            len = 0;
            if (s[i] != '{') return -1;
            int k = i + 1, n = 0;
            while (k < s.Length && s[k] >= '0' && s[k] <= '9' && k < i + 3) n = n * 10 + (s[k++] - '0');
            if (k == i + 1 || k >= s.Length || s[k] != '}') return -1;
            len = k + 1 - i;
            return n;
        }

        static void AddLine(string en, string tr)
        {
            List<string> lit = new List<string>();
            List<int> arg = new List<int>();
            StringBuilder piece = new StringBuilder();
            int weight = 0, len;
            for (int i = 0; i < en.Length; )
            {
                int n = PlaceAt(en, i, out len);
                if (n < 0) { piece.Append(en[i++]); weight++; continue; }
                lit.Add(piece.ToString()); piece.Length = 0;
                arg.Add(n);
                i += len;
            }
            if (arg.Count == 0) { exact[en] = tr; return; }
            lit.Add(piece.ToString());
            string[] ls = lit.ToArray();
            tpls.RemoveAll(delegate(Tpl t) { return t.Weight == weight && string.Join("{}", t.Lit) == string.Join("{}", ls); });   // (the folder's file over ours)
            Tpl nt = new Tpl();
            nt.Lit = ls; nt.Arg = arg.ToArray(); nt.Out = tr; nt.Weight = weight;
            tpls.Add(nt);
        }

        static bool Fits(Tpl t, string s, List<string> got)
        {
            int n = t.Arg.Length;
            if (s.Length < t.Weight + n || !s.StartsWith(t.Lit[0], StringComparison.Ordinal) || !s.EndsWith(t.Lit[n], StringComparison.Ordinal)) return false;
            int at = t.Lit[0].Length;
            got.Clear();
            for (int k = 0; k < n; k++)
            {
                int e = k + 1 == n ? s.Length - t.Lit[n].Length : at + 1 <= s.Length ? s.IndexOf(t.Lit[k + 1], at + 1, StringComparison.Ordinal) : -1;
                if (e <= at) return false;
                string a = s.Substring(at, e - at);
                if (a.Contains(" \u00b7 ")) return false;   // two parts of a line, not one text
                got.Add(a);
                at = e + t.Lit[k + 1].Length;
            }
            return true;
        }

        // as Exact: also begun with a capital, or with a full stop, that the file's line does not have
        static bool ByPlace(string s, out string o, int depth)
        {
            if (Placed(s, out o, depth)) return true;
            if (s.Length < 3) return false;
            bool cap = char.IsUpper(s[0]) && !char.IsUpper(s[1]), dot = s[s.Length - 1] == '.' && s[s.Length - 2] != '.';
            string low = char.ToLowerInvariant(s[0]) + s.Substring(1);
            if (cap && Placed(low, out o, depth)) { o = char.ToUpper(o[0]) + o.Substring(1); return true; }
            if (!dot) return false;
            string stop = Code == "ja" || Code == "zh-s" ? "\u3002" : ".";
            if (Placed(s.Substring(0, s.Length - 1), out o, depth)) { o += stop; return true; }
            if (cap && Placed(low.Substring(0, low.Length - 1), out o, depth)) { o = char.ToUpper(o[0]) + o.Substring(1) + stop; return true; }
            return false;
        }

        static bool Placed(string s, out string o, int depth)
        {
            o = null;
            Tpl best = null;
            List<string> got = null, g = new List<string>();
            foreach (Tpl t in tpls)
                if ((best == null || t.Weight > best.Weight) && Fits(t, s, g)) { best = t; got = new List<string>(g); }
            if (best == null) return false;
            StringBuilder b = new StringBuilder();
            int len;
            for (int i = 0; i < best.Out.Length; )
            {
                int n = PlaceAt(best.Out, i, out len);
                if (n < 0) { b.Append(best.Out[i++]); continue; }
                int k = Array.IndexOf(best.Arg, n);
                string a;
                if (k >= 0) b.Append(Look(got[k], out a, depth + 1) ? a : got[k]);
                i += len;
            }
            o = b.ToString();
            return true;
        }

        // the text itself, also with or without its full stop, or with a small letter where a sentence was begun with it
        static bool Exact(string s, out string o)
        {
            if (exact.TryGetValue(s, out o)) return true;
            string stop = Code == "ja" || Code == "zh-s" ? "\u3002" : ".";
            if (s.Length < 3) return false;
            if (s[s.Length - 1] == '.' && s[s.Length - 2] != '.' && exact.TryGetValue(s.Substring(0, s.Length - 1), out o)) { o += stop; return true; }
            if (exact.TryGetValue(s + ".", out o)) { if (o.EndsWith(stop, StringComparison.Ordinal)) o = o.Substring(0, o.Length - 1); return true; }
            if (char.IsUpper(s[0]) && !char.IsUpper(s[1]))
            {
                string low = char.ToLowerInvariant(s[0]) + s.Substring(1);
                bool dot = !exact.TryGetValue(low, out o) && low[low.Length - 1] == '.' && exact.TryGetValue(low.Substring(0, low.Length - 1), out o);
                if (o != null) { o = char.ToUpper(o[0]) + o.Substring(1) + (dot ? stop : ""); return true; }
            }
            return false;
        }

        static bool WideEnd(string s) { return s.Length > 0 && "\u3002\uff01\uff1f\uff1a\uff09".IndexOf(s[s.Length - 1]) >= 0; }

        // The whole text; one with places; else its sentences (or its parts between "·"), each by itself.
        static bool Look(string s, out string o, int depth)
        {
            o = null;
            if (string.IsNullOrEmpty(s) || depth > 8) return false;
            if (Exact(s, out o)) return true;
            string a, b;
            if (s[0] == ' ' || s[s.Length - 1] == ' ')
            {
                string mid = s.Trim(' ');
                if (mid.Length == 0 || !Look(mid, out a, depth + 1)) return false;
                int lead = s.Length - s.TrimStart(' ').Length;
                o = s.Substring(0, lead) + a + s.Substring(lead + mid.Length);
                return true;
            }
            string head;
            bool whole = ByPlace(s, out head, depth);
            if (whole && s.IndexOf(". ", StringComparison.Ordinal) < 0) { o = head; return true; }
            // the longest beginning that is known, then the rest
            for (int i = s.Length - 1; i >= 1; i--)
            {
                if (!(s[i] == ' ' && ".!?:".IndexOf(s[i - 1]) >= 0) && s[i] != '\n') continue;
                if (i + 1 >= s.Length) continue;
                string first = s.Substring(0, i), rest = s.Substring(i + 1);
                if (!Exact(first, out a) && (whole || !ByPlace(first, out a, depth))) continue;
                bool known = Look(rest, out b, depth + 1);
                if (whole && !known) continue;
                if (!known) b = rest;
                o = a + (s[i] == '\n' ? "\n" : WideEnd(a) && known ? "" : " ") + b;
                return true;
            }
            if (whole) { o = head; return true; }
            int d = s.IndexOf(" \u00b7 ", StringComparison.Ordinal);
            if (d >= 0)
            {
                string l = s.Substring(0, d), r = s.Substring(d + 3);
                bool ka = Look(l, out a, depth + 1), kb = Look(r, out b, depth + 1);
                if (!ka && !kb) return false;
                o = (ka ? a : l) + " \u00b7 " + (kb ? b : r);
                return true;
            }
            foreach (string sep in new string[] { ", ", ": " })   // a list or a pair whose every part is known
            {
                if (s.IndexOf(sep, StringComparison.Ordinal) < 0) continue;
                string[] ps = s.Split(new string[] { sep }, StringSplitOptions.None);
                bool all = true;
                for (int i = 0; i < ps.Length && all; i++) { all = Look(ps[i], out a, depth + 1); if (all) ps[i] = a; }
                if (all) { o = string.Join(sep, ps); return true; }
            }
            // the first sentence is not known, a later one may be
            for (int i = 1; i + 1 < s.Length; i++)
                if ((s[i] == ' ' && ".!?".IndexOf(s[i - 1]) >= 0) || s[i] == '\n')
                {
                    if (!Look(s.Substring(i + 1), out b, depth + 1)) return false;
                    o = s.Substring(0, i + 1) + b;
                    return true;
                }
            return false;
        }

        // the text in the chosen language; one that has no translation stays as it is
        public static string T(string s)
        {
            if (Cur == 0 || string.IsNullOrEmpty(s)) return s;
            string o;
            if (cache.TryGetValue(s, out o)) return o;
            if (!Look(s, out o, 0)) { o = s; Missed(s); }
            if (cache.Count > 3000) cache.Clear();
            cache[s] = o;
            return o;
        }

        // T of a text with places, then the places filled (with texts already translated)
        public static string F(string s, params object[] a) { return string.Format(T(s), a); }

        // small capitals (section names)
        public static string Upper(string s)
        {
            s = T(s) ?? "";
            try { return s.ToUpper(CultureInfo.GetCultureInfo(Cur == 0 ? "en-US" : Code == "zh-s" ? "zh-CN" : Code == "es-419" ? "es-MX" : Code)); }
            catch (Exception) { return s.ToUpperInvariant(); }
        }

        // said only while the file is a machine's work
        public static string Notice { get { return Cur == 0 || isChecked ? "" : T("Machine translation. Found a mistake? Tell us on GitHub."); } }

        // PS3_MENU_LANG_MISSED=<file>: the texts shown without a translation (tests), as the engine's
        static HashSet<string> seen;
        static void Missed(string s)
        {
            string f = Environment.GetEnvironmentVariable("PS3_MENU_LANG_MISSED");
            if (string.IsNullOrEmpty(f)) return;
            if (seen == null) seen = new HashSet<string>();
            if (!seen.Add(Code + s)) return;
            try { File.AppendAllText(f, Code + "\t" + s.Replace("\n", "\\n") + "\n", new UTF8Encoding(false)); } catch (Exception) { }
        }

        // Every control under c again, in the language now chosen.
        public static void Apply(Control c)
        {
            foreach (Control k in c.Controls) Apply(k);
            ITranslated t = c as ITranslated;
            if (t != null) t.LangChanged();
            c.Invalidate();
        }

        // a message box in the chosen language
        public static DialogResult Box(IWin32Window owner, string text, string title, MessageBoxButtons b, MessageBoxIcon i)
        {
            return MessageBox.Show(owner, T(text), T(title), b, i);
        }

        // one line drawn at x, y, made narrower when it is wider than w (a translation can be longer than the English)
        public static void DrawFit(Graphics g, string s, Font f, Brush b, float x, float y, float w)
        {
            StringFormat sf = StringFormat.GenericTypographic;
            float tw = g.MeasureString(s, f, PointF.Empty, sf).Width;
            if (tw <= w) { g.DrawString(s, f, b, x, y, sf); return; }
            float k = Math.Max(0.6f, w / tw);
            using (Font n = new Font(f.FontFamily, f.Size * k, f.Style, f.Unit))
                g.DrawString(s, n, b, x, y + f.GetHeight(g) * (1 - k) * 0.6f, sf);
        }

        // the size of f that lets s fit into w (device pixels; TextRenderer); the caller disposes it when it is not f
        public static Font FitFont(string s, Font f, int w)
        {
            int tw = TextRenderer.MeasureText(s ?? "", f, Size.Empty, TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine).Width;
            return tw <= w || tw == 0 ? f : new Font(f.FontFamily, f.Size * Math.Max(0.65f, w / (float)tw), f.Style, f.Unit);
        }
    }

    // A label and a link that keep their text in English and show it in the chosen language.
    sealed class TrLabel : Label, ITranslated
    {
        string en = "";
        public bool Upper;
        public override string Text { get { return base.Text; } set { en = value ?? ""; base.Text = Upper ? Lang.Upper(en) : Lang.T(en); } }
        public void LangChanged() { Text = en; }
    }

    sealed class TrLink : LinkLabel, ITranslated
    {
        string en = "";
        public bool Plain;                   // nothing to click in it
        public override string Text
        {
            get { return base.Text; }
            set { en = value ?? ""; base.Text = Lang.T(en); LinkArea = new LinkArea(0, Plain ? 0 : base.Text.Length); }
        }
        public void LangChanged() { Text = en; }
    }

    // The language, at the window's top right in every state: a small globe and the language's own name; a click opens
    // the list. Picked: the new language is in Lang already.
    sealed class LangButton : Button, ITranslated
    {
        readonly float s;
        readonly int right;
        bool hover;
        Font font;
        public event EventHandler Chosen;

        // rightEdge, top: device pixels in the parent
        public LangButton(float scale, int rightEdge, int top, bool focusable)
        {
            s = scale; right = rightEdge;
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            SetStyle(ControlStyles.Selectable, focusable);
            TabStop = focusable;
            FlatStyle = FlatStyle.Flat; FlatAppearance.BorderSize = 0; UseVisualStyleBackColor = false; UseMnemonic = false;
            Cursor = Cursors.Hand;
            Name = "language";
            Top = top; Height = (int)Math.Round(24 * s);
            LangChanged();
        }

        // a font that has the language's letters, whatever is chosen now
        static FontFamily FaceOf(int lang)
        {
            string c = Lang.Codes[lang];
            return c == "ko" ? Look.Family("Malgun Gothic") : c == "ja" ? Look.Family("Yu Gothic UI") : c == "zh-s" ? Look.Family("Microsoft YaHei UI") : Fonts.Latin;
        }

        public void LangChanged()
        {
            if (font != null) font.Dispose();
            font = Fonts.Px(FaceOf(Lang.Cur), 13f * s, FontStyle.Regular);
            Text = Lang.Native[Lang.Cur];
            AccessibleName = "Language: " + Text;
            Width = (int)Math.Round(46 * s) + TextRenderer.MeasureText(Text, font, Size.Empty, TextFormatFlags.NoPrefix | TextFormatFlags.NoPadding).Width;
            Left = right - Width;
            Invalidate();
        }

        protected override void OnMouseEnter(EventArgs e) { hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { hover = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnGotFocus(EventArgs e) { Invalidate(); base.OnGotFocus(e); }
        protected override void OnLostFocus(EventArgs e) { Invalidate(); base.OnLostFocus(e); }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(Look.Bg);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            RectangleF r = new RectangleF(0.5f, 0.5f, Width - 1, Height - 1);
            if (hover) Look.Fill(g, r, 5 * s, Look.CardHi);
            Look.Border(g, r, 5 * s, Focused && ShowFocusCues ? Look.Dim : Look.Line, Math.Max(1f, s));
            Color c = hover ? Look.Text : Look.Dim;
            float d = 12 * s, x = 9 * s, y = (Height - d) / 2;
            using (Pen p = new Pen(c, Math.Max(1f, 1.1f * s)))
            {
                g.DrawEllipse(p, x, y, d, d);
                g.DrawEllipse(p, x + d * 0.28f, y, d * 0.44f, d);
                g.DrawLine(p, x, y + d / 2, x + d, y + d / 2);
                float ax = Width - 14 * s, ay = Height / 2f - 1.5f * s;
                g.DrawLines(p, new PointF[] { new PointF(ax - 3.5f * s, ay), new PointF(ax, ay + 3.5f * s), new PointF(ax + 3.5f * s, ay) });
            }
            TextRenderer.DrawText(g, Text, font, new Rectangle((int)(27 * s), 0, Width - (int)(40 * s), Height), c,
                TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.NoPadding | TextFormatFlags.SingleLine);
        }

        protected override void OnClick(EventArgs e)
        {
            base.OnClick(e);
            ContextMenuStrip m = new ContextMenuStrip();
            m.Renderer = new ToolStripProfessionalRenderer(new DarkMenu());
            m.ShowImageMargin = false; m.ShowCheckMargin = true;
            for (int i = 0; i < Lang.Codes.Length; i++)
            {
                int n = i;
                ToolStripMenuItem it = new ToolStripMenuItem(Lang.Native[i]);
                it.Font = Fonts.Px(FaceOf(i), 14f * s, FontStyle.Regular);
                it.ForeColor = i == Lang.Cur ? Color.White : Look.Text;
                it.Checked = i == Lang.Cur;
                it.Padding = new Padding(0, (int)(3 * s), 0, (int)(3 * s));
                it.Click += delegate { Pick(n); };
                m.Items.Add(it);
            }
            m.Closed += delegate { if (IsHandleCreated) BeginInvoke(new MethodInvoker(m.Dispose)); };
            m.Show(this, new Point(Width, Height + (int)(2 * s)), ToolStripDropDownDirection.BelowLeft);
        }

        public void Pick(int i)
        {
            if (i == Lang.Cur && Lang.Picked) return;
            Lang.Picked = true;
            Lang.Select(i);
            if (Chosen != null) Chosen(this, EventArgs.Empty);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing && font != null) font.Dispose();
            base.Dispose(disposing);
        }

        sealed class DarkMenu : ProfessionalColorTable
        {
            public override Color ToolStripDropDownBackground { get { return Look.Card; } }
            public override Color ImageMarginGradientBegin { get { return Look.Card; } }
            public override Color ImageMarginGradientMiddle { get { return Look.Card; } }
            public override Color ImageMarginGradientEnd { get { return Look.Card; } }
            public override Color MenuBorder { get { return Look.Line; } }
            public override Color MenuItemBorder { get { return Look.Line; } }
            public override Color MenuItemSelected { get { return Look.CardHi; } }
            public override Color CheckBackground { get { return Look.Red; } }
            public override Color CheckSelectedBackground { get { return Look.RedHot; } }
            public override Color CheckPressedBackground { get { return Look.RedDown; } }
            public override Color ButtonSelectedBorder { get { return Look.Line; } }
        }
    }
}
