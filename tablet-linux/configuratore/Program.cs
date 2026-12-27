namespace BuddyConfigurator;

static class Program
{
    [STAThread]
    static int Main(string[] arg)
    {
        ApplicationConfiguration.Initialize();
        if (arg is ["--prova", var immagine]) return Finestra.Prova(immagine);
        if (arg is ["--prova-tablet", var file]) return ProvaTablet(file).GetAwaiter().GetResult();
        using var uno = new Mutex(true, "BuddyConfigurator", out bool prima); if (!prima) { MessageBox.Show("Buddy Configurator è già aperto.", "Buddy Configurator"); return 0; }
        Application.Run(new Finestra()); return 0;
    }

    /// <summary>Legge, spegne lo sfondo animato, controlla, rimette com'era.</summary>
    static async Task<int> ProvaTablet(string file)
    {
        const string K = "funzioni.griglia"; var t = new Tablet(); var d = new List<string>();
        try
        {
            var a = await t.LeggiAsync(); d.Add($"lette {a.Count} voci"); var altro = a[K] == "1" ? "0" : "1";
            await t.ScriviAsync(new Dictionary<string, string> { [K] = altro }); await Task.Delay(2000); var b = await t.LeggiAsync(); d.Add($"cambiata: {b[K] == altro}");
            await t.ScriviAsync(new Dictionary<string, string> { [K] = a[K] }); await Task.Delay(2000); var c = await t.LeggiAsync();
            var diverse = a.Where(x => x.Key is not ("batteria" or "corrente") && c[x.Key] != x.Value).Select(x => x.Key).ToList(); d.Add($"rimessa com'era: {diverse.Count == 0} {string.Join(',', diverse)}");
            try { await t.ScriviAsync(new Dictionary<string, string> { ["cura.da"] = "99" }); d.Add("ERRORE: valore sbagliato accettato"); } catch (ErroreTablet e) { d.Add("valore sbagliato -> " + e.Message); }
            return 0;
        }
        catch (Exception e) { d.Add("ERRORE " + e); return 1; }
        finally { File.WriteAllLines(file, d); }
    }
}
