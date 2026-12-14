using System;
using System.IO;
using System.IO.Compression;

static class Package
{
    static void Main()
    {
        const string output = "dist/FrontlineCommand-KamaRave-Windows.zip";
        string temp = Path.Combine("dist", Path.GetRandomFileName());
        string[] files = {
            "dist/FrontlineCommand-KamaRave.exe",
            "docs/README.txt", "docs/References.txt", "docs/NewNames.txt"
        };
        try
        {
            using (var archive = ZipFile.Open(temp, ZipArchiveMode.Create))
                foreach (string file in files)
                    archive.CreateEntryFromFile(file, Path.GetFileName(file));
            if (File.Exists(output)) File.Replace(temp, output, null);
            else File.Move(temp, output);
            Console.WriteLine(output);
        }
        finally
        {
            if (File.Exists(temp)) File.Delete(temp);
        }
    }
}
