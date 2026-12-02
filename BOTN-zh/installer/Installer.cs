using System;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Diagnostics;
using System.Windows.Forms;
using Microsoft.Win32;
using System.Text;
using System.Text.RegularExpressions;

namespace ObfZhInstaller
{
    public class MainForm : Form
    {
        private const string ExpectedVersion = "0.761.13";
        private const string SubPath = @"OBF\Binaries\Win64";
        private static readonly string[] PayloadNames = { "xinput1_3.dll", "obf_zh_dict.txt", "obf_font.ttf" };
        private static readonly System.Collections.Generic.Dictionary<string, string> KnownBuilds =
            new System.Collections.Generic.Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
            {
                { "8321F7108C45164DBF24CD2CA9BA2B25715DE86339ADF3BFEF61E9B7F9932597", "0.761.13" }
            };

        private TextBox txtPath;
        private Button btnBrowse;
        private Button btnInstall;
        private Button btnUninstall;
        private TextBox txtLog;
        private Label lblVersion;
        private bool silentMode = false;

        public MainForm()
        {
            Text = "Breeders of the Nephelym 汉化安装器 v1.1";
            ClientSize = new Size(660, 440);
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Microsoft YaHei", 9f);

            Label lblTitle = new Label();
            lblTitle.Text = "Breeders of the Nephelym 简体中文汉化";
            lblTitle.Font = new Font("Microsoft YaHei", 14f, FontStyle.Bold);
            lblTitle.SetBounds(20, 15, 620, 32);
            Controls.Add(lblTitle);

            Label lblSub = new Label();
            lblSub.Text = "适配版本：" + ExpectedVersion + "（Steam appid 1161770）";
            lblSub.ForeColor = Color.DimGray;
            lblSub.SetBounds(22, 50, 620, 20);
            Controls.Add(lblSub);

            Label lblPath = new Label();
            lblPath.Text = "游戏目录：";
            lblPath.SetBounds(20, 85, 80, 22);
            Controls.Add(lblPath);

            txtPath = new TextBox();
            txtPath.SetBounds(100, 82, 450, 24);
            Controls.Add(txtPath);

            btnBrowse = new Button();
            btnBrowse.Text = "浏览...";
            btnBrowse.SetBounds(560, 81, 80, 26);
            btnBrowse.Click += new EventHandler(btnBrowse_Click);
            Controls.Add(btnBrowse);

            lblVersion = new Label();
            lblVersion.Text = "未检测";
            lblVersion.SetBounds(100, 112, 540, 20);
            Controls.Add(lblVersion);

            btnInstall = new Button();
            btnInstall.Text = "安装汉化";
            btnInstall.SetBounds(100, 145, 150, 36);
            btnInstall.Click += new EventHandler(delegate(object s, EventArgs e) { DoInstall(true); });
            Controls.Add(btnInstall);

            btnUninstall = new Button();
            btnUninstall.Text = "卸载汉化";
            btnUninstall.SetBounds(270, 145, 150, 36);
            btnUninstall.Click += new EventHandler(delegate(object s, EventArgs e) { DoUninstall(true); });
            Controls.Add(btnUninstall);

            Button btnClose = new Button();
            btnClose.Text = "退出";
            btnClose.SetBounds(440, 145, 90, 36);
            btnClose.Click += new EventHandler(delegate(object s, EventArgs e) { Close(); });
            Controls.Add(btnClose);

            txtLog = new TextBox();
            txtLog.Multiline = true;
            txtLog.ScrollBars = ScrollBars.Vertical;
            txtLog.ReadOnly = true;
            txtLog.SetBounds(20, 195, 620, 225);
            txtLog.BackColor = Color.White;
            Controls.Add(txtLog);

            string detected = DetectGamePath();
            if (detected != null)
            {
                txtPath.Text = detected;
                Log("自动检测到游戏目录：" + detected);
            }
            CheckVersion();

            string[] args = Environment.GetCommandLineArgs();
            for (int i = 1; i < args.Length; i++)
            {
                if (args[i] == "--silent") silentMode = true;
                if (args[i] == "--path" && i + 1 < args.Length) SetPath(args[i + 1]);
            }
        }

        private void Log(string s)
        {
            txtLog.AppendText(s + "\r\n");
            txtLog.SelectionStart = txtLog.TextLength;
            txtLog.ScrollToCaret();
            try
            {
                string line = DateTime.Now.ToString("HH:mm:ss") + "  " + s + "\r\n";
                File.AppendAllText(Path.Combine(Path.GetTempPath(), "obf_zh_install.log"), line);
            }
            catch (Exception) { }
            try
            {
                string line2 = DateTime.Now.ToString("HH:mm:ss") + "  " + s + "\r\n";
                string dir = Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location);
                File.AppendAllText(Path.Combine(dir, "install.log"), line2);
            }
            catch (Exception) { }
        }

        // ---------- 游戏目录探测 ----------

        private static string[] SteamRoots()
        {
            System.Collections.Generic.List<string> list = new System.Collections.Generic.List<string>();
            string[] regPaths = {
                @"SOFTWARE\WOW6432Node\Valve\Steam",
                @"SOFTWARE\Valve\Steam"
            };
            foreach (string rp in regPaths)
            {
                try
                {
                    RegistryKey k = Registry.LocalMachine.OpenSubKey(rp);
                    if (k != null)
                    {
                        object v = k.GetValue("InstallPath");
                        if (v != null && !string.IsNullOrEmpty(v.ToString())) list.Add(v.ToString());
                    }
                }
                catch (Exception) { }
            }
            try
            {
                RegistryKey k2 = Registry.CurrentUser.OpenSubKey(@"Software\Valve\Steam");
                if (k2 != null)
                {
                    object v = k2.GetValue("SteamPath");
                    if (v != null && !string.IsNullOrEmpty(v.ToString())) list.Add(v.ToString().Replace('/', '\\'));
                }
            }
            catch (Exception) { }
            string[] extra = { @"C:\Program Files (x86)\Steam", @"C:\Program Files\Steam",
                               @"D:\steam", @"D:\Steam", @"D:\SteamLibrary", @"E:\SteamLibrary", @"E:\Steam", @"F:\Steam" };
            list.AddRange(extra);
            return list.ToArray();
        }

        private static string FromManifest(string steamRoot)
        {
            try
            {
                string manifest = Path.Combine(steamRoot, "steamapps", "appmanifest_1161770.acf");
                if (!File.Exists(manifest)) return null;
                string text = File.ReadAllText(manifest, Encoding.UTF8);
                Match m = Regex.Match(text, "\"installdir\"\\s*\"([^\"]+)\"");
                if (!m.Success) return null;
                string folder = m.Groups[1].Value.Trim();
                if (folder.Length == 0) return null;
                string full = Path.Combine(steamRoot, "steamapps", "common", folder);
                return Directory.Exists(full) ? full : null;
            }
            catch (Exception) { return null; }
        }

        private static string DetectGamePath()
        {
            foreach (string root in SteamRoots())
            {
                if (string.IsNullOrEmpty(root)) continue;
                try
                {
                    string fromMf = FromManifest(root);
                    if (fromMf != null) return fromMf;
                    string guess = Path.Combine(root, "steamapps", "common", "Breeders of the Nephelym");
                    if (Directory.Exists(guess)) return guess;
                }
                catch (Exception) { }
            }
            // 兜底：扫描各盘符常见路径
            foreach (string drive in new string[] { "C:", "D:", "E:", "F:", "G:" })
            {
                try
                {
                    foreach (string mid in new string[] { "steam", "Steam", "SteamLibrary" })
                    {
                        string guess = Path.Combine(drive + "\\", mid, "steamapps", "common", "Breeders of the Nephelym");
                        if (Directory.Exists(guess)) return guess;
                    }
                }
                catch (Exception) { }
            }
            return null;
        }

        private string GameRoot()
        {
            string p = txtPath.Text.Trim().Trim('"');
            if (p.Length == 0) return null;
            string low = p.ToLower();
            if (low.EndsWith(@"\obf\binaries\win64"))
                return Directory.GetParent(Directory.GetParent(p).FullName).FullName;
            if (low.EndsWith(@"\obf\binaries"))
                return Directory.GetParent(Directory.GetParent(p).FullName).FullName;
            if (low.EndsWith(@"\obf"))
                return Directory.GetParent(p).FullName;
            return p;
        }

        private string Win64Dir()
        {
            string root = GameRoot();
            if (root == null) return null;
            return Path.Combine(root, SubPath);
        }

        public void SetPath(string p)
        {
            txtPath.Text = p;
            CheckVersion();
        }

        // ---------- 版本 ----------

        private static string HashFile(string path)
        {
            try
            {
                using (System.Security.Cryptography.SHA256 sha = System.Security.Cryptography.SHA256.Create())
                using (FileStream fs = File.OpenRead(path))
                {
                    byte[] h = sha.ComputeHash(fs);
                    System.Text.StringBuilder sb = new System.Text.StringBuilder();
                    foreach (byte b in h) sb.Append(b.ToString("X2"));
                    return sb.ToString();
                }
            }
            catch (Exception) { return null; }
        }

        private static string DetectBuildVersion(string exe)
        {
            string h = HashFile(exe);
            if (h != null && KnownBuilds.ContainsKey(h)) return KnownBuilds[h];
            return null;
        }

        private void CheckVersion()
        {
            try
            {
                string win64 = Win64Dir();
                if (win64 == null) return;
                string exe = Path.Combine(win64, "OBF-Win64-Shipping.exe");
                if (!File.Exists(exe))
                {
                    lblVersion.Text = "⚠ 未找到 OBF-Win64-Shipping.exe，请确认目录";
                    lblVersion.ForeColor = Color.Firebrick;
                    return;
                }
                string ver = DetectBuildVersion(exe);
                if (ver != null)
                {
                    lblVersion.Text = "检测到游戏版本：" + ver + "（预期 " + ExpectedVersion + "）";
                    lblVersion.ForeColor = Color.SeaGreen;
                }
                else
                {
                    lblVersion.Text = "版本未知（可能不是 " + ExpectedVersion + "），请自行确认";
                    lblVersion.ForeColor = Color.DarkOrange;
                }
            }
            catch (Exception ex)
            {
                lblVersion.Text = "版本检测失败：" + ex.Message;
                lblVersion.ForeColor = Color.Firebrick;
            }
        }

        private void btnBrowse_Click(object sender, EventArgs e)
        {
            FolderBrowserDialog d = new FolderBrowserDialog();
            d.Description = "选择 Breeders of the Nephelym 游戏根目录（含 OBF 文件夹的那一层）";
            if (d.ShowDialog() == DialogResult.OK) SetPath(d.SelectedPath);
        }

        private bool ConfirmVersion()
        {
            string win64 = Win64Dir();
            if (win64 == null) { if (!silentMode) MessageBox.Show("请先选择游戏目录。"); return false; }
            string exe = Path.Combine(win64, "OBF-Win64-Shipping.exe");
            if (!File.Exists(exe))
            {
                if (!silentMode)
                    MessageBox.Show("目录里找不到 OBF-Win64-Shipping.exe，请重新选择游戏目录。", "路径错误", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return false;
            }
            string ver = DetectBuildVersion(exe);
            if (ver == null || !ver.StartsWith(ExpectedVersion))
            {
                if (silentMode) return true;
                string shown = ver == null ? "无法识别（可能不是 0.761.13）" : ver;
                DialogResult r = MessageBox.Show(
                    "当前游戏版本：" + shown + "\r\n本汉化适配版本：" + ExpectedVersion + "\r\n\r\n版本不一致可能导致汉化异常或游戏崩溃。\r\n是否仍要继续安装？",
                    "版本不匹配", MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2);
                return r == DialogResult.Yes;
            }
            return true;
        }

        private void RelaunchElevated(bool uninstall)
        {
            try
            {
                ProcessStartInfo psi = new ProcessStartInfo();
                psi.FileName = Assembly.GetExecutingAssembly().Location;
                psi.Verb = "runas";
                psi.Arguments = (uninstall ? "--uninstall " : "") + "--path \"" + txtPath.Text.Trim() + "\"";
                Process.Start(psi);
                Application.Exit();
            }
            catch (Exception ex)
            {
                MessageBox.Show("提权启动失败：" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        public bool DoInstall(bool interactive) { return DoInstall(interactive, null); }
        public bool DoInstall(bool interactive, string overrideWin64)
        {
            string win64 = overrideWin64 != null ? overrideWin64 : Win64Dir();
            if (win64 == null) { if (interactive) MessageBox.Show("请先选择游戏目录。"); return false; }
            if (!ConfirmVersion()) return false;
            try
            {
                Log("=== 开始安装 ===");
                string backup = Path.Combine(win64, ".obf_zh_backup");
                Directory.CreateDirectory(backup);

                string targetDll = Path.Combine(win64, "xinput1_3.dll");
                string origDll = Path.Combine(win64, "xinput1_3_orig.dll");
                if (File.Exists(targetDll) && !File.Exists(origDll))
                {
                    File.Copy(targetDll, origDll, true);
                    Log("已备份原 xinput1_3.dll → xinput1_3_orig.dll");
                }
                if (File.Exists(targetDll)) File.Copy(targetDll, Path.Combine(backup, "xinput1_3.dll"), true);
                if (File.Exists(Path.Combine(win64, "obf_zh_dict.txt")))
                    File.Copy(Path.Combine(win64, "obf_zh_dict.txt"), Path.Combine(backup, "obf_zh_dict.txt"), true);
                if (File.Exists(Path.Combine(win64, "obf_font.ttf")))
                    File.Copy(Path.Combine(win64, "obf_font.ttf"), Path.Combine(backup, "obf_font.ttf"), true);

                Assembly asm = Assembly.GetExecutingAssembly();
                Stream zs = asm.GetManifestResourceStream("payload.zip");
                if (zs == null)
                {
                    string names = string.Join(", ", asm.GetManifestResourceNames());
                    Log("❌ 内置资源缺失，现有资源: " + names);
                    return false;
                }
                string tmpZip = Path.Combine(win64, ".obf_zh_payload.zip");
                using (FileStream fs = new FileStream(tmpZip, FileMode.Create, FileAccess.Write)) { zs.CopyTo(fs); }
                zs.Close();
                string tmpDir = Path.Combine(win64, ".obf_zh_payload");
                if (Directory.Exists(tmpDir)) Directory.Delete(tmpDir, true);
                ZipFile.ExtractToDirectory(tmpZip, tmpDir);
                foreach (string name in PayloadNames)
                {
                    string src = Path.Combine(tmpDir, name);
                    if (!File.Exists(src)) { Log("缺少文件：" + name); continue; }
                    File.Copy(src, Path.Combine(win64, name), true);
                    Log("已写入：" + name);
                }
                try { File.Delete(tmpZip); Directory.Delete(tmpDir, true); } catch (Exception) { }
                File.WriteAllText(Path.Combine(win64, ".obf_zh_installed"), ExpectedVersion);
                string self = Assembly.GetExecutingAssembly().Location;
                File.Copy(self, Path.Combine(win64, "卸载汉化.exe"), true);
                Log("已放置卸载程序：卸载汉化.exe");
                Log("=== 安装完成，启动游戏即可生效 ===");
                if (interactive)
                    MessageBox.Show("汉化安装完成！\r\n\r\n直接启动游戏即可。\r\n如需卸载：运行游戏目录下的「卸载汉化.exe」。",
                        "安装成功", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return true;
            }
            catch (UnauthorizedAccessException ex)
            {
                Log("⚠ 权限不足：" + ex.Message);
                if (interactive)
                {
                    DialogResult r = MessageBox.Show(
                        "写入游戏目录失败（权限不足）。\r\n是否以管理员身份重试？\r\n\r\n" + ex.Message,
                        "需要管理员权限", MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                    if (r == DialogResult.Yes) RelaunchElevated(false);
                }
                return false;
            }
            catch (Exception ex)
            {
                Log("❌ 错误：" + ex.Message);
                if (interactive) MessageBox.Show("安装失败：\r\n" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return false;
            }
        }

        public bool DoUninstall(bool interactive) { return DoUninstall(interactive, null); }
        public bool DoUninstall(bool interactive, string overrideWin64)
        {
            string win64 = overrideWin64 != null ? overrideWin64 : Win64Dir();
            if (win64 == null) { if (interactive) MessageBox.Show("请先选择游戏目录。"); return false; }
            if (interactive && MessageBox.Show("确定要卸载汉化并恢复原版吗？", "确认卸载", MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
                return false;
            try
            {
                Log("=== 开始卸载 ===");
                string origDll = Path.Combine(win64, "xinput1_3_orig.dll");
                string targetDll = Path.Combine(win64, "xinput1_3.dll");
                string[] remove = { "obf_zh_dict.txt", "obf_font.ttf", ".obf_zh_installed" };
                foreach (string f in remove)
                {
                    string p = Path.Combine(win64, f);
                    if (File.Exists(p)) { File.Delete(p); Log("已删除：" + f); }
                }
                if (File.Exists(origDll))
                {
                    File.Copy(origDll, targetDll, true);
                    File.Delete(origDll);
                    Log("已恢复原版 xinput1_3.dll");
                }
                else Log("⚠ 未找到备份 xinput1_3_orig.dll，可能需要 Steam 校验文件");
                string uninst = Path.Combine(win64, "卸载汉化.exe");
                if (File.Exists(uninst))
                {
                    try { File.Delete(uninst); } catch (Exception) { Log("卸载程序自身稍后删除"); }
                }
                string bk = Path.Combine(win64, ".obf_zh_backup");
                if (Directory.Exists(bk)) Directory.Delete(bk, true);
                Log("=== 卸载完成 ===");
                if (interactive)
                    MessageBox.Show("汉化已卸载，游戏恢复原版。", "卸载完成", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return true;
            }
            catch (UnauthorizedAccessException ex)
            {
                Log("⚠ 权限不足：" + ex.Message);
                if (interactive)
                {
                    DialogResult r = MessageBox.Show(
                        "删除/恢复文件失败（权限不足）。\r\n是否以管理员身份重试？\r\n\r\n" + ex.Message,
                        "需要管理员权限", MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                    if (r == DialogResult.Yes) RelaunchElevated(true);
                }
                return false;
            }
            catch (Exception ex)
            {
                Log("❌ 错误：" + ex.Message);
                if (interactive)
                    MessageBox.Show("卸载失败：\r\n" + ex.Message + "\r\n\r\n请确认游戏未在运行。", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return false;
            }
        }

        [STAThread]
        static void Main(string[] args)
        {
            Application.EnableVisualStyles();
            bool silent = false, uninstall = false;
            string path = null;
            for (int i = 0; i < args.Length; i++)
            {
                if (args[i] == "--silent") silent = true;
                if (args[i] == "--uninstall") uninstall = true;
                if (args[i] == "--path" && i + 1 < args.Length) path = args[i + 1];
            }
            MainForm f = new MainForm();
            for (int i = 0; i < args.Length; i++)
            {
                if (args[i] == "--detect")
                {
                    string d = DetectGamePath();
                    try
                    {
                        File.AppendAllText(Path.Combine(Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location), "detect.log"),
                            "detected: " + (d == null ? "(null)" : d) + "\r\n");
                    }
                    catch (Exception) { }
                    Environment.Exit(d == null ? 1 : 0);
                }
            }
            if (silent)
            {
                string win64 = path == null ? null : Path.Combine(path, SubPath);
                bool ok = uninstall ? f.DoUninstall(false, win64) : f.DoInstall(false, win64);
                Environment.Exit(ok ? 0 : 1);
            }
            Application.Run(f);
        }
    }
}
