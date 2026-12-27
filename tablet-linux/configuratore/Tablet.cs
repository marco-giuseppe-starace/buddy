using System.Diagnostics;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;

namespace BuddyConfigurator;

class ErroreTablet(string messaggio) : Exception(messaggio);

/// <summary>Parla col tablet dentro SSH, con le chiavi gia' create per la manutenzione. Nessuna password nel programma.</summary>
class Tablet
{
    public string? Indirizzo { get; private set; }
    static readonly string FileCartella = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "BuddyConfigurator", "chiavi.txt");
    string? chiavi;

    static bool Valida(string c) => File.Exists(Path.Combine(c, "manutenzione")) && File.Exists(Path.Combine(c, "known_hosts"));

    /// <summary>Cerca la cartella "chiavi" salvata, poi risalendo da dove sta il programma.</summary>
    public bool TrovaChiavi()
    {
        if (chiavi != null) return true;
        if (File.Exists(FileCartella) && Valida(File.ReadAllText(FileCartella).Trim())) { chiavi = File.ReadAllText(FileCartella).Trim(); return true; }
        for (var d = new DirectoryInfo(AppContext.BaseDirectory); d != null; d = d.Parent)
            foreach (var c in new[] { Path.Combine(d.FullName, "chiavi"), Path.Combine(d.FullName, "tablet-linux", "chiavi") })
                if (Valida(c)) { chiavi = c; return true; }
        return false;
    }

    public bool UsaCartella(string c)
    {
        if (!Valida(c)) return false;
        chiavi = c; Directory.CreateDirectory(Path.GetDirectoryName(FileCartella)!); File.WriteAllText(FileCartella, c); return true;
    }

    /// <summary>Chiede "dove sei?" da ogni scheda di rete; il tablet vero si riconosce poi dalla sua chiave SSH.</summary>
    static async Task<string?> CercaAsync()
    {
        var ascolto = new List<UdpClient>();
        foreach (var n in NetworkInterface.GetAllNetworkInterfaces().Where(n => n.OperationalStatus == OperationalStatus.Up))
            foreach (var a in n.GetIPProperties().UnicastAddresses.Where(a => a.Address.AddressFamily == AddressFamily.InterNetwork && !IPAddress.IsLoopback(a.Address)))
                try
                {
                    var u = new UdpClient(new IPEndPoint(a.Address, 0)) { EnableBroadcast = true }; ascolto.Add(u);
                    await u.SendAsync(Encoding.ASCII.GetBytes("BUDDY-TABLET-?"), new IPEndPoint(IPAddress.Broadcast, 7334));
                }
                catch (SocketException) { }
        using var fine = new CancellationTokenSource(2500);
        async Task<string?> Attendi(UdpClient u)
        {
            try { while (true) { var r = await u.ReceiveAsync(fine.Token); if (Encoding.ASCII.GetString(r.Buffer) == "BUDDY-TABLET-!") return r.RemoteEndPoint.Address.ToString(); } }
            catch (Exception e) when (e is OperationCanceledException or SocketException) { return null; }
        }
        try
        {
            var prove = ascolto.Select(Attendi).ToList();
            while (prove.Count > 0) { var t = await Task.WhenAny(prove); prove.Remove(t); if (await t is { } ip) return ip; }
            return null;
        }
        finally { fine.Cancel(); foreach (var u in ascolto) u.Dispose(); }
    }

    async Task<string> EseguiAsync(string comando, string ingresso = "")
    {
        if (!TrovaChiavi()) throw new ErroreTablet("Non trovo le chiavi del tablet.");
        Indirizzo = await CercaAsync() ?? Indirizzo ?? throw new ErroreTablet("Tablet non trovato. Controlla che sia acceso e sulla stessa rete Wi-Fi.");
        var info = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "OpenSSH", "ssh.exe"))
        {
            RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true, UseShellExecute = false, CreateNoWindow = true,
            StandardInputEncoding = new UTF8Encoding(false), StandardOutputEncoding = Encoding.UTF8
        };
        foreach (var a in new[] { "-T", "-F", "none", "-i", Path.Combine(chiavi!, "manutenzione"), "-o", "IdentitiesOnly=yes", "-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes",
            "-o", "HostKeyAlias=buddy-tablet", "-o", "GlobalKnownHostsFile=none", "-o", $"UserKnownHostsFile=\"{Path.Combine(chiavi!, "known_hosts")}\"", "-o", "ConnectTimeout=8", $"root@{Indirizzo}", comando }) info.ArgumentList.Add(a);
        using var p = Process.Start(info) ?? throw new ErroreTablet("Non riesco ad avviare SSH.");
        using var limite = new CancellationTokenSource(25000);
        try
        {
            var uscita = p.StandardOutput.ReadToEndAsync(limite.Token); var errore = p.StandardError.ReadToEndAsync(limite.Token);
            try { await p.StandardInput.WriteAsync(ingresso); p.StandardInput.Close(); } catch (IOException) { }
            await p.WaitForExitAsync(limite.Token);
            if (p.ExitCode == 255) { var e = await errore; throw new ErroreTablet(e.Contains("REMOTE HOST") || e.Contains("Host key") ? "Ha risposto un apparecchio che non e' il tuo tablet: non mi collego." : "Il tablet non accetta il collegamento. Riprova tra qualche secondo."); }
            return await uscita;
        }
        catch (OperationCanceledException) { try { p.Kill(true); } catch (InvalidOperationException) { } throw new ErroreTablet("Il tablet non risponde."); }
    }

    public async Task<Dictionary<string, string>> LeggiAsync()
    {
        // Un programma vecchio non conosce "leggi" e resterebbe acceso: per questo c'e' il limite di tempo.
        var righe = (await EseguiAsync("timeout 8 /usr/local/bin/buddy leggi 2>/dev/null")).Split('\n', StringSplitOptions.TrimEntries | StringSplitOptions.RemoveEmptyEntries);
        if (righe.Length < 3 || righe[0] != "buddy-config 1" || righe[^1] != "fine") throw new ErroreTablet("Il Buddy sul tablet e' una versione vecchia: va aggiornato.");
        return righe.Skip(1).SkipLast(1).Select(r => r.Split('=', 2)).Where(r => r.Length == 2).ToDictionary(r => r[0], r => r[1]);
    }

    /// <summary>Scrive solo le voci cambiate, poi fa ripartire Buddy (il sistema lo riavvia da solo).</summary>
    public async Task ScriviAsync(IReadOnlyDictionary<string, string> voci)
    {
        var testo = string.Concat(voci.Select(v => $"{v.Key}={v.Value}\n")) + "fine\n";
        var r = (await EseguiAsync("/usr/local/bin/buddy imposta && killall buddy", testo)).Trim();
        if (!r.StartsWith("OK ")) throw new ErroreTablet("Il tablet ha rifiutato le modifiche. " + r);
    }
}
