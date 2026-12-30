using System;
using System.IO;
using System.Reflection;
using System.Windows.Forms;

[assembly: AssemblyTitle("Croc PC Fix")]
[assembly: AssemblyDescription("Builds a separate, playable copy of Croc for Windows")]
[assembly: AssemblyVersion("1.0.0.0")]

internal static class Installer
{
    const string Title = "Croc PC Fix 1.0.0";
    static readonly string[] Required = {
        "Glide2x.dll", "MSI95.DLL", "Game.sav", "Joy.txt", "key.txt", "default.txt"
    };

    static void CheckPath(string path)
    {
        if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("Use a local game folder without links or junctions.\n" + path);
    }

    static void CopyFile(string source, string target)
    {
        CheckPath(source);
        File.Copy(source, target, false);
        File.SetAttributes(target, FileAttributes.Normal);
    }

    static void CopyData(string source, string target)
    {
        CheckPath(source);
        Directory.CreateDirectory(target);
        foreach (string file in Directory.GetFiles(source))
            CopyFile(file, Path.Combine(target, Path.GetFileName(file)));
        foreach (string folder in Directory.GetDirectories(source))
            CopyData(folder, Path.Combine(target, Path.GetFileName(folder)));
    }

    static void Install(string source, string destination)
    {
        source = Path.GetFullPath(source);
        string original = Directory.Exists(source) ? Path.Combine(source, "croc.exe") : source;
        if (!File.Exists(original) || !Path.GetFileName(original).Equals("croc.exe", StringComparison.OrdinalIgnoreCase))
            throw new FileNotFoundException("Select croc.exe from the original PC 1.0 game folder.");
        string root = Path.GetDirectoryName(original);
        string target = Path.GetFullPath(destination).TrimEnd('\\');
        string parent = Path.GetDirectoryName(target);
        if (File.Exists(target) || Directory.Exists(target))
            throw new IOException("This destination already exists. Choose another parent folder.\n" + target);
        if (String.IsNullOrEmpty(parent) || !Directory.Exists(parent))
            throw new IOException("Choose an existing parent folder.");
        if (target.StartsWith(root.TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase))
            throw new IOException("Choose a location outside the original game folder.");
        if (target.Length > 180)
            throw new IOException("Choose a shorter path for this 1997 game.");
        CheckPath(original);
        CheckPath(root);
        string dll = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "CrocFix.dll");
        if (!File.Exists(dll))
            throw new FileNotFoundException("Extract the full release ZIP. CrocFix.dll must be next to the patcher.");
        byte[] image = Patch.Build(original);
        foreach (string name in Required)
            if (!File.Exists(Path.Combine(root, name)))
                throw new FileNotFoundException("The game folder is incomplete. Missing " + name);
        string data = Path.Combine(root, "gdata");
        foreach (string name in new string[] { "maps.wad", "textures.wad", "sound.wad", "lang\\text.bin" })
            if (!File.Exists(Path.Combine(data, name)))
                throw new FileNotFoundException("The game folder is incomplete. Missing gdata\\" + name);

        // Finish in a new sibling directory. Move only this new directory,
        // and never replace a pre-existing installation or user save.
        string stage = Path.Combine(parent, "Croc-build-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(stage);
        try
        {
            CopyData(data, Path.Combine(stage, "gdata"));
            foreach (string name in Required) CopyFile(Path.Combine(root, name), Path.Combine(stage, name));
            CopyFile(dll, Path.Combine(stage, "CrocFix.dll"));
            using (var stream = new FileStream(Path.Combine(stage, "CrocPlay.exe"), FileMode.CreateNew))
                stream.Write(image, 0, image.Length);
            Directory.Move(stage, target);
        }
        catch (Exception error)
        {
            throw new IOException(error.Message + "\nAn unfinished copy may remain at\n" + stage);
        }
    }

    [STAThread]
    static int Main(string[] args)
    {
        bool cli = args.Length > 0;
        try
        {
            if (cli)
            {
                if (args.Length != 3 || args[0] != "--copy")
                    throw new ArgumentException("Usage: ApplyCrocFix.exe --copy <source folder> <new folder>");
                Install(args[1], args[2]);
                return 0;
            }
            Application.EnableVisualStyles();
            using (var pick = new OpenFileDialog())
            using (var folder = new FolderBrowserDialog())
            {
                pick.Title = "1 of 2   |   Select the original PC 1.0 croc.exe";
                pick.Filter = "Original Croc game (croc.exe)|croc.exe";
                pick.RestoreDirectory = true;
                if (pick.ShowDialog() != DialogResult.OK) return 1;
                folder.Description = "2 of 2   |   Choose where to create a new folder named Croc. The original files will stay in place.";
                folder.SelectedPath = AppDomain.CurrentDomain.BaseDirectory;
                if (folder.ShowDialog() != DialogResult.OK) return 1;
                string output = Path.Combine(folder.SelectedPath, "Croc");
                Cursor.Current = Cursors.WaitCursor;
                try { Install(pick.FileName, output); }
                finally { Cursor.Current = Cursors.Default; }
                MessageBox.Show("Your copy is ready. Keep the game disc mounted and open\n\n" +
                    Path.Combine(output, "CrocPlay.exe") + "\n\nF11 switches between windowed and fullscreen play.",
                    Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            return 0;
        }
        catch (Exception error)
        {
            if (cli) Console.Error.WriteLine(error.Message);
            else MessageBox.Show(error.Message, Title, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return 2;
        }
    }
}
