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
[assembly: AssemblyVersion("2.0.0.0")]

static class Tr {
    static readonly int L = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "fr" ? 1 : CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "es" ? 2 : 0;
    public static string T(string en, string fr, string es) { return L == 1 ? fr : L == 2 ? es : en; }
}

// A launcher's folder: the one with the program that runs the game. VISE, the mod loader, sits beside that program
// whatever the launcher is, so its vise_core.dll is what we look for. Names are only there to be shown.
class Target {
    public string Folder, Name, Shown;
    public bool NativeMods;  // loads .asi files from its own "mods" folder, without VISE

    static readonly string[,] Known = {
        { "vodka-continued.exe", "Vodka Continued" }, { "vodka-znver5.exe", "VODKA RDNA" }, { "vodka.exe", "VODKA" },
        { "larp.exe", "Larp" }, { "larp-znver5.exe", "Larp" }, { "victory.exe", "Victory" }, { "victory-amd.exe", "Victory" },
    };
    static bool Has(string folder, string file) { return File.Exists(Path.Combine(folder, file)); }

    // byHand: chosen by the user. Otherwise a folder with VISE also needs a program in it, or backups would be listed.
    public static Target FromFolder(string folder, bool byHand = false) {
        if (string.IsNullOrEmpty(folder)) return null;
        try {
            folder = Path.GetFullPath(folder).TrimEnd('\\');
            return Read(folder, byHand) ?? Read(Path.Combine(folder, "bin"), byHand);
        } catch (Exception) { return null; }
    }
    static Target Read(string folder, bool byHand) {
        if (!Directory.Exists(folder)) return null;
        string name = null, program = null;
        for (int i = 0; i < Known.GetLength(0) && name == null; i++)
            if (Has(folder, Known[i, 0])) { program = Known[i, 0]; name = Known[i, 1]; }
        if (name == null && !(Has(folder, "vise_core.dll") && (byHand || Directory.GetFiles(folder, "*.exe").Length > 0))) return null;

        string own = Path.GetFileName(folder), parent = Path.GetDirectoryName(folder);
        bool inside = parent != null && Path.GetFileName(parent) != "" && own.Equals("bin", StringComparison.OrdinalIgnoreCase);
        if (name == "Larp" && inside && Has(parent, "larp-launcher.exe")) name = "LarpMoreBetter";
        return new Target {
            Folder = folder, Shown = inside ? parent : folder,
            Name = name ?? (inside ? Path.GetFileName(parent) : own == "" ? folder : own),
            NativeMods = program != null && program.StartsWith("vodka")
        };
    }

    public bool HasVise { get { return Has(Folder, "vise_core.dll"); } }
    public bool NeedsVise { get { return !HasVise && !NativeMods; } }
    public string Wanted { get { return Path.Combine(Folder, HasVise || !NativeMods ? "plugins" : "mods", Installer.FileName); } }
    public IEnumerable<string> Places {
        get {
            yield return Path.Combine(Folder, "plugins", Installer.FileName);
            yield return Path.Combine(Folder, "mods", Installer.FileName);
        }
    }
    public string Installed { get { foreach (string p in Places) if (File.Exists(p)) return p; return null; } }
    public bool UpToDate { get { string p = Installed; return p != null && p.Equals(Wanted, StringComparison.OrdinalIgnoreCase) && Installer.Hash(File.ReadAllBytes(p)) == Installer.Hash(Installer.Plugin); } }
    // Any program running from that folder, except the launcher's own window.
    public bool GameRunning {
        get {
            foreach (Process p in Process.GetProcesses())
                using (p) {
                    if (p.ProcessName.IndexOf("launcher", StringComparison.OrdinalIgnoreCase) >= 0) continue;
                    string at = Installer.FolderOf(p);
                    if (at != null && at.Equals(Folder, StringComparison.OrdinalIgnoreCase)) return true;
                }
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
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool QueryFullProcessImageName(IntPtr process, int flags, System.Text.StringBuilder name, ref int size);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(int access, bool inherit, int id);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    // Where a running program is, or null. Asks for the least Windows can give, so no error with protected programs.
    public static string FolderOf(Process p) {
        IntPtr h = OpenProcess(0x1000, false, p.Id);  // PROCESS_QUERY_LIMITED_INFORMATION
        if (h == IntPtr.Zero) return null;
        try {
            var name = new System.Text.StringBuilder(1024); int size = name.Capacity;
            return QueryFullProcessImageName(h, 0, name, ref size) ? Path.GetDirectoryName(name.ToString()) : null;
        } finally { CloseHandle(h); }
    }
    public static string Hash(byte[] b) { using (var h = SHA256.Create()) return BitConverter.ToString(h.ComputeHash(b)); }
    static void CheckClosed(Target t) {
        if (t.GameRunning) throw new Exception(Tr.T("Close the game first, then try again.", "Ferme d'abord le jeu, puis réessaie.", "Cierra primero el juego y vuelve a intentarlo."));
    }
    public static void Install(Target t) {
        CheckClosed(t);
        if (t.NeedsVise) throw new Exception(Tr.T("VISE is missing. Install it in this launcher first, often on its Mods tab.", "il manque VISE. Installe-le d'abord dans ce launcher, souvent dans son onglet Mods.", "falta VISE. Instálalo primero en este launcher, a menudo en su pestaña Mods."));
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

    static string[] Folders(string folder) {
        try { return Array.FindAll(Directory.GetDirectories(folder), f => { string n = Path.GetFileName(f).ToLowerInvariant(); return !n.StartsWith("$") && !n.Contains("backup"); }); }
        catch (Exception) { return new string[0]; }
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
        // a launcher that is open is found wherever it is
        foreach (Process p in Process.GetProcesses()) using (p) add(FolderOf(p));
        string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        var roots = new List<string> { local, Path.Combine(home, "Downloads"), Environment.GetFolderPath(Environment.SpecialFolder.Desktop), Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), Path.Combine(home, "Games") };
        foreach (DriveInfo d in DriveInfo.GetDrives()) {
            try { if (d.DriveType != DriveType.Fixed || !d.IsReady) continue; } catch (Exception) { continue; }
            roots.Add(d.RootDirectory.FullName);
            foreach (string g in new[] { "Games", "Jeux", "Juegos", "Program Files" }) roots.Add(Path.Combine(d.RootDirectory.FullName, g));
        }
        foreach (string r in roots)
            foreach (string f in Folders(r)) { add(f); foreach (string g in Folders(f)) add(g); }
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
            using (var d = new FolderBrowserDialog { Description = Tr.T("The launcher's folder. With VISE, it is the one that contains vise_core.dll.", "Le dossier du launcher. Avec VISE, c'est celui qui contient vise_core.dll.", "La carpeta del launcher. Con VISE, es la que contiene vise_core.dll."), ShowNewFolderButton = false })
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
        if (t == null) { message.Text = Tr.T("Nothing to install into there. Install VISE in your launcher, then choose the folder that contains vise_core.dll.", "Rien où installer ici. Installe VISE dans ton launcher, puis choisis le dossier qui contient vise_core.dll.", "No hay dónde instalar aquí. Instala VISE en tu launcher y elige la carpeta que contiene vise_core.dll."); return; }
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
                    var demo = new List<Target>();
                    foreach (string[] d in new[] { new[] { "VODKA", @"C:\Users\you\AppData\Local\VODKA" }, new[] { "Vodka Continued", @"C:\Games\VodkaContinued" }, new[] { "LarpMoreBetter", @"C:\Games\LarpMoreBetter" }, new[] { "Victory", @"C:\Games\Victory" } })
                        demo.Add(new Target { Name = d[0], Folder = d[1], Shown = d[1], NativeMods = true });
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
