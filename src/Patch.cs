using System;
using System.IO;
using System.Text;
using System.Collections.Generic;
using System.Reflection;
using System.Security.Cryptography;

// This writer is specific to one 1997 PE32 image. It cannot be used with
// another revision. The input file stays read-only throughout the build.
internal static class Patch
{
    internal const string Original = "0FE8A8CAA00D151B5C57979091B7EA20029DD160EEDFB92796B04735E45D4F08";
    internal const string Result   = "8CE3E274C13EF726CC25E57A507BC24557B810FAE96C305EFFBC72E3B60AAB3A";
    const int ExtraRva = 0x353000;

    static string Hash(byte[] data)
    {
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(data)).Replace("-", "");
    }

    static int ImportOffset(int rva)
    {
        if (rva < 0x350000 || rva >= 0x351800)
            throw new InvalidDataException("Unexpected import address.");
        return rva - 0x350000 + 0x194600;
    }

    static HashSet<string> WrappedNames()
    {
        var names = new HashSet<string>();
        using (var reader = new StreamReader(Assembly.GetExecutingAssembly()
            .GetManifestResourceStream("CrocFix.def")))
        {
            string line;
            while ((line = reader.ReadLine()) != null)
            {
                int eq = line.IndexOf('=');
                if (eq > 0) names.Add(line.Substring(0, eq).Trim());
            }
        }
        // The renderer resolves this export dynamically.
        names.Remove("DirectDrawCreate");
        return names;
    }

    static void Emit(BinaryWriter descriptors, BinaryWriter extra,
                     int dll, int iat, List<int> lookups)
    {
        descriptors.Write(ExtraRva + (int)extra.BaseStream.Position);
        descriptors.Write(0);
        descriptors.Write(0);
        descriptors.Write(dll);
        descriptors.Write(iat);
        foreach (int entry in lookups) extra.Write(entry);
        extra.Write(0);
    }

    internal static byte[] Build(string filename)
    {
        if (new FileInfo(filename).Length != 1663488)
            throw new InvalidDataException("Select the original PC 1.0 croc.exe. This file has a different size.");
        byte[] data = File.ReadAllBytes(filename);
        if (Hash(data) != Original)
            throw new InvalidDataException("Unsupported croc.exe. The original PC 1.0 file must match the SHA-256 in README.md.");

        var names = WrappedNames();
        var seen = new HashSet<string>();
        int opt = BitConverter.ToInt32(data, 0x3c) + 24;
        int section = opt + 224 + 5 * 40;
        using (var extra = new MemoryStream())
        using (var dir = new MemoryStream())
        using (var e = new BinaryWriter(extra))
        using (var d = new BinaryWriter(dir))
        {
            e.Write(Encoding.ASCII.GetBytes("CrocFix.dll\0"));
            int pos = ImportOffset(BitConverter.ToInt32(data, opt + 104));
            // Split each import descriptor by provider. The existing
            // address-table slots stay at the original addresses.
            for (; BitConverter.ToInt32(data, pos) != 0; pos += 20)
            {
                int table = BitConverter.ToInt32(data, pos);
                int dll = BitConverter.ToInt32(data, pos + 12);
                int iat = BitConverter.ToInt32(data, pos + 16);
                var run = new List<int>();
                int provider = dll;
                for (;; table += 4)
                {
                    int entry = BitConverter.ToInt32(data, ImportOffset(table));
                    if (entry == 0) break;
                    int next = dll;
                    if (entry > 0)
                    {
                        int start = ImportOffset(entry + 2);
                        int end = Array.IndexOf(data, (byte)0, start);
                        string name = Encoding.ASCII.GetString(data, start, end - start);
                        if (names.Contains(name)) { next = ExtraRva; seen.Add(name); }
                    }
                    if (run.Count > 0 && next != provider)
                    {
                        Emit(d, e, provider, iat, run);
                        iat += 4 * run.Count;
                        run.Clear();
                    }
                    provider = next;
                    run.Add(entry);
                }
                Emit(d, e, provider, iat, run);
            }
            if (!seen.SetEquals(names)) throw new InvalidDataException("Missing expected imports.");
            d.Write(new byte[20]);
            int directory = ExtraRva + (int)extra.Length;
            e.Write(dir.ToArray());
            int size = ((int)extra.Length + 511) & ~511;
            int originalSize = data.Length;
            Array.Resize(ref data, originalSize + size);
            extra.ToArray().CopyTo(data, originalSize);
            using (var w = new BinaryWriter(new MemoryStream(data)))
            {
                w.BaseStream.Position = opt - 18;
                w.Write((ushort)6);
                w.BaseStream.Position = opt + 8;
                w.Write(BitConverter.ToInt32(data, opt + 8) + size);
                w.BaseStream.Position = opt + 56;
                w.Write(ExtraRva + ((size + 4095) & ~4095));
                w.BaseStream.Position = opt + 104;
                w.Write(directory);
                w.Write((int)dir.Length);
                w.BaseStream.Position = section;
                w.Write(Encoding.ASCII.GetBytes(".cfix\0\0\0"));
                w.Write((int)extra.Length);
                w.Write(ExtraRva);
                w.Write(size);
                w.Write(originalSize);
                w.Write(new byte[12]);
                w.Write(0x40000040); // Initialized data, read only.
            }
        }
        if (Hash(data) != Result)
            throw new InvalidDataException("Output validation failed. No game copy was written.");
        return data;
    }
}
