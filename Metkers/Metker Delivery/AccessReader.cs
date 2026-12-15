using System.Data;
using System.Data.OleDb;

namespace MetkerDelivery;

/// <summary>
/// Reads Table1 and Table11 straight out of the old Access .accdb, using the Microsoft Access
/// Database Engine (ACE OLEDB) that is installed with Microsoft Access / Office.
/// </summary>
public static class AccessReader
{
    private static readonly string[] Providers = { "Microsoft.ACE.OLEDB.16.0", "Microsoft.ACE.OLEDB.12.0" };

    public static OleDbConnection OpenAccess(string path)
    {
        var errors = new List<string>();
        foreach (var provider in Providers)
        {
            var conn = new OleDbConnection($"Provider={provider};Data Source={path};Mode=Read;Persist Security Info=False;");
            try { conn.Open(); return conn; }
            catch (Exception ex) { conn.Dispose(); errors.Add($"{provider}: {ex.Message}"); }
        }
        throw new InvalidOperationException(
            "Could not open the Access database.\n\n" +
            "This needs the Microsoft Access Database Engine, which comes with Microsoft Access. " +
            "If Access isn't installed on this computer, install the free \"Microsoft Access Database Engine 2016 " +
            "Redistributable\" (the 32-bit file, accessdatabaseengine.exe) from Microsoft, or open the ready-made " +
            "Metker Delivery .db file instead (File > Open Database).\n\nDetails:\n" + string.Join("\n", errors));
    }

    /// <summary>Rows of Table1 then Table11 (whichever exist). The connection is closed when enumeration ends.</summary>
    public static IEnumerable<SourceRow> ReadRows(OleDbConnection conn)
    {
        using (conn)
        {
            var tables = conn.GetSchema("Tables").Rows.Cast<DataRow>()
                .Select(r => r["TABLE_NAME"] as string ?? "").ToHashSet(StringComparer.OrdinalIgnoreCase);
            foreach (var table in new[] { Importer.CurrentTable, Importer.ArchiveTable })
            {
                if (!tables.Contains(table)) continue;
                using var cmd = new OleDbCommand($"SELECT * FROM [{table}]", conn);
                using var r = cmd.ExecuteReader()!;
                while (r.Read())
                {
                    var dict = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
                    for (int i = 0; i < r.FieldCount; i++) dict[r.GetName(i)] = r.IsDBNull(i) ? null : r.GetValue(i);
                    yield return new SourceRow { Table = table, Values = dict };
                }
            }
        }
    }
}
