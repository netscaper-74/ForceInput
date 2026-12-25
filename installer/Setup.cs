// ForceInput-Setup: finds the launchers, and installs, updates or removes one file: ForceInput.asi.
// No network, no administrator rights, nothing outside the launcher's folder.
//   ForceInput-Setup.exe --list | --install <folder> | --uninstall <folder>
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Windows.Forms;

[assembly: AssemblyTitle("ForceInput Setup")]
[assembly: AssemblyProduct("ForceInput")]
[assembly: AssemblyVersion("1.1.0.0")]

static class Tr {
    static readonly int L = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "fr" ? 1 : CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "es" ? 2 : 0;
    public static string T(string en, string fr, string es) { return L == 1 ? fr : L == 2 ? es : en; }
}

class Target {
    public string Folder, Name;  // Folder: the one with the game's host program, where the mod loader is too
    public bool Lmb;             // LarpMoreBetter: larp-launcher.exe, and everything else in bin
    static readonly string[] Exes = { "vodka-continued.exe", "vodka.exe" };
    static readonly string[] LmbExes = { "larp.exe", "larp-znver5.exe" };
    public static readonly string[] Programs = { "vodka", "vodka-continued", "larp", "larp-znver5" };
    static Target FromLmb(string root) {
        if (root == null || !File.Exists(Path.Combine(root, "larp-launcher.exe"))) return null;
        string bin = Path.Combine(root, "bin");
        foreach (string e in LmbExes)
            if (File.Exists(Path.Combine(bin, e))) return new Target { Folder = bin, Name = "LarpMoreBetter", Lmb = true };
        return null;
    }
    // byHand: chosen by the user, so any folder with the VISE mod loader will do as well.
    public static Target FromFolder(string folder, bool byHand = false) {
        if (string.IsNullOrEmpty(folder)) return null;
        try {
            folder = Path.GetFullPath(folder).TrimEnd('\\');
            foreach (string e in Exes)
                if (File.Exists(Path.Combine(folder, e)))
                    return new Target { Folder = folder, Name = e == "vodka.exe" ? "VODKA" : "Vodka Continued" };
            Target lmb = FromLmb(folder);
            if (lmb == null && Path.GetFileName(folder).Equals("bin", StringComparison.OrdinalIgnoreCase)) lmb = FromLmb(Path.GetDirectoryName(folder));
            if (lmb != null) return lmb;
            if (byHand && File.Exists(Path.Combine(folder, "vise_core.dll")))
                return new Target { Folder = folder, Name = new DirectoryInfo(folder).Name };
        } catch (Exception) { }
        return null;
    }
    public bool HasVise { get { return File.Exists(Path.Combine(Folder, "vise_core.dll")); } }
    // LarpMoreBetter loads plugins through VISE only, and offers to install it on its Mods tab.
    public bool NeedsVise { get { return Lmb && !HasVise; } }
    public string Shown { get { return Lmb ? Path.GetDirectoryName(Folder) : Folder; } }
    // With VISE the plugin goes with the other plugins; without it, the launcher's own "native mods" folder loads it.
    public string Wanted { get { return Path.Combine(Folder, HasVise || Lmb ? "plugins" : "mods", Installer.FileName); } }
    public IEnumerable<string> Places {
        get {
            yield return Path.Combine(Folder, "plugins", Installer.FileName);
            yield return Path.Combine(Folder, "mods", Installer.FileName);
        }
    }
    public string Installed { get { foreach (string p in Places) if (File.Exists(p)) return p; return null; } }
    public bool UpToDate { get { string p = Installed; return p != null && p.Equals(Wanted, StringComparison.OrdinalIgnoreCase) && Installer.Hash(File.ReadAllBytes(p)) == Installer.Hash(Installer.Plugin); } }
    public bool GameRunning {
        get {
            foreach (string n in Programs)
                foreach (Process p in Process.GetProcessesByName(n))
                    using (p) try { if (Path.GetDirectoryName(p.MainModule.FileName).Equals(Folder, StringComparison.OrdinalIgnoreCase)) return true; } catch (Exception) { return true; }
            return false;
        }
    }
}

static class Installer {
    public const string FileName = "ForceInput.asi";
    static byte[] plugin;
    public static byte[] Plugin {
        get {
            if (plugin == null)
                using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(FileName)) { plugin = new byte[s.Length]; int n = 0; while (n < plugin.Length) n += s.Read(plugin, n, plugin.Length - n); }
            return plugin;
        }
    }
    public static string Hash(byte[] b) { using (var h = SHA256.Create()) return BitConverter.ToString(h.ComputeHash(b)); }
    static void CheckClosed(Target t) {
        if (t.GameRunning) throw new Exception(Tr.T("Close the game first, then try again.", "Ferme d'abord le jeu, puis réessaie.", "Cierra primero el juego y vuelve a intentarlo."));
    }
    public static void Install(Target t) {
        CheckClosed(t);
        if (t.NeedsVise) throw new Exception(Tr.T("install VISE first, on the launcher's Mods tab.", "installe d'abord VISE, dans l'onglet Mods du launcher.", "instala primero VISE, en la pestaña Mods del launcher."));
        Directory.CreateDirectory(Path.GetDirectoryName(t.Wanted));
        string temp = t.Wanted + ".new";
        File.WriteAllBytes(temp, Plugin);
        if (File.Exists(t.Wanted)) File.Delete(t.Wanted);
        File.Move(temp, t.Wanted);
        foreach (string p in t.Places) if (!p.Equals(t.Wanted, StringComparison.OrdinalIgnoreCase) && File.Exists(p)) File.Delete(p);
        if (!t.UpToDate) throw new Exception(Tr.T("The file could not be checked after copying.", "Le fichier n'a pas pu être vérifié après la copie.", "No se pudo comprobar el archivo tras copiarlo."));
    }
    public static void Remove(Target t) {
        CheckClosed(t);
        foreach (string p in t.Places) {
            if (File.Exists(p)) File.Delete(p);
            string own = Path.ChangeExtension(p, null);  // its own folder: settings, log, and the pages that come in the zip
            foreach (string f in new[] { "ForceInput.ini", "ForceInput.log", "README.md", "README.fr.md", "CHANGELOG.md", "LICENSE", "THIRD-PARTY-NOTICES.md" }) if (File.Exists(Path.Combine(own, f))) File.Delete(Path.Combine(own, f));
            if (Directory.Exists(own) && Directory.GetFileSystemEntries(own).Length == 0) Directory.Delete(own);
        }
    }

    public static List<Target> Find() {
        var found = new List<Target>();
        Action<string> add = f => {
            Target t = Target.FromFolder(f);
            if (t != null && !found.Exists(x => x.Folder.Equals(t.Folder, StringComparison.OrdinalIgnoreCase))) found.Add(t);
        };
        string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        // beside or above this program, then what the launcher itself remembers, then the usual places
        add(AppDomain.CurrentDomain.BaseDirectory);
        add(Path.Combine(local, "VODKA"));
        try {
            string cfg = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "app.skuza.vodka", "launcher-config.json");
            if (File.Exists(cfg)) foreach (Match m in Regex.Matches(File.ReadAllText(cfg), "\"larpExe\"\\s*:\\s*\"([^\"]+)\"")) add(Path.GetDirectoryName(m.Groups[1].Value.Replace("\\\\", "\\")));
        } catch (Exception) { }
        foreach (string n in new[] { "vodka-launcher", "vodka-continued-launcher", "larp-launcher", "vodka", "vodka-continued", "larp", "larp-znver5" })
            foreach (Process p in Process.GetProcessesByName(n)) using (p) try { add(Path.GetDirectoryName(p.MainModule.FileName)); } catch (Exception) { }
        string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        var roots = new List<string> { local, Path.Combine(home, "Downloads"), Environment.GetFolderPath(Environment.SpecialFolder.Desktop), Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), Path.Combine(home, "Games") };
        foreach (DriveInfo d in DriveInfo.GetDrives()) {
            try { if (d.DriveType != DriveType.Fixed || !d.IsReady) continue; } catch (Exception) { continue; }
            roots.Add(d.RootDirectory.FullName);
            foreach (string g in new[] { "Games", "Jeux", "Juegos", "Program Files" }) roots.Add(Path.Combine(d.RootDirectory.FullName, g));
        }
        foreach (string r in roots) {
            try {
                foreach (string f in Directory.GetDirectories(r)) {
                    add(f);
                    string n = Path.GetFileName(f);
                    if (n.IndexOf("vodka", StringComparison.OrdinalIgnoreCase) >= 0 || n.IndexOf("larp", StringComparison.OrdinalIgnoreCase) >= 0)
                        try { foreach (string g in Directory.GetDirectories(f)) add(g); } catch (Exception) { }
                }
            } catch (Exception) { }
        }
        return found;
    }
}

// A plain Windows window: a list and a few buttons.
class SetupForm : Form {
    readonly List<Target> targets;
    readonly ListView list = new ListView();
    readonly Label message = new Label();
    readonly Button install = new Button(), remove = new Button();
    readonly float s;
    int U(float v) { return (int)Math.Round(v * s); }

    Button Place(Button b, string text, int x, int y, int w, EventHandler click) {
        b.Text = text; b.Bounds = new Rectangle(U(x), U(y), U(w), U(29)); b.UseVisualStyleBackColor = true; b.Click += click;
        Controls.Add(b);
        return b;
    }

    public SetupForm(List<Target> found) {
        targets = found;
        using (Graphics g = Graphics.FromHwnd(IntPtr.Zero)) s = g.DpiX / 96f;
        AutoScaleMode = AutoScaleMode.None;
        Font = new Font("Segoe UI", 12f * s, GraphicsUnit.Pixel);
        Text = "ForceInput " + Assembly.GetExecutingAssembly().GetName().Version.ToString(3);
        FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen;
        ClientSize = new Size(U(640), U(312)); AllowDrop = true;

        Controls.Add(new Label { Text = Tr.T("Choose where to install ForceInput. Close the game first.", "Choisis où installer ForceInput. Ferme d'abord le jeu.", "Elige dónde instalar ForceInput. Cierra primero el juego."), Bounds = new Rectangle(U(12), U(12), U(616), U(20)) });
        list.Bounds = new Rectangle(U(12), U(36), U(616), U(160));
        list.View = View.Details; list.CheckBoxes = true; list.FullRowSelect = true; list.HeaderStyle = ColumnHeaderStyle.Nonclickable; list.ShowItemToolTips = true;
        list.Columns.Add("Launcher", U(140)); list.Columns.Add(Tr.T("Status", "État", "Estado"), U(130)); list.Columns.Add(Tr.T("Folder", "Dossier", "Carpeta"), U(324));
        list.ItemChecked += delegate { Buttons(); };
        Controls.Add(list);
        message.Bounds = new Rectangle(U(12), U(204), U(616), U(36));
        message.Text = Tr.T("In the game, press F3 to open the menu.", "Dans le jeu, appuie sur F3 pour ouvrir le menu.", "En el juego, pulsa F3 para abrir el menú.");
        Controls.Add(message);

        Place(install, Tr.T("Install", "Installer", "Instalar"), 12, 244, 110, delegate { Do(true); });
        Place(remove, Tr.T("Remove", "Retirer", "Quitar"), 128, 244, 110, delegate { Do(false); });
        Place(new Button(), Tr.T("Add a folder...", "Ajouter un dossier...", "Añadir carpeta..."), 244, 244, 150, delegate {
            using (var d = new FolderBrowserDialog { Description = Tr.T("Folder that contains vodka.exe, vodka-continued.exe or larp-launcher.exe", "Dossier qui contient vodka.exe, vodka-continued.exe ou larp-launcher.exe", "Carpeta que contiene vodka.exe, vodka-continued.exe o larp-launcher.exe"), ShowNewFolderButton = false })
                if (d.ShowDialog(this) == DialogResult.OK) Add(d.SelectedPath);
        });
        Place(new Button(), Tr.T("My presets", "Mes presets", "Mis presets"), 400, 244, 112, delegate {
            try {
                string f = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "ForceInput", "Presets");
                Directory.CreateDirectory(f);
                Process.Start("explorer.exe", "\"" + f + "\"");
            } catch (Exception x) { message.Text = x.Message; }
        });
        CancelButton = Place(new Button(), Tr.T("Close", "Fermer", "Cerrar"), 518, 244, 110, delegate { Close(); });
        Controls.Add(new Label { Text = Tr.T("Nothing is installed in Windows: one file is copied into the launcher's folder.", "Rien n'est installé dans Windows : un fichier est copié dans le dossier du launcher.", "No se instala nada en Windows: se copia un archivo en la carpeta del launcher."), ForeColor = SystemColors.GrayText, Bounds = new Rectangle(U(12), U(284), U(616), U(20)) });

        DragEnter += (o, e) => e.Effect = e.Data.GetDataPresent(DataFormats.FileDrop) ? DragDropEffects.Copy : DragDropEffects.None;
        DragDrop += (o, e) => { foreach (string p in (string[])e.Data.GetData(DataFormats.FileDrop)) Add(Directory.Exists(p) ? p : Path.GetDirectoryName(p)); };
        Rows(null);
    }
    void Buttons() {
        install.Enabled = list.CheckedItems.Count > 0;
        bool any = false;
        foreach (ListViewItem i in list.CheckedItems) any |= ((Target)i.Tag).Installed != null;
        remove.Enabled = any;
    }
    void Add(string folder) {
        Target t = Target.FromFolder(folder, true);
        if (t == null) { message.Text = Tr.T("No launcher in that folder (vodka.exe, vodka-continued.exe or larp-launcher.exe).", "Pas de launcher dans ce dossier (vodka.exe, vodka-continued.exe ou larp-launcher.exe).", "No hay ningún launcher en esa carpeta (vodka.exe, vodka-continued.exe o larp-launcher.exe)."); return; }
        if (!targets.Exists(x => x.Folder.Equals(t.Folder, StringComparison.OrdinalIgnoreCase))) targets.Add(t);
        Rows(t.Folder);
    }
    void Do(bool add) {
        var done = new List<string>(); var failed = new List<string>();
        foreach (ListViewItem i in list.CheckedItems) {
            var t = (Target)i.Tag;
            try { if (add) Installer.Install(t); else Installer.Remove(t); done.Add(t.Name); }
            catch (Exception x) { failed.Add(t.Name + ": " + x.Message); }
        }
        string text = "";
        if (done.Count > 0) text = (add ? Tr.T("Installed: ", "Installé : ", "Instalado: ") : Tr.T("Removed: ", "Retiré : ", "Quitado: ")) + string.Join(", ", done.ToArray())
            + (add ? Tr.T(". Start the game and press F3.", ". Lance le jeu et appuie sur F3.", ". Inicia el juego y pulsa F3.") : Tr.T(". Your presets are kept.", ". Tes presets sont gardés.", ". Tus presets se conservan."));
        if (failed.Count > 0) text += (text == "" ? "" : "\n") + string.Join("  ", failed.ToArray());
        message.Text = text;
        Rows("");
    }
    // check: a folder to tick; "" keeps what is ticked; null is the first time
    void Rows(string check) {
        var ticked = new List<string>();
        foreach (ListViewItem i in list.CheckedItems) ticked.Add(((Target)i.Tag).Folder);
        list.Items.Clear();
        foreach (Target t in targets) {
            string at = t.Installed;
            string state = at == null ? t.NeedsVise ? Tr.T("Needs VISE", "Il faut VISE", "Falta VISE") : Tr.T("Not installed", "Pas installé", "No instalado") : t.UpToDate ? Tr.T("Installed", "Installé", "Instalado") : Tr.T("Older version", "Ancienne version", "Versión anterior");
            var i = new ListViewItem(new[] { t.Name, state, t.Shown }) { Tag = t, ToolTipText = t.Shown };
            i.Checked = check == null ? targets.Count == 1 || at != null : ticked.Contains(t.Folder) || t.Folder == check;
            list.Items.Add(i);
        }
        if (targets.Count == 0) message.Text = Tr.T("No launcher found. Add its folder, or drop it on this window.", "Aucun launcher trouvé. Ajoute son dossier, ou glisse-le sur cette fenêtre.", "No se encontró ningún launcher. Añade su carpeta o arrástrala a esta ventana.");
        Buttons();
    }
}
static class Program {
    [DllImport("kernel32.dll")] static extern bool AttachConsole(int pid);
    [STAThread]
    static int Main(string[] a) {
        if (a.Length > 0) {
            AttachConsole(-1);
            try {
                if (a[0] == "--list") { foreach (Target t in Installer.Find()) Console.WriteLine("{0} | {1} | {2}", t.Name, t.Shown, t.Installed == null ? t.NeedsVise ? "needs VISE" : "not installed" : t.UpToDate ? "installed" : "older version"); return 0; }
                if (a.Length > 1 && (a[0] == "--install" || a[0] == "--uninstall")) {
                    Target t = Target.FromFolder(a[1], true);
                    if (t == null) { Console.WriteLine("No launcher in this folder."); return 2; }
                    if (a[0] == "--install") Installer.Install(t); else Installer.Remove(t);
                    Console.WriteLine("Done: " + (t.Installed ?? "removed"));
                    return 0;
                }
                if (a.Length > 1 && a[0] == "--picture") {  // for docs/, with made-up folders
                    Application.EnableVisualStyles();
                    var demo = new List<Target> { new Target { Folder = @"C:\Users\you\AppData\Local\VODKA", Name = "VODKA" }, new Target { Folder = @"C:\Games\VodkaContinued", Name = "Vodka Continued" }, new Target { Folder = @"C:\Games\LarpMoreBetter\bin", Name = "LarpMoreBetter", Lmb = true } };
                    using (var f = new SetupForm(demo)) { f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000); f.ShowInTaskbar = false; f.Show(); Application.DoEvents();
                        using (var b = new Bitmap(f.Width, f.Height)) { f.DrawToBitmap(b, new Rectangle(0, 0, f.Width, f.Height)); b.Save(a[1]); } }
                    return 0;
                }
            } catch (Exception x) { Console.WriteLine(x.Message); return 1; }
            Console.WriteLine("ForceInput-Setup.exe [--list | --install <folder> | --uninstall <folder>]");
            return 2;
        }
        Application.EnableVisualStyles();
        Application.Run(new SetupForm(Installer.Find()));
        return 0;
    }
}
