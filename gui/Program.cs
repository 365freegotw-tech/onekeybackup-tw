// OneKeyBackup TW WinForms frontend — keelungIT / MIT.
// .NET Framework 4.0 only. Engine files are immutable; invoke their tested entries.
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Json;
using System.Security.Principal;
using System.Text;
using System.Windows.Forms;
using System.Xml;
using Microsoft.Win32;

[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.0")]
[assembly: System.Reflection.AssemblyTitle("OneKeyBackup TW 視窗版")]
[assembly: System.Reflection.AssemblyVersion("0.1.0.0")]

namespace OneKeyBackupTW {
    [DataContract] public sealed class FrontRecord {
        [DataMember] public string Id;
        [DataMember] public string Name;
        [DataMember] public string Action;
        [DataMember] public int Index;
        [DataMember] public string QueuedUtc;
    }
    [DataContract] public sealed class EngineResult {
        [DataMember(Name="task_id")] public string Id;
        [DataMember(Name="status")] public string Status;
        [DataMember(Name="message")] public string Message;
        [DataMember(Name="time_taipei")] public string Time;
        [DataMember(Name="destructive_started")] public bool Destructive;
    }
    public sealed class Point {
        public int Index;
        public string Id, Name, Time, Size;
    }
    public sealed class Model {
        public string C, D, Estimate, State, Latest, Block;
        public bool Ready, Installed;
        public Color StateColor;
        public List<Point> Points = new List<Point>();
    }
    public static class App {
        public const string Store = @"D:\OneKeyBackup";
        public static readonly string Root = Directory.GetParent(AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\')).FullName;
        public static readonly bool XP = Environment.OSVersion.Version.Major < 6;
        public static readonly string Arch = Environment.Is64BitOperatingSystem ? "x64" : "x86";
        public static string ImagePath { get {return Path.Combine(Store,XP?@"images\system.wim":"images.wim");} }
        static readonly System.Drawing.Text.PrivateFontCollection fonts=new System.Drawing.Text.PrivateFontCollection();
        static FontFamily family;
        [DllImport("gdi32.dll",CharSet=CharSet.Unicode)] static extern int AddFontResourceEx(string file,uint flags,IntPtr reserved);
        public static Font UIFont(float size) {
            if(family==null) {
                string file=Path.Combine(Root,@"gui\ui-font.ttf");
                AddFontResourceEx(file,0x10,IntPtr.Zero);fonts.AddFontFile(file);family=fonts.Families[0];
            }
            return new Font(family,size,FontStyle.Regular,GraphicsUnit.Point);
        }
        public static DateTime TaipeiNow { get {return DateTime.UtcNow.AddHours(8);} }
        [STAThread] public static void Main() {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.ThreadException += delegate(object sender, System.Threading.ThreadExceptionEventArgs e) { Error("操作未完成，請按「重新整理」後再試。",e.Exception); };
            if (!new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator)) {
                try { Process.Start(new ProcessStartInfo(Path.Combine(Root,"OneKeyBackup.exe")) { UseShellExecute=true, Verb="runas" }); }
                catch { Notice("需要系統管理員權限才能安裝或排入備份。您可以重新開啟，或改用 OneKeyBackup.cmd。"); }
                return;
            }
            bool created;
            using(var mutex=new System.Threading.Mutex(true,"Local\\OneKeyBackupTW.GUI",out created)) {
                if(!created) { Notice("視窗版已經開啟，請從工作列切換到 OneKeyBackup TW。");return; }
                Application.Run(new MainForm());
            }
        }
        public static string Size(double bytes) {
            if(bytes<0 || double.IsNaN(bytes))return "無法讀取";
            if(bytes==0)return "沒有資料";
            if(bytes<1024)return bytes.ToString("N0")+" 位元組";
            if(bytes<1048576)return (bytes/1024).ToString("N1")+" KB";
            if(bytes<1073741824)return (bytes/1048576).ToString("N1")+" MB";
            return (bytes/1073741824).ToString("N1")+" GB";
        }
        public static T Read<T>(string path) {
            using(var stream=File.OpenRead(path))return (T)new DataContractJsonSerializer(typeof(T)).ReadObject(stream);
        }
        public static void Save<T>(string path,T value) {
            Directory.CreateDirectory(Path.GetDirectoryName(path));
            string tmp=path+".tmp";
            using(var stream=new FileStream(tmp,FileMode.Create,FileAccess.Write,FileShare.None)) {
                new DataContractJsonSerializer(typeof(T)).WriteObject(stream,value);stream.Flush(true);
            }
            if(File.Exists(path))File.Delete(path);
            File.Move(tmp,path);
        }
        public static string RecordPath(string id) {
            if(string.IsNullOrEmpty(id) || id.Length>64 || !System.Text.RegularExpressions.Regex.IsMatch(id,@"\A[a-zA-Z0-9_-]+\z"))throw new InvalidDataException();
            return Path.Combine(Store,@"manifests\gui-"+id+".json");
        }
        public static void Error(string friendly,Exception error) {
            try {
                string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"OneKeyBackupTW");
                Directory.CreateDirectory(dir);File.AppendAllText(Path.Combine(dir,"gui.log"),TaipeiNow.ToString("yyyy-MM-dd HH:mm:ss")+" +08:00 "+error+Environment.NewLine,Encoding.UTF8);
            } catch { }
            Notice(friendly);
        }
        public static DialogResult Notice(string message,bool confirmation=false,IWin32Window owner=null) {
            using(var form=new NoticeForm(message,confirmation))return owner==null?form.ShowDialog():form.ShowDialog(owner);
        }
        public static string Q(string s) { return "\""+s.Replace("\"","")+"\""; }
        // Child output is always captured: raw English diagnostics stay in the private log.
        public static byte[] Run(string exe,string args,string input,int timeout) {
            var info=new ProcessStartInfo(exe,args) { UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true,RedirectStandardInput=true,WorkingDirectory=Root };
            using(var process=Process.Start(info))using(var output=new MemoryStream()) {
                string stderr="";
                var outThread=new System.Threading.Thread(delegate() {process.StandardOutput.BaseStream.CopyTo(output);});
                var errThread=new System.Threading.Thread(delegate() {stderr=process.StandardError.ReadToEnd();});
                outThread.Start();errThread.Start();
                if(input!=null)process.StandardInput.Write(input);
                process.StandardInput.Close();
                if(!process.WaitForExit(timeout)) {try{process.Kill();}catch{} outThread.Join();errThread.Join();throw new IOException("Child process timed out");}
                outThread.Join();errThread.Join();
                if(process.ExitCode!=0)throw new IOException(exe+" exit="+process.ExitCode+" "+stderr+" "+Decode(output.ToArray()));
                return output.ToArray();
            }
        }
        public static string Decode(byte[] data) {
            if(data.Length>1 && data[0]==255 && data[1]==254)return Encoding.Unicode.GetString(data).Trim('\uFEFF','\0');
            if(data.Length>1 && data[1]==0)return Encoding.Unicode.GetString(data).Trim('\0');
            return Encoding.UTF8.GetString(data).Trim('\uFEFF','\0');
        }
        public static string PowerShell {
            get {
                // AnyCPU uses the native 64-bit PowerShell on x64, PS2 on Win7.
                return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),@"WindowsPowerShell\v1.0\powershell.exe");
            }
        }
        public static bool Installed { get {return XP?File.Exists(@"C:\grldr")&&File.Exists(Path.Combine(Store,@"boot\boot.ini.original")):File.Exists(Path.Combine(Store,"config.ini"));} }
        public static void Install() {
            if(XP) {
                Run(Environment.GetEnvironmentVariable("COMSPEC"),"/d /c call "+Q(Path.Combine(Root,@"xp\install.cmd")),"n\r\n",600000);
            } else {
                Run(PowerShell,"-NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+Q(Path.Combine(Root,"OneKeyBackup.ps1"))+" -Arch "+Arch+" -Action install",null,900000);
            }
            if(!XP && !Installed)throw new IOException("Installer did not create config.ini");
            InstallFrontend();
        }
        static void CopyTree(string source,string dest) {
            Directory.CreateDirectory(dest);
            foreach(string file in Directory.GetFiles(source)) {
                string target=Path.Combine(dest,Path.GetFileName(file));
                if(File.Exists(target))new FileInfo(target).IsReadOnly=false;
                File.Copy(file,target,true);
                new FileInfo(target).IsReadOnly=false;
            }
            foreach(string dir in Directory.GetDirectories(source)) {
                if(Path.GetFileName(dir).StartsWith("."))continue;
                CopyTree(dir,Path.Combine(dest,Path.GetFileName(dir)));
            }
        }
        public static void InstallFrontend() {
            string dest=Path.Combine(Store,"gui-app");
            if(!string.Equals(Root,dest,StringComparison.OrdinalIgnoreCase))CopyTree(Root,dest);
            if(!XP)Run(PowerShell,"-NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+Q(Path.Combine(dest,@"gui\register-startup.ps1"))+" -Launcher "+Q(Path.Combine(dest,"OneKeyBackup.exe")),null,60000);
        }
        public static void Queue(string action,Point selected,string name) {
            Model current=Load();
            if(!current.Installed || !current.Ready && action=="backup")throw new IOException("Preflight no longer permits this action");
            if(File.Exists(Path.Combine(Store,"task.ini"))||File.Exists(Path.Combine(Store,"task.running.ini")))throw new IOException("A task is pending");
            if(action=="restore") {
                bool exists=false;
                foreach(Point p in current.Points)if(p.Index==selected.Index && p.Id==selected.Id)exists=true;
                if(!exists)throw new IOException("Selected WIM index changed");
            }
            InstallFrontend();
            string id=(action=="backup"?"p":"r")+TaipeiNow.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N").Substring(0,6);
            var record=new FrontRecord {Id=id,Name=name,Action=action,Index=selected==null?0:selected.Index,QueuedUtc=DateTime.UtcNow.ToString("o")};
            Save(RecordPath(id),record);
            if(XP)throw new IOException("XP interactive offline flow requires cmd entry");
            if(Arch=="x64") {
                Run(PowerShell,"-NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+Q(Path.Combine(Root,@"x64\03-task.ps1"))+" -Action "+action+" -Id "+id+(action=="restore"?" -Index "+selected.Index:""),null,900000);
            } else {
                Run(Path.Combine(Root,@"x86\okb-windows.exe"),action+(action=="restore"?" "+selected.Index:"")+" "+id,null,900000);
            }
            Run(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),"shutdown.exe"),"/r /t 5",null,30000);
        }
        static string FriendlyReason(EngineResult r) {
            if(r.Status=="PASS")return "離線作業已完成。";
            string m=(r.Message??"").ToLowerInvariant();
            if(m.Contains("space")||m.Contains("disk full"))return "D 槽空間不足，請整理空間後再試。";
            if(m.Contains("hash")||m.Contains("sha")||m.Contains("integrity"))return "備份檔或開機檔的校驗未通過，已停止作業。請保留原始備份。";
            if(m.Contains("identity")||m.Contains("partition")||m.Contains("matching store"))return "磁碟配置與安裝時不同，已停止作業。請確認 C、D 槽。";
            if(m.Contains("pending")||m.Contains("running")||m.Contains("duplicate"))return "上一次任務尚未處理完成，請保留紀錄並請管理員協助。";
            if(m.Contains("boot")||m.Contains("bcd"))return "開機環境未能完成設定，請保留紀錄並請管理員協助。";
            return r.Destructive?"還原中途停止，C 槽可能尚未還原完成。請保留 D 槽備份並請管理員協助。":"作業未完成。請保留 D 槽備份與紀錄，交由管理員檢查。";
        }
        static string LatestResult() {
            string results=Path.Combine(Store,"results");
            if(!Directory.Exists(results))return "尚無作業結果。完成備份或還原後，這裡會自動顯示結果。";
            var files=new DirectoryInfo(results).GetFiles("*.json");
            if(files.Length==0)return "尚無作業結果。完成備份或還原後，這裡會自動顯示結果。";
            Array.Sort(files,delegate(FileInfo a,FileInfo b){return b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc);});
            EngineResult r=Read<EngineResult>(files[0].FullName);
            string elapsed="耗時：舊紀錄未記載";
            string rec=RecordPath(r.Id);
            if(File.Exists(rec)) {
                FrontRecord f=Read<FrontRecord>(rec);DateTime start,end;
                if(DateTime.TryParse(f.QueuedUtc,CultureInfo.InvariantCulture,DateTimeStyles.RoundtripKind,out start) && DateTime.TryParse(r.Time,CultureInfo.InvariantCulture,DateTimeStyles.AdjustToUniversal,out end)) {
                    TimeSpan time=end.ToUniversalTime()-start.ToUniversalTime();
                    if(time.TotalSeconds>=0)elapsed="耗時：約 "+Math.Max(1,Math.Ceiling(time.TotalMinutes)).ToString("N0")+" 分鐘（含重新開機）";
                }
            }
            return "上一次結果："+(r.Status=="PASS"?"成功":"失敗")+"　"+elapsed+"\n"+FriendlyReason(r)+"\n完成時間（台北）："+(r.Time??"未記載").Replace(" +08:00","");
        }
        static string Text(XmlNode node,string path) {XmlNode n=node.SelectSingleNode(path);return n==null?"":n.InnerText;}
        static string XPWimXml(string image,out uint count) {
            // Read-only WIM metadata: the bundled Windows wimlib requires Vista APIs.
            // Layout: upstream wimlib header.h/resource.h; XML is an uncompressed resource.
            using(var stream=new FileStream(image,FileMode.Open,FileAccess.Read,FileShare.Read))
            using(var reader=new BinaryReader(stream)) {
                if(stream.Length<208 || Encoding.ASCII.GetString(reader.ReadBytes(8))!="MSWIM\0\0\0" || reader.ReadUInt32()!=208)throw new InvalidDataException("Unsupported WIM header");
                stream.Position=16;if((reader.ReadUInt32()&0x40)!=0)throw new InvalidDataException("WIM write in progress");
                stream.Position=40;if(reader.ReadUInt16()!=1||reader.ReadUInt16()!=1)throw new InvalidDataException("Split WIM unsupported");
                count=reader.ReadUInt32();if(count==0||count>65535)throw new InvalidDataException("Invalid image count");
                stream.Position=72;ulong packed=reader.ReadUInt64(),offset=reader.ReadUInt64(),original=reader.ReadUInt64();
                ulong length=packed&0x00ffffffffffffffUL;
                if(((packed>>56)&4)!=0 || length!=original || length<2 || length>16*1024*1024 || length%2!=0 || offset<208 || offset>(ulong)stream.Length || length>(ulong)stream.Length-offset)throw new InvalidDataException("Invalid XML resource");
                stream.Position=(long)offset;byte[] xml=reader.ReadBytes((int)length);
                if(xml.Length!=(int)length)throw new EndOfStreamException();
                return Decode(xml);
            }
        }
        public static List<Point> Points() {
            var points=new List<Point>();string image=ImagePath;
            if(!File.Exists(image))return points;
            uint expected=0;
            // XP reads the same WIM XML directly, avoiding Vista-only DLL imports.
            string xml=XP?XPWimXml(image,out expected):Decode(Run(Path.Combine(Root,@"x86\wimlib-imagex.exe"),"info "+Q(image)+" --xml",null,120000));
            var doc=new XmlDocument();doc.XmlResolver=null;
            using(var reader=XmlReader.Create(new StringReader(xml),new XmlReaderSettings {DtdProcessing=DtdProcessing.Prohibit,XmlResolver=null}))doc.Load(reader);
            foreach(XmlNode n in doc.SelectNodes("/WIM/IMAGE")) {
                int index;if(n.Attributes["INDEX"]==null||!int.TryParse(n.Attributes["INDEX"].Value,out index)||index<1)throw new InvalidDataException();
                string id=Text(n,"NAME"),name=id,created="未記載";double bytes;
                string size=double.TryParse(Text(n,"TOTALBYTES"),NumberStyles.Integer,CultureInfo.InvariantCulture,out bytes)?Size(bytes):"未記載";
                uint high,low;
                if(uint.TryParse(Text(n,"CREATIONTIME/HIGHPART").Replace("0x",""),NumberStyles.HexNumber,CultureInfo.InvariantCulture,out high) && uint.TryParse(Text(n,"CREATIONTIME/LOWPART").Replace("0x",""),NumberStyles.HexNumber,CultureInfo.InvariantCulture,out low)) {
                    created=DateTime.FromFileTimeUtc(((long)high<<32)|low).AddHours(8).ToString("yyyy-MM-dd HH:mm:ss");
                }
                // GUI metadata supplements the existing engine manifest; indices always come from WIM.
                string manifest=RecordPath(id);
                if(File.Exists(manifest)) {FrontRecord f=Read<FrontRecord>(manifest);if(f.Action=="backup"&&!string.IsNullOrEmpty(f.Name))name=f.Name;}
                points.Add(new Point {Index=index,Id=id,Name=name,Time=created,Size=size});
            }
            if(points.Count==0 || XP&&points.Count!=expected)throw new InvalidDataException("WIM index count mismatch");
            return points;
        }
        public static Model Load() {
            Model m=new Model();m.Installed=Installed;
            var c=new DriveInfo("C");var d=new DriveInfo("D");
            double used=c.TotalSize-c.TotalFreeSpace;
            m.C="C 槽已用空間："+Size(used);
            double old=File.Exists(ImagePath)?new FileInfo(ImagePath).Length:0;
            double estimate=old>0?Math.Ceiling(used*0.7):used;
            // Match the engine's staging-copy requirement, plus the simple entry's 1.1x check.
            double need=Math.Max(Math.Ceiling(used*1.1),old+Math.Ceiling(estimate*1.1)+536870912);
            m.Estimate="預估新增備份："+Size(estimate)+"；D 槽至少需空出 "+Size(need)+"（含暫存與緩衝）。";
            m.Ready=false;m.StateColor=Color.Firebrick;
            if(!d.IsReady || d.DriveType!=DriveType.Fixed) {
                m.D="D 槽可用空間：未找到資料用 D 槽";
                m.Block="未找到 D 槽，暫時無法備份。請先用 PartitionTW 建立資料用 D 槽。";
            } else {
                m.D="D 槽可用空間："+Size(d.AvailableFreeSpace);
                if(c.DriveFormat!="NTFS"||d.DriveFormat!="NTFS")m.Block="C、D 槽都必須是 NTFS 格式，暫時無法備份。請用 PartitionTW 檢查。";
                else if(d.AvailableFreeSpace<need || d.TotalSize<need)m.Block="D 槽空間不足，暫時無法備份。請整理 D 槽，或用 PartitionTW 調整空間。";
                else if(File.Exists(Path.Combine(Store,"task.ini"))||File.Exists(Path.Combine(Store,"task.running.ini")))m.Block="已有尚未完成的作業，暫時無法備份或還原。請保留紀錄並請管理員協助。";
                else if(File.Exists(Path.Combine(Store,"images.pending.wim")))m.Block="發現上次留下的暫存備份。請保留檔案並請管理員檢查，暫時無法備份。";
                else if(XP)m.Block="XP 的備份與還原仍需使用離線選單。請改用 OneKeyBackup.cmd；此視窗可查看既有時間點。";
                else {m.Ready=true;m.StateColor=Color.DarkGreen;m.Block="D 槽空間足夠，可以建立新時間點。";}
            }
            m.State=m.Block;
            if(!m.Installed && !XP)m.State+="\n首次使用請先按「安裝離線環境」，安裝可能需要數分鐘。";
            m.Points=Points();m.Latest=LatestResult();return m;
        }
    }
    public sealed class NoticeForm:Form {
        public NoticeForm(string message,bool confirmation) {
            Text="OneKeyBackup TW";Font=App.UIFont(12);AutoScaleMode=AutoScaleMode.Font;
            StartPosition=FormStartPosition.CenterParent;FormBorderStyle=FormBorderStyle.FixedDialog;MinimizeBox=false;MaximizeBox=false;
            ClientSize=new Size(700,260);
            var layout=new TableLayoutPanel {Dock=DockStyle.Fill,Padding=new Padding(20),ColumnCount=1,RowCount=2};
            layout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent,100));layout.RowStyles.Add(new RowStyle(SizeType.Absolute,52));
            layout.Controls.Add(new Label {Dock=DockStyle.Fill,AutoSize=false,Text=message},0,0);
            var buttons=new FlowLayoutPanel {Dock=DockStyle.Fill,FlowDirection=FlowDirection.RightToLeft,WrapContents=false};
            var ok=new Button {Text="確定",DialogResult=DialogResult.OK,MinimumSize=new Size(110,42),AutoSize=true};
            if(confirmation) {
                var cancel=new Button {Text="取消",DialogResult=DialogResult.Cancel,MinimumSize=new Size(110,42),AutoSize=true};
                buttons.Controls.Add(cancel);CancelButton=cancel;Shown+=delegate {ActiveControl=cancel;};
            }else {CancelButton=ok;Shown+=delegate {ActiveControl=ok;};}
            buttons.Controls.Add(ok);layout.Controls.Add(buttons,0,1);Controls.Add(layout);
        }
    }
    public sealed class ConfirmForm:Form {
        public readonly TextBox NameBox;
        readonly Button confirm,cancel;
        readonly CheckBox understand;
        public ConfirmForm(Point selected) {
            bool restore=selected!=null;
            Font=App.UIFont(12);AutoScaleMode=AutoScaleMode.Font;
            Text=App.XP?"OneKeyBackup TW":restore?"確認還原時間點":"建立新時間點";
            FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;MinimizeBox=false;
            StartPosition=FormStartPosition.CenterParent;ClientSize=new Size(700,restore?350:310);
            var layout=new TableLayoutPanel {Dock=DockStyle.Fill,Padding=new Padding(20),ColumnCount=1,RowCount=5};
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent,100));
            layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            layout.RowStyles.Add(new RowStyle(SizeType.Absolute,52));
            var warning=new Label {AutoSize=true,MaximumSize=new Size(650,0),Margin=new Padding(0,0,0,14),Text=restore?"C 槽會恢復到「"+selected.Name+"」時間點，之後新增的檔案會不見。":"請輸入時間點名稱，方便之後辨認。",ForeColor=restore?Color.Firebrick:SystemColors.ControlText};
            layout.Controls.Add(warning,0,0);
            NameBox=new TextBox {Dock=DockStyle.Top,MaxLength=60,Text=App.TaipeiNow.ToString("yyyy-MM-dd HH:mm"),AccessibleName="時間點名稱"};
            if(!restore)layout.Controls.Add(NameBox,0,1);
            layout.Controls.Add(new Label {AutoSize=true,MaximumSize=new Size(650,0),Text="接下來會重新開機進入離線環境，大約 10～60 分鐘，期間不要關機。\n實際時間依資料量與磁碟速度而定。",Margin=new Padding(0,14,0,12)},0,2);
            understand=new CheckBox {AutoSize=true,Text="我了解",Margin=new Padding(0,4,0,8)};
            if(restore)layout.Controls.Add(understand,0,3);
            var buttons=new FlowLayoutPanel {Dock=DockStyle.Fill,FlowDirection=FlowDirection.RightToLeft,WrapContents=false};
            cancel=new Button {Text="取消",DialogResult=DialogResult.Cancel,AutoSize=true,MinimumSize=new Size(110,42)};
            confirm=new Button {Text=restore?"確定還原":"確定備份",AutoSize=true,MinimumSize=new Size(140,42),Enabled=!restore};
            confirm.Click+=delegate {if(!restore&&string.IsNullOrWhiteSpace(NameBox.Text)) {App.Notice("請輸入時間點名稱。",false,this);return;}DialogResult=DialogResult.OK;Close();};
            understand.CheckedChanged+=delegate {confirm.Enabled=understand.Checked;};
            buttons.Controls.Add(cancel);buttons.Controls.Add(confirm);layout.Controls.Add(buttons,0,4);
            Controls.Add(layout);CancelButton=cancel;
            // No AcceptButton. Initial Enter activates Cancel, never a destructive action.
            Shown+=delegate {ActiveControl=cancel;};
        }
    }
    public sealed class MainForm:Form {
        readonly Label c,d,estimate,state,latest,count;
        readonly Button backup,restore,refresh,install;
        readonly DataGridView grid;
        readonly System.Windows.Forms.Timer timer;
        Model model;
        bool busy,queued;
        static Label Label(string text) {return new Label {Text=text,AutoSize=true,Dock=DockStyle.Fill,Margin=new Padding(0,3,0,3)};}
        static Button Button(string text,string accessible) {return new Button {Text=text,AccessibleName=accessible,AutoSize=true,MinimumSize=new Size(0,44),Margin=new Padding(0,4,10,4)};}
        public MainForm() {
            Text=App.XP?"OneKeyBackup TW":"OneKeyBackup TW — 視窗版";
            Font=App.UIFont(12);AutoScaleMode=AutoScaleMode.Font;
            StartPosition=FormStartPosition.CenterScreen;ClientSize=new Size(940,650);MinimumSize=new Size(900,650);
            BackColor=Color.FromArgb(246,247,245);
            var main=new TableLayoutPanel {Dock=DockStyle.Fill,Padding=new Padding(20,12,20,12),ColumnCount=1,RowCount=10};
            main.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            for(int i=0;i<10;i++)main.RowStyles.Add(new RowStyle(i==7?SizeType.Percent:SizeType.AutoSize,i==7?100:0));
            var title=Label("OneKeyBackup TW　一鍵備份與還原");title.Font=new Font(Font.FontFamily,16,FontStyle.Bold);main.Controls.Add(title,0,0);
            var disks=new TableLayoutPanel {Dock=DockStyle.Top,AutoSize=true,ColumnCount=2,RowCount=1};
            disks.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));disks.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));
            c=Label("正在讀取 C 槽空間…");d=Label("正在讀取 D 槽空間…");disks.Controls.Add(c,0,0);disks.Controls.Add(d,1,0);main.Controls.Add(disks,0,1);
            estimate=Label("正在計算預估備份大小…");main.Controls.Add(estimate,0,2);
            state=Label("正在讀取備份時間點…");state.ForeColor=Color.DarkSlateGray;main.Controls.Add(state,0,3);
            var help=new FlowLayoutPanel {Dock=DockStyle.Top,AutoSize=true,WrapContents=true,Margin=new Padding(0)};
            var link=new LinkLabel {Text="用 PartitionTW 準備或調整 D 槽",AutoSize=true,Margin=new Padding(0,8,16,8)};
            link.LinkClicked+=delegate {try{Process.Start("https://keelungit.com/partition-tw/");}catch(Exception e){App.Error("無法開啟瀏覽器。網址：https://keelungit.com/partition-tw/",e);}};
            install=Button("安裝離線環境","安裝離線環境");install.Click+=delegate {Install();};
            help.Controls.Add(link);help.Controls.Add(install);main.Controls.Add(help,0,4);
            latest=Label("正在讀取上一次作業結果…");latest.BackColor=Color.White;latest.Padding=new Padding(10);latest.Margin=new Padding(0,4,0,8);main.Controls.Add(latest,0,5);
            count=Label("備份時間點　建立時間均為台北時間");main.Controls.Add(count,0,6);
            grid=new DataGridView {Dock=DockStyle.Fill,ReadOnly=true,AllowUserToAddRows=false,AllowUserToDeleteRows=false,AllowUserToResizeRows=false,RowHeadersVisible=false,MultiSelect=false,SelectionMode=DataGridViewSelectionMode.FullRowSelect,AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill,BackgroundColor=Color.White,BorderStyle=BorderStyle.FixedSingle,AccessibleName="備份時間點清單",MinimumSize=new Size(0,140)};
            grid.RowTemplate.Height=34;grid.RowTemplate.MinimumHeight=34;grid.AutoSizeRowsMode=DataGridViewAutoSizeRowsMode.AllCells;grid.ColumnHeadersHeight=38;grid.ColumnHeadersHeightSizeMode=DataGridViewColumnHeadersHeightSizeMode.DisableResizing;
            grid.DefaultCellStyle.Font=Font;grid.ColumnHeadersDefaultCellStyle.Font=Font;grid.DefaultCellStyle.SelectionBackColor=Color.FromArgb(218,233,224);grid.DefaultCellStyle.SelectionForeColor=Color.Black;
            grid.Columns.Add("Index","編號");grid.Columns.Add("Name","名稱");grid.Columns.Add("Time","建立時間");grid.Columns.Add("Size","大小（原始資料）");
            grid.AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.None;
            grid.Columns[0].Width=65;grid.Columns[2].Width=210;grid.Columns[3].Width=190;
            grid.Columns[1].AutoSizeMode=DataGridViewAutoSizeColumnMode.Fill;
            grid.Columns[0].MinimumWidth=65;grid.Columns[1].MinimumWidth=180;grid.Columns[2].MinimumWidth=205;grid.Columns[3].MinimumWidth=180;
            grid.Columns[1].DefaultCellStyle.WrapMode=DataGridViewTriState.True;
            foreach(DataGridViewColumn col in grid.Columns)col.SortMode=DataGridViewColumnSortMode.NotSortable;
            grid.SelectionChanged+=delegate {Buttons();};main.Controls.Add(grid,0,7);
            var buttons=new FlowLayoutPanel {Dock=DockStyle.Top,AutoSize=true,WrapContents=true,Margin=new Padding(0,6,0,0)};
            backup=Button("備份（建立新時間點）","備份");restore=Button("還原到選取的時間點","還原");refresh=Button("重新整理","重新整理");
            backup.Click+=delegate {Act(false);};restore.Click+=delegate {Act(true);};refresh.Click+=delegate {RefreshData();};
            buttons.Controls.Add(backup);buttons.Controls.Add(restore);buttons.Controls.Add(refresh);main.Controls.Add(buttons,0,8);
            var foot=Label("簡易版備用入口：OneKeyBackup.cmd　｜　還原會覆蓋 C 槽，請先確認時間點。");foot.ForeColor=Color.DimGray;main.Controls.Add(foot,0,9);
            Controls.Add(main);Shown+=delegate {RefreshData();};
            timer=new System.Windows.Forms.Timer {Interval=15000};timer.Tick+=delegate {if(!busy)RefreshData();};timer.Start();
            FormClosing+=delegate(object sender,FormClosingEventArgs e) {if(busy) {e.Cancel=true;App.Notice("正在處理作業，請稍候完成再關閉視窗。",false,this);}};
        }
        void Buttons() {
            backup.Enabled=!busy&&!queued&&model!=null&&model.Ready&&model.Installed;
            restore.Enabled=!busy&&!queued&&model!=null&&model.Installed&&!App.XP&&grid.SelectedRows.Count==1&&!File.Exists(Path.Combine(App.Store,"task.ini"))&&!File.Exists(Path.Combine(App.Store,"task.running.ini"));
            refresh.Enabled=!busy&&!queued;
            install.Enabled=!busy&&!queued&&model!=null&&model.Ready&&!model.Installed;
        }
        void Work(Action work,Action done,string failure) {
            busy=true;Buttons();UseWaitCursor=true;
            var worker=new BackgroundWorker();worker.DoWork+=delegate {work();};
            worker.RunWorkerCompleted+=delegate(object sender,RunWorkerCompletedEventArgs e) {
                busy=false;UseWaitCursor=false;
                if(e.Error!=null) {model=null;state.Text=failure;state.ForeColor=Color.Firebrick;App.Error(failure,e.Error);}
                else done();
                Buttons();worker.Dispose();
            };worker.RunWorkerAsync();
        }
        void RefreshData() {
            if(busy)return;
            Model next=null;
            Work(delegate {next=App.Load();},delegate {
                model=next;c.Text=model.C;d.Text=model.D;estimate.Text=model.Estimate;state.Text=model.State;state.ForeColor=model.StateColor;latest.Text=model.Latest;
                int selected=grid.SelectedRows.Count==1?(int)grid.SelectedRows[0].Cells[0].Value:0;
                grid.Rows.Clear();foreach(Point p in model.Points) {int row=grid.Rows.Add(p.Index,p.Name,p.Time,p.Size);grid.Rows[row].Tag=p;grid.Rows[row].Cells[1].ToolTipText=p.Name;}
                grid.ClearSelection();foreach(DataGridViewRow row in grid.Rows)if((int)row.Cells[0].Value==selected)row.Selected=true;
                if(grid.SelectedRows.Count==0&&grid.Rows.Count>0)grid.Rows[0].Selected=true;
                count.Text=model.Points.Count==0?"目前沒有備份時間點。建立第一個時間點後會顯示在這裡。":"備份時間點："+model.Points.Count+" 筆　｜　建立時間：台北時間；大小為未壓縮資料量。";
                install.Visible=!model.Installed&&!App.XP;
            },"無法讀取時間點或結果，暫時無法操作。請確認 D 槽與備份檔，再按「重新整理」。");
        }
        void Install() {
            if(App.Notice("即將呼叫簡易版已驗證的入口，安裝離線環境與開機項。\n安裝可能需要數分鐘，這一步不會重新開機。",true,this)!=DialogResult.OK)return;
            state.Text="正在安裝離線環境與開機項，請稍候…";
            Work(App.Install,delegate {RefreshData();},"安裝未完成。請確認 C、D 槽空間、原有修復環境及磁碟加密狀態，或改用 OneKeyBackup.cmd 查看詳細原因。");
        }
        void Act(bool restoring) {
            if(busy||model==null)return;
            Point p=restoring&&grid.SelectedRows.Count==1?grid.SelectedRows[0].Tag as Point:null;
            if(restoring&&p==null)return;
            using(var confirm=new ConfirmForm(p)) {
                timer.Stop();DialogResult decision=confirm.ShowDialog(this);timer.Start();
                if(decision!=DialogResult.OK)return;
                string name=restoring?p.Name:confirm.NameBox.Text.Trim();
                state.Text="正在核對磁碟並建立任務，完成後會重新開機。請稍候…";
                Work(delegate {App.Queue(restoring?"restore":"backup",p,name);},delegate {queued=true;state.Text="已排入作業，即將重新開機進入離線環境。期間不要關機。";timer.Stop();},"作業未能排入或重新開機未完成。請按「重新整理」確認狀態；若已有待處理任務，請勿重複操作，可改用 OneKeyBackup.cmd 請管理員協助。");
            }
        }
    }
}
