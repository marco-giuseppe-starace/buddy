using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace BuddyConfigurator;

class Finestra : Form
{
    record Citta(string Nome, string Dove, double Lat, double Lon) { public override string ToString() => Dove; }
    static readonly HttpClient web = new() { Timeout = TimeSpan.FromSeconds(10) };
    readonly Tablet tablet = new(); Dictionary<string, string> letti = []; bool carico, lavoro;

    readonly Anteprima menu = new() { Location = new(24, 84), Size = new(520, 390) };
    readonly Label stato = new() { Location = new(424, 24), Size = new(632, 26), TextAlign = ContentAlignment.MiddleRight, ForeColor = Tema.Grigio }, valoreVoce = new() { Location = new(456, 497), Size = new(88, 24), ForeColor = Tema.Celeste, TextAlign = ContentAlignment.MiddleRight };
    readonly TrackBar voce = new() { Location = new(116, 494), Size = new(340, 34), AutoSize = false, Maximum = 10, TickStyle = TickStyle.None, BackColor = Tema.Fondo, AccessibleName = "Volume della voce" };
    readonly ComboBox luce = Elenco(116, 534, 128), notizie = Elenco(116, 574, 428), da = Elenco(808, 543, 76), a = Elenco(920, 543, 76);
    readonly TextBox citta = new() { Location = new(116, 614), Size = new(232, 27), MaxLength = 60, BackColor = Tema.Riquadro, ForeColor = Color.White, BorderStyle = BorderStyle.FixedSingle, AccessibleName = "Citta' del meteo" };
    readonly Tasto cerca = new() { Text = "Cerca città", Location = new(352, 608), Size = new(192, 38), Colore = Tema.Giallo };
    readonly Tasto rileggi = new() { Text = "Rileggi", Location = new(20, 668), Size = new(130, 46), Colore = Tema.Viola }, predefiniti = new() { Text = "Tutto acceso", Location = new(154, 668), Size = new(150, 46), Colore = Tema.Viola }, salva = new() { Text = "Salva sul tablet", Location = new(808, 664), Size = new(252, 52), Colore = Tema.Rosa };
    readonly Label avviso = new() { Location = new(316, 668), Size = new(484, 46), TextAlign = ContentAlignment.MiddleLeft, ForeColor = Tema.Grigio };
    readonly Dictionary<string, Interruttore> funzioni = []; Citta scelta = new("Roma", "Roma", 41.9, 12.5);

    static ComboBox Elenco(int x, int y, int w)
    {
        var c = new ComboBox { Location = new(x, y), Size = new(w, 28), DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Tema.Riquadro, ForeColor = Color.White, DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 21 };
        c.DrawItem += (_, e) =>
        {
            bool su = (e.State & DrawItemState.Selected) != 0 && (e.State & DrawItemState.ComboBoxEdit) == 0; using var b = new SolidBrush(su ? Color.FromArgb(110, 50, 160) : Tema.Riquadro); e.Graphics.FillRectangle(b, e.Bounds);
            if (e.Index >= 0) TextRenderer.DrawText(e.Graphics, c.Items[e.Index]!.ToString(), c.Font, e.Bounds, c.Enabled ? Color.White : Tema.Grigio, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
        };
        return c;
    }
    void Scritta(string t, int x, int y, int w = 90) => Controls.Add(new Label { Text = t, Location = new(x, y), Size = new(w, 24), ForeColor = Tema.Testo, TextAlign = ContentAlignment.MiddleLeft });

    public Finestra(bool finto = false)
    {
        SuspendLayout(); AutoScaleDimensions = new(96, 96); AutoScaleMode = AutoScaleMode.Dpi; ClientSize = new(1080, 732); FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen;
        Text = "Buddy Configurator"; BackColor = Tema.Fondo; ForeColor = Tema.Testo; Font = new("Segoe UI", 10f); Icon = Faccia();
        Controls.Add(new Label { Text = "BUDDY CONFIGURATOR", Font = new("Segoe UI", 19, FontStyle.Bold | FontStyle.Italic), ForeColor = Tema.Rosa, Location = new(18, 14), Size = new(400, 44) });
        Controls.AddRange([stato, menu, voce, valoreVoce, luce, notizie, da, a, citta, cerca, rileggi, predefiniti, salva, avviso]);
        Scritta("MENU DEL TABLET", 24, 58, 300); Scritta("FUNZIONI", 580, 58, 300); Scritta("Voce", 24, 497); Scritta("Luce", 24, 536); Scritta("Notizie", 24, 576); Scritta("Meteo", 24, 616); Scritta("dalle", 764, 545, 44); Scritta("alle", 888, 545, 32);
        int y = 84;
        void F(string k, string t, string s, Color c) { var i = new Interruttore { Text = t, Spiega = s, Colore = c, Location = new(576, y), Size = new(484, 48) }; i.CheckedChanged += (_, _) => Aggiorna(); funzioni[k] = i; Controls.Add(i); y += 50; }
        F("funzioni.cura", "Buddy da accudire", "Fame, sonno, bagnetto e gioco, con i tasti a sinistra", Tema.Arancio);
        F("funzioni.pappagallo", "Pappagallo", "Tenendo premuto Buddy, ripete quello che dite", Tema.Verde);
        F("funzioni.chiacchiere", "Chiacchiere da solo", "Ogni tanto fa versetti senza che nessuno lo tocchi", Tema.Rosa);
        F("vista.aperti", "Occhi aperti", "Usa la fotocamera per seguirvi con lo sguardo", Tema.Celeste);
        F("funzioni.programmi", "Imita i programmi del PC", "Scrive, gioca o legge insieme a te", Tema.Giallo);
        F("funzioni.musica", "Balla con la musica", "E mostra il titolo della canzone", Tema.Rosa);
        F("funzioni.claude", "Collegamento con Claude", "Sessioni, token e richieste di permesso", Tema.Arancio);
        F("funzioni.griglia", "Sfondo animato nel Menu", "Spento consuma un po' meno batteria", Tema.Viola);
        F("funzioni.comandi", "Comandi completi di Claude", "Toccando una riga; possono contenere dati privati", Tema.Rosso);
        y = 534; F("cura.notte", "Nanna", "", Tema.Celeste); funzioni["cura.notte"].Width = 186;
        var nota = new Label { Text = "Durante la nanna Buddy dorme, non parla e tiene spenta la fotocamera.", Location = new(580, 584), Size = new(480, 40), ForeColor = Tema.Grigio, Font = new("Segoe UI", 9) }; Controls.Add(nota);
        foreach (var l in new[] { 10, 25, 50, 75, 100 }) luce.Items.Add($"{l}%"); foreach (var n in new[] { "Spente", "Videogiochi (Multiplayer.it)", "Dal mondo (ANSA)", "Lazio (ANSA)", "Tecnologia (ANSA)", "Sport (ANSA)" }) notizie.Items.Add(n);
        for (int h = 0; h < 24; h++) { da.Items.Add($"{h}:00"); a.Items.Add($"{h}:00"); }
        luce.AccessibleName = "Luminosita'"; notizie.AccessibleName = "Notizie"; da.AccessibleName = "Nanna dalle"; a.AccessibleName = "Nanna alle";
        voce.ValueChanged += (_, _) => Aggiorna(); foreach (var c in new[] { luce, notizie, da, a }) c.SelectedIndexChanged += (_, _) => Aggiorna(); menu.Cambiato += Aggiorna;
        citta.TextChanged += (_, _) => Aggiorna(); citta.KeyDown += (_, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; cerca.PerformClick(); } };
        cerca.Click += async (_, _) => await CercaCitta(); rileggi.Click += async (_, _) => { if (Cambiate().Count == 0 || MessageBox.Show(this, "Le modifiche non salvate andranno perse. Rileggo dal tablet?", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes) await Leggi(); };
        salva.Click += async (_, _) => await Salva(); predefiniti.Click += (_, _) => { foreach (var t in Anteprima.Tasti) menu.Accesi.Add(t.Chiave); menu.Invalidate(); foreach (var (k, i) in funzioni) if (k != "vista.aperti") i.Checked = k != "funzioni.comandi"; Aggiorna(); };
        FormClosing += (_, e) => { if (lavoro) { e.Cancel = true; return; } if (!finto && Cambiate().Count > 0 && MessageBox.Show(this, "Ci sono modifiche non salvate sul tablet. Chiudo lo stesso?", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.No) e.Cancel = true; };
        ResumeLayout(); Attiva(false); if (!finto) Shown += async (_, _) => await Leggi();
    }

    static Icon? Faccia() => Icon.ExtractAssociatedIcon(Environment.ProcessPath!);

    void Attiva(bool si) { foreach (Control c in Controls) if (c is not Label) c.Enabled = si; rileggi.Enabled = !lavoro; if (si) Aggiorna(); }
    void Avvisa(string t, Color c) { avviso.Text = t; avviso.ForeColor = c; }

    /// <summary>Quello che si vede nella finestra, nella forma che capisce il tablet.</summary>
    Dictionary<string, string> Valori()
    {
        var v = funzioni.ToDictionary(f => f.Key, f => f.Value.Checked ? "1" : "0");
        foreach (var t in Anteprima.Tasti) if (t.Chiave != "") v["funzioni." + t.Chiave] = menu.Accesi.Contains(t.Chiave) ? "1" : "0";
        v["voce.vol10"] = voce.Value.ToString(); v["monitor.light"] = (luce.SelectedItem as string ?? "100%").TrimEnd('%'); v["funzioni.notizie"] = Math.Max(0, notizie.SelectedIndex).ToString(); v["cura.da"] = Math.Max(0, da.SelectedIndex).ToString(); v["cura.a"] = Math.Max(0, a.SelectedIndex).ToString();
        v["scrivania.citta"] = scelta.Nome; v["scrivania.lat"] = scelta.Lat.ToString("0.00", CultureInfo.InvariantCulture); v["scrivania.lon"] = scelta.Lon.ToString("0.00", CultureInfo.InvariantCulture); return v;
    }
    Dictionary<string, string> Cambiate() => letti.Count == 0 ? [] : Valori().Where(v => Diverso(letti.GetValueOrDefault(v.Key), v.Value)).ToDictionary();
    static bool Diverso(string? x, string y) => x != y && !(double.TryParse(x, CultureInfo.InvariantCulture, out var p) && double.TryParse(y, CultureInfo.InvariantCulture, out var q) && Math.Abs(p - q) < .006);

    void Aggiorna()
    {
        valoreVoce.Text = voce.Value == 0 ? "muta" : $"{voce.Value * 10}%"; if (carico || lavoro) return;
        int n = Cambiate().Count; bool cittaDaCercare = citta.Text.Trim() != scelta.Nome, ore = da.SelectedIndex == a.SelectedIndex && funzioni["cura.notte"].Checked;
        salva.Enabled = n > 0 && !cittaDaCercare && !ore; if (letti.Count == 0) return;
        if (cittaDaCercare) Avvisa("Premi \"Cerca città\" per confermare la città.", Tema.Giallo); else if (ore) Avvisa("Gli orari della nanna devono essere diversi.", Tema.Giallo);
        else Avvisa(n == 0 ? "Il tablet è già così." : n == 1 ? "1 modifica da salvare." : $"{n} modifiche da salvare.", n == 0 ? Tema.Grigio : Tema.Giallo);
    }

    public void Mostra(Dictionary<string, string> v, string? ip)
    {
        carico = true; letti = v; string G(string k, string d) => v.GetValueOrDefault(k, d); int N(string k, int d) => int.TryParse(G(k, ""), out var x) ? x : d;
        foreach (var (k, i) in funzioni) i.Checked = N(k, k == "funzioni.comandi" ? 0 : 1) != 0; foreach (var t in Anteprima.Tasti) if (t.Chiave != "" && N("funzioni." + t.Chiave, 1) == 0) menu.Accesi.Remove(t.Chiave); else menu.Accesi.Add(t.Chiave); menu.Invalidate();
        voce.Value = Math.Clamp(N("voce.vol10", 8), 0, 10); var l = N("monitor.light", 100) + "%"; if (!luce.Items.Contains(l)) luce.Items.Add(l); luce.SelectedItem = l;
        notizie.SelectedIndex = Math.Clamp(N("funzioni.notizie", 1), 0, notizie.Items.Count - 1); da.SelectedIndex = Math.Clamp(N("cura.da", 23), 0, 23); a.SelectedIndex = Math.Clamp(N("cura.a", 8), 0, 23);
        double D(string k, double d) => double.TryParse(G(k, ""), CultureInfo.InvariantCulture, out var x) ? x : d; scelta = new(G("scrivania.citta", "Roma"), "", D("scrivania.lat", 41.9), D("scrivania.lon", 12.5)); citta.Text = scelta.Nome;
        stato.Text = $"●  Collegato{(ip == null ? "" : $" a {ip}")}   Batteria {G("batteria", "?")}%{(N("corrente", 0) > 0 ? ", in carica" : "")}"; stato.ForeColor = Tema.Verde; carico = false;
    }

    async Task Fai(string dico, Func<Task> cosa)
    {
        if (lavoro) return; lavoro = true; Attiva(false); Avvisa(dico, Tema.Celeste); UseWaitCursor = true; string? errore = null;
        try { await cosa(); } catch (Exception e) when (e is ErroreTablet or IOException or HttpRequestException or TaskCanceledException or JsonException or System.ComponentModel.Win32Exception) { errore = e is ErroreTablet ? e.Message : e is HttpRequestException or TaskCanceledException ? "Internet non risponde. Riprova." : "Qualcosa non ha funzionato: " + e.Message; }
        lavoro = false; UseWaitCursor = false; Attiva(letti.Count > 0); if (errore != null) Avvisa(errore, Tema.Rosso);
    }

    async Task Leggi()
    {
        if (!tablet.TrovaChiavi())
        {
            using var d = new FolderBrowserDialog { Description = "Scegli la cartella \"chiavi\" del tablet (dentro tablet-linux)", UseDescriptionForTitle = true };
            if (d.ShowDialog(this) != DialogResult.OK || !tablet.UsaCartella(d.SelectedPath)) { Avvisa("Senza la cartella delle chiavi non posso collegarmi. Premi Rileggi per sceglierla.", Tema.Rosso); return; }
        }
        stato.Text = "Cerco il tablet..."; stato.ForeColor = Tema.Grigio; bool ok = false;
        await Fai("Leggo le impostazioni dal tablet...", async () => { Mostra(await tablet.LeggiAsync(), tablet.Indirizzo); ok = true; });
        if (!ok) { stato.Text = "●  Non collegato"; stato.ForeColor = Tema.Rosso; letti = []; Attiva(false); }
    }

    async Task Salva()
    {
        var c = Cambiate(); if (c.Count == 0) return; bool ok = false;
        await Fai("Salvo e faccio ripartire Buddy...", async () =>
        {
            await tablet.ScriviAsync(c); await Task.Delay(1500); var v = await tablet.LeggiAsync();
            if (c.Any(x => Diverso(v.GetValueOrDefault(x.Key), x.Value))) throw new ErroreTablet("Alcune modifiche non risultano salvate. Premi Rileggi per controllare.");
            Mostra(v, tablet.Indirizzo); ok = true;
        });
        if (ok) Avvisa("Fatto! Buddy è ripartito con le nuove impostazioni.", Tema.Verde);
    }

    async Task CercaCitta()
    {
        var q = citta.Text.Trim(); if (q.Length < 2) return; List<Citta> trovate = [];
        await Fai("Cerco la città...", async () =>
        {
            using var j = JsonDocument.Parse(await web.GetStringAsync($"https://geocoding-api.open-meteo.com/v1/search?name={Uri.EscapeDataString(q)}&count=8&language=it&format=json"));
            if (j.RootElement.TryGetProperty("results", out var r)) foreach (var x in r.EnumerateArray())
                { string S(string k) => x.TryGetProperty(k, out var w) ? w.GetString() ?? "" : ""; var n = Semplice(S("name")); if (n != "") trovate.Add(new(n, string.Join(", ", new[] { S("name"), S("admin2"), S("admin1"), S("country") }.Where(z => z != "").Distinct()), x.GetProperty("latitude").GetDouble(), x.GetProperty("longitude").GetDouble())); }
            if (trovate.Count == 0) throw new ErroreTablet($"Non trovo \"{q}\". Controlla come è scritta.");
        });
        if (trovate.Count == 0) return;
        void Usa(Citta c) { scelta = c; citta.Text = c.Nome; Aggiorna(); }
        if (trovate.Count == 1) { Usa(trovate[0]); return; }
        var m = new ContextMenuStrip { ShowImageMargin = false }; foreach (var c in trovate) m.Items.Add(c.Dove, null, (_, _) => Usa(c)); m.Show(citta, 0, citta.Height); Avvisa("Scegli la città dall'elenco.", Tema.Giallo);
    }

    /// <summary>Lo schermo del tablet conosce solo lettere senza accento, al massimo 18.</summary>
    static string Semplice(string s)
    {
        s = Regex.Replace(s.Normalize(NormalizationForm.FormD), @"\p{Mn}", ""); s = Regex.Replace(s, "[^ -<>-~]", "").Trim(); return s.Length > 18 ? s[..18].Trim() : s;
    }

    // ---- prove automatiche ----
    public static int Prova(string immagine)
    {
        using var f = new Finestra(true) { StartPosition = FormStartPosition.Manual, Location = new(-4000, 0), ShowInTaskbar = false }; var v = new Dictionary<string, string> { ["batteria"] = "60", ["corrente"] = "1", ["voce.vol10"] = "5", ["scrivania.citta"] = "Roma", ["scrivania.lat"] = "41.9", ["scrivania.lon"] = "12.5" };
        f.Show(); foreach (var k in f.Valori().Keys) v.TryAdd(k, "1"); v["cura.da"] = "23"; v["cura.a"] = "8"; v["monitor.light"] = "10"; v["vista.aperti"] = "0"; f.Mostra(v, null); f.Attiva(true); int prima = f.Cambiate().Count;
        f.menu.Accesi.Remove("m_pc"); f.menu.Accesi.Remove("m_app"); f.funzioni["funzioni.claude"].Checked = false; f.menu.Invalidate(); f.Aggiorna(); int dopo = f.Cambiate().Count; Application.DoEvents();
        using var b = new Bitmap(f.Width, f.Height); using (var g = Graphics.FromImage(b)) g.Clear(Tema.Fondo); f.DrawToBitmap(b, new(Point.Empty, f.Size)); b.Save(immagine);
        bool s = Semplice("Città è lontanissima davvero") == "Citta e lontanissim"[..18] && Semplice("東京") == ""; f.letti = []; return prima == 0 && dopo == 3 && s ? 0 : 10 + prima + 100 * dopo;
    }
}
