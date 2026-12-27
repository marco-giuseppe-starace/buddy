using System.ComponentModel;
using System.Drawing.Drawing2D;

namespace BuddyConfigurator;

static class Tema
{
    public static readonly Color Fondo = Color.FromArgb(18, 8, 40), Riquadro = Color.FromArgb(32, 18, 66), Testo = Color.White, Grigio = Color.FromArgb(190, 180, 215), Spento = Color.FromArgb(74, 62, 104),
        Rosa = Color.FromArgb(255, 80, 200), Celeste = Color.FromArgb(45, 230, 255), Verde = Color.FromArgb(60, 255, 140), Giallo = Color.FromArgb(255, 228, 75), Arancio = Color.FromArgb(255, 150, 65), Rosso = Color.FromArgb(255, 70, 90), Viola = Color.FromArgb(180, 110, 255);
    public static GraphicsPath Tondo(RectangleF r, float q)
    {
        var p = new GraphicsPath(); float d = q * 2; p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.Right - d, r.Y, d, d, 270, 90); p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90); p.AddArc(r.X, r.Bottom - d, d, d, 90, 90); p.CloseFigure(); return p;
    }
    public static void Neon(Graphics g, RectangleF r, float q, Color c, float s)
    {
        for (int i = 3; i > 0; i--) { using var a = new Pen(Color.FromArgb(26, c), i * 2.6f * s); using var p = Tondo(r, q); g.DrawPath(a, p); }
        using var b = new Pen(c, 1.6f * s); using var t = Tondo(r, q); g.DrawPath(b, t);
    }
}

/// <summary>Interruttore con titolo e spiegazione. E' una casella di spunta vera: funziona anche da tastiera.</summary>
class Interruttore : CheckBox
{
    [DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)] public string Spiega { get; init; } = "";
    [DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)] public Color Colore { get; init; } = Tema.Celeste;
    public Interruttore() { AutoSize = false; Cursor = Cursors.Hand; SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true); }
    protected override void OnPaint(PaintEventArgs e)
    {
        var g = e.Graphics; float s = DeviceDpi / 96f; g.SmoothingMode = SmoothingMode.AntiAlias; g.Clear(Parent?.BackColor ?? Tema.Fondo);
        var r = new RectangleF(4 * s, Height / 2f - 11 * s, 42 * s, 22 * s); using (var p = Tema.Tondo(r, 11 * s)) using (var b = new SolidBrush(Checked ? Color.FromArgb(90, Colore) : Tema.Spento)) g.FillPath(b, p);
        if (Checked) Tema.Neon(g, r, 11 * s, Colore, s);
        using (var b = new SolidBrush(Checked ? Color.White : Tema.Grigio)) g.FillEllipse(b, Checked ? r.Right - 19 * s : r.X + 3 * s, r.Y + 3 * s, 16 * s, 16 * s);
        int x = (int)(58 * s); using var grande = new Font(Font.FontFamily, 10.5f, FontStyle.Bold); using var piccolo = new Font(Font.FontFamily, 8.75f);
        TextRenderer.DrawText(g, Text, grande, new Rectangle(x, Spiega == "" ? 0 : (int)(3 * s), Width - x, Spiega == "" ? Height : Height / 2), Checked ? Tema.Testo : Tema.Grigio, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
        if (Spiega != "") TextRenderer.DrawText(g, Spiega, piccolo, new Rectangle(x, Height / 2, Width - x, Height / 2 - (int)(2 * s)), Tema.Grigio, TextFormatFlags.Top | TextFormatFlags.EndEllipsis);
        if (Focused && ShowFocusCues) ControlPaint.DrawFocusRectangle(g, ClientRectangle);
    }
}

class Tasto : Button
{
    [DesignerSerializationVisibility(DesignerSerializationVisibility.Hidden)] public Color Colore { get; init; } = Tema.Celeste;
    bool sopra;
    public Tasto() { Cursor = Cursors.Hand; SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true); }
    protected override void OnMouseEnter(EventArgs e) { sopra = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { sopra = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnPaint(PaintEventArgs e)
    {
        var g = e.Graphics; float s = DeviceDpi / 96f; g.SmoothingMode = SmoothingMode.AntiAlias; g.Clear(Parent?.BackColor ?? Tema.Fondo);
        var c = Enabled ? Colore : Tema.Spento; var r = new RectangleF(4 * s, 4 * s, Width - 8 * s, Height - 8 * s);
        using (var p = Tema.Tondo(r, 8 * s)) using (var b = new SolidBrush(Color.FromArgb(sopra && Enabled ? 90 : 40, c))) g.FillPath(b, p);
        Tema.Neon(g, r, 8 * s, c, Focused ? s * 1.4f : s);
        TextRenderer.DrawText(g, Text, Font, ClientRectangle, Enabled ? Tema.Testo : Tema.Grigio, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
    }
}

/// <summary>Il Menu del tablet in piccolo: un clic toglie o rimette un tasto. I tasti accesi si compattano come sul tablet.</summary>
class Anteprima : Control
{
    public static readonly (string Chiave, string Nome, Color Colore)[] Tasti = [("m_monitor", "Monitor", Tema.Verde), ("m_claude", "Claude", Tema.Celeste), ("m_audio", "Audio", Tema.Rosa), ("m_app", "App", Tema.Arancio),
        ("m_pc", "PC", Tema.Rosso), ("m_luce", "Luce", Tema.Giallo), ("m_scrivania", "Scrivania", Tema.Viola), ("", "Buddy", Tema.Celeste)];
    public readonly HashSet<string> Accesi = [.. Tasti.Select(t => t.Chiave)];
    public event Action? Cambiato;
    public Anteprima() { SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true); Cursor = Cursors.Hand; AccessibleName = "Anteprima del Menu"; }
    // in alto lo schermo del tablet (rapporto 1280:800), sotto i tasti tolti
    float K => Width / 1280f; float AltoSchermo => 800 * K;
    IEnumerable<(int I, RectangleF R, bool Acceso)> Posti()
    {
        int n = 0, m = 0;
        for (int i = 0; i < Tasti.Length; i++)
            if (Accesi.Contains(Tasti[i].Chiave)) { yield return (i, new RectangleF((120 + n % 4 * 263.3f) * K, (140 + n / 4 * 300) * K, 253 * K, 287 * K), true); n++; }
        float w = Width / 7f;
        for (int i = 0; i < Tasti.Length; i++) if (!Accesi.Contains(Tasti[i].Chiave)) { yield return (i, new RectangleF(m * w + 3, AltoSchermo + 27 * DeviceDpi / 96f, w - 6, Height - AltoSchermo - 32 * DeviceDpi / 96f), false); m++; }
    }
    protected override void OnMouseClick(MouseEventArgs e)
    {
        foreach (var (i, r, a) in Posti().ToList())
            if (r.Contains(e.Location) && Tasti[i].Chiave != "") { if (a) Accesi.Remove(Tasti[i].Chiave); else Accesi.Add(Tasti[i].Chiave); Invalidate(); Cambiato?.Invoke(); return; }
    }
    protected override void OnPaint(PaintEventArgs e)
    {
        var g = e.Graphics; float s = DeviceDpi / 96f, h = AltoSchermo, oriz = 520 * K; g.Clear(Parent?.BackColor ?? Tema.Fondo); g.SmoothingMode = SmoothingMode.AntiAlias;
        var stato = g.Save(); using (var bordo = Tema.Tondo(new RectangleF(1, 1, Width - 2, h - 2), 12 * s)) g.SetClip(bordo);
        using (var b = new LinearGradientBrush(new RectangleF(0, -1, Width, oriz + 2), Color.FromArgb(14, 4, 40), Color.FromArgb(180, 40, 140), 90f)) g.FillRectangle(b, 0, 0, Width, oriz);
        var sole = new RectangleF((640 - 235) * K, 95 * K, 470 * K, 470 * K); using (var b = new LinearGradientBrush(sole, Color.FromArgb(255, 225, 70), Color.FromArgb(255, 40, 150), 90f)) g.FillPie(b, sole.X, sole.Y, sole.Width, sole.Height, 0, 360);
        using (var b = new SolidBrush(Color.FromArgb(24, 5, 56))) g.FillRectangle(b, 0, oriz, Width, h - oriz);
        using (var p = new Pen(Color.FromArgb(220, 255, 50, 210), 1.2f * s)) { for (int i = -14; i <= 14; i++) g.DrawLine(p, Width / 2f + i * 14 * K, oriz, Width / 2f + i * 150 * K, h); for (float d = 14; d < 290; d *= 1.5f) g.DrawLine(p, 0, oriz + d * K, Width, oriz + d * K); }
        using var nome = new Font("Segoe UI", 34 * K * 72 / DeviceDpi * 1.05f, FontStyle.Bold); using var piccolo = new Font("Segoe UI", 9f);
        foreach (var (i, r, a) in Posti())
        {
            var (chiave, n, c) = Tasti[i]; if (!a) continue;
            using (var p = Tema.Tondo(r, 24 * K)) using (var b = new SolidBrush(Color.FromArgb(215, 20, 9, 48))) g.FillPath(b, p);
            Tema.Neon(g, r, 24 * K, c, s); Icona(g, i, r.X + r.Width / 2, r.Y + 107 * K, K, c);
            TextRenderer.DrawText(g, n, nome, Rectangle.Round(new RectangleF(r.X, r.Y + 200 * K, r.Width, 70 * K)), Color.White, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
        }
        g.Restore(stato); Tema.Neon(g, new RectangleF(2, 2, Width - 4, h - 4), 12 * s, Tema.Viola, s);
        TextRenderer.DrawText(g, Accesi.Count == Tasti.Length ? "Clicca un tasto per toglierlo dal Menu" : "Tolti dal Menu (clicca per rimetterli)", piccolo, new Point(0, (int)(h + 6 * s)), Tema.Grigio);
        foreach (var (i, r, a) in Posti())
            if (!a) { using var p = Tema.Tondo(r, 7 * s); using var b = new SolidBrush(Tema.Riquadro); g.FillPath(b, p); using var t = new Pen(Tema.Spento, 1.2f * s) { DashStyle = DashStyle.Dash }; g.DrawPath(t, p); TextRenderer.DrawText(g, "+ " + Tasti[i].Nome, piccolo, Rectangle.Round(r), Tema.Grigio, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding); }
    }
    static void Icona(Graphics g, int i, float x, float y, float k, Color c)
    {
        using var b = new SolidBrush(c); using var p = new Pen(c, 9 * k) { StartCap = LineCap.Round, EndCap = LineCap.Round };
        void L(float a, float d, float e, float f) => g.DrawLine(p, x + a * k, y + d * k, x + e * k, y + f * k); void C(float a, float d, float r) => g.FillEllipse(b, x + (a - r) * k, y + (d - r) * k, 2 * r * k, 2 * r * k);
        switch (i)
        {
            case 0: g.DrawRectangle(p, x - 55 * k, y - 42 * k, 110 * k, 74 * k); L(-26, 50, 26, 50); break;
            case 1: g.DrawRectangle(p, x - 58 * k, y - 46 * k, 116 * k, 92 * k); L(-34, -14, -12, 6); L(-12, 6, -34, 26); L(4, 26, 34, 26); break;
            case 2: L(-32, 38, -32, -40); L(-32, -40, 34, -50); L(34, -50, 34, 26); C(-46, 42, 19); C(20, 30, 19); break;
            case 3: foreach (var (a, d) in new[] { (-54, -54), (6, -54), (-54, 6), (6, 6) }) g.FillRectangle(b, x + a * k, y + d * k, 48 * k, 48 * k); break;
            case 4: g.DrawArc(p, x - 48 * k, y - 48 * k, 96 * k, 96 * k, -55, 290); L(0, -58, 0, -8); break;
            case 5: C(0, 0, 28); for (int a = 0; a < 8; a++) { float q = a * MathF.PI / 4; L(42 * MathF.Cos(q), 42 * MathF.Sin(q), 56 * MathF.Cos(q), 56 * MathF.Sin(q)); } break;
            case 6: g.DrawEllipse(p, x - 52 * k, y - 52 * k, 104 * k, 104 * k); L(0, 0, 0, -30); L(0, 0, 20, 13); break;
            default: foreach (int q in new[] { -72, 12 }) { using var t = Tema.Tondo(new RectangleF(x + q * k, y - 46 * k, 60 * k, 74 * k), 18 * k); g.FillPath(b, t); } using (var o = new Pen(c, 6 * k)) g.DrawArc(o, x - 18 * k, y + 28 * k, 36 * k, 24 * k, 20, 140); break;
        }
    }
}
