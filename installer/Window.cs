// SPDX-License-Identifier: GPL-3.0-or-later
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Windows.Forms;

[assembly:System.Reflection.AssemblyProduct("Modmee Experimental Release")]
[assembly:System.Reflection.AssemblyInformationalVersion("0.37.0-experimental.1")]
[assembly:System.Reflection.AssemblyVersion("0.37.0.1")]

namespace Modmee.Setup
{
    public sealed class Window : Form
    {
        readonly Payload package;
        readonly ComboBox targets = new ComboBox();
        readonly TextBox path = new TextBox();
        readonly CheckBox upgrade = new CheckBox();
        readonly Label summary = new Label(), detail = new Label(), note = new Label();
        readonly Button install = new Button(), undo = new Button();
        readonly Color mint = Color.FromArgb(108,238,196), ink = Color.FromArgb(19,24,33),
            card = Color.FromArgb(36,46,61), muted = Color.FromArgb(185,199,218);
        Installation Selected { get { return targets.SelectedItem as Installation; } }
        string last;
        bool pending;

        public Window(Payload files, string folder)
        {
            package=files;
            Text="Modmee  /  Experimental Release";
            Font=new Font("Segoe UI",10);
            BackColor=ink; ForeColor=Color.White;
            StartPosition=FormStartPosition.CenterScreen;
            ClientSize=new Size(688,480);
            FormBorderStyle=FormBorderStyle.FixedSingle; MaximizeBox=false;
            AutoScaleMode=AutoScaleMode.Dpi;
            AllowDrop=true;
            var heading = new Label { Text="Install Modmee", Font=new Font(Font.FontFamily,23,FontStyle.Bold) };
            Add(heading,30,18,400,54);
            var tag=new Label {Text="EXPERIMENTAL  /  0.37.0-exp.1", ForeColor=mint,TextAlign=ContentAlignment.MiddleRight};
            Add(tag,395,21,257,42);
            Add(new Label { Text="Choose a runner or VISE folder. You can also drop the folder here.",ForeColor=muted },34,83,620,30);
            targets.DropDownStyle=ComboBoxStyle.DropDownList;
            targets.DropDownWidth=850;
            targets.AccessibleName="Detected VISE installations";
            Add(targets,34,121,495,34);
            path.ReadOnly=true; path.BackColor=card; path.ForeColor=Color.White;
            path.AccessibleName="Destination folder";
            Add(path,34,121,495,34);
            var browse=new Button {Text="Browse..."};
            Style(browse,false); Add(browse,539,116,114,37);
            summary.Font=new Font(Font.FontFamily,12,FontStyle.Bold);
            Add(summary,34,174,622,32);
            detail.ForeColor=muted; Add(detail,34,210,622,45);
            upgrade.Text="Also update VISE to "+Installation.Upgrade;
            Add(upgrade,34,253,610,32);
            note.ForeColor=muted; Add(note,34,297,623,93);
            Style(install,true); Style(undo,false);
            Add(undo,34,401,221,47); Add(install,380,401,273,47);
            browse.Click+=delegate {
                using(var picker=new FolderBrowserDialog { Description="Select a runner folder or the folder containing vise_core.dll.",ShowNewFolderButton=false })
                    if(picker.ShowDialog(this)==DialogResult.OK) Locate(picker.SelectedPath);
            };
            DragEnter+=(s,e)=>{ if(e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect=DragDropEffects.Copy; };
            DragDrop+=(s,e)=>{var paths=(string[])e.Data.GetData(DataFormats.FileDrop); if(paths.Length==1) Locate(paths[0]);};
            targets.SelectedIndexChanged+=delegate { upgrade.Checked=false; Preview(); };
            upgrade.CheckedChanged+=delegate { Preview(); };
            install.Click+=delegate { Apply(false); };
            undo.Click+=delegate { Apply(true); };
            if(String.IsNullOrEmpty(folder))
            {
                foreach(var item in Installation.Nearby(AppDomain.CurrentDomain.BaseDirectory)) targets.Items.Add(item);
                Choose(null);
            }
            else Locate(folder);
        }

        void Add(Control c,int x,int y,int w,int h)
        {
            c.SetBounds(x,y,w,h); Controls.Add(c);
        }
        void Style(Button b,bool primary)
        {
            b.FlatStyle=FlatStyle.Flat; b.FlatAppearance.BorderSize=0;
            b.BackColor=primary?mint:card; b.ForeColor=primary?ink:Color.White;
            b.Font=new Font(Font.FontFamily,10,FontStyle.Bold);
        }

        void Locate(string folder)
        {
            targets.Items.Clear();
            string error=null;
            try { foreach(var item in Installation.Find(folder,out error)) targets.Items.Add(item); }
            catch(Exception e) { error=e.Message; }
            Choose(error);
        }

        void Choose(string error)
        {
            targets.SelectedIndex=targets.Items.Count==1?0:-1;
            path.Visible=targets.Items.Count<2;
            targets.Visible=targets.Items.Count>=2;
            path.Text=Selected==null?"  No installation selected":Selected.Root;
            path.SelectionStart=path.TextLength;
            path.ScrollToCaret();
            upgrade.Checked=false;
            Preview();
            if(targets.Items.Count==0 && error!=null) detail.Text=error;
        }

        void Preview()
        {
            var selected=Selected;
            install.Enabled=undo.Enabled=upgrade.Enabled=false;
            undo.Visible=upgrade.Visible=false;
            undo.Text="Undo last install"; install.Text="Install Modmee";
            note.Text="Close the game before installing. Keep a separate backup of your saves.";
            summary.Text=targets.Items.Count>1?"Select one of the detected installations":"Waiting for a VISE installation";
            detail.Text="Browse to your game runner or the folder containing vise_core.dll.";
            if(selected==null) return;
            try
            {
                var tx=new Transaction(package,selected.Root);
                last=tx.Last(); pending=tx.Interrupted();
                undo.Visible=undo.Enabled=last!=null;
                undo.Text=pending?"Recover interrupted install":"Undo last install";
                upgrade.Visible=upgrade.Enabled=selected.CanUpgrade && !pending;
                var count=package.Select(selected,upgrade.Checked).Count;
                summary.Text=selected.Kind+"    /    VISE "+selected.VersionText;
                detail.Text=selected.Note;
                note.Text=(upgrade.Checked?"Updates the runtime, profiles and existing VISE plugins. ":"Keeps your installed VISE version. ")+
                    "Settings, input files and saves stay in place. Close the game first.\r\n"+
                    (selected.HasSlots?"Existing numbered character plugins are kept. Use a fresh slot for this build.":
                    "Changed files are backed up in Modmee-backups.");
                if(pending) note.Text="An earlier operation stopped. Close the game and use Recover to restore the previous files.";
                install.Enabled=!pending && count>0;
                install.Text=count==0?"Already up to date":upgrade.Checked?"Install with VISE update":"Install Modmee";
            }
            catch(Exception e){ detail.Text=e.Message; }
        }

        void Apply(bool restore)
        {
            var selected=Selected;
            if(selected==null) return;
            try
            {
                var tx=new Transaction(package,selected.Root);
                string prompt=restore?"Restore the previous files from this backup?\n\n"+last:
                    "Apply these changes to "+selected.Root+"?\n\n"+
                    String.Join("\n",package.Select(selected,upgrade.Checked).Select(Payload.Relative));
                if(MessageBox.Show(this,prompt,Text,MessageBoxButtons.OKCancel,MessageBoxIcon.Question,
                    MessageBoxDefaultButton.Button2)!=DialogResult.OK) return;
                UseWaitCursor=true;
                string result;
                if(restore) { tx.Undo(last); result="Previous files restored."; }
                else
                {
                    string dir=tx.Install(upgrade.Checked);
                    result=dir==null?"Already up to date.":"Modmee installed. Check F4, then F5 in free roam.\n\nBackup\n"+dir;
                }
                MessageBox.Show(this,result,Text,MessageBoxButtons.OK,MessageBoxIcon.Information);
            }
            catch(Exception e) { MessageBox.Show(this,e.Message,Text,MessageBoxButtons.OK,MessageBoxIcon.Warning); }
            finally { UseWaitCursor=false; Locate(selected.Root); }
        }

        [STAThread]
        static int Main(string[] args)
        {
            try
            {
                var files=new Payload(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"payload"));
                files.Verify();
                if(args.Length==1 && args[0]=="--verify") return 0;
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new Window(files,args.Length==1?args[0]:null));
                return 0;
            }
            catch(Exception e)
            {
                if(args.Length==0 || args[0]!="--verify") MessageBox.Show(e.Message,"Modmee setup");
                return 1;
            }
        }
    }
}
