using System.Globalization;
using System.Text;

namespace MetkerDelivery;

/// <summary>One row from an Access table, keyed by the Access column name ("Invoice #", "qty1", ...).</summary>
public sealed class SourceRow
{
    public required string Table { get; init; }
    public required IReadOnlyDictionary<string, object?> Values { get; init; }
}

public sealed record ImportResult(int Current, int Archive, int Skipped, IReadOnlyList<string> Warnings);

/// <summary>
/// Converts rows of the old Access tables into orders:
/// Table1 (2006 on, the table behind "Main Form") becomes Current orders, and
/// Table11 (1996-2004) becomes Archive orders.
/// </summary>
public static class Importer
{
    public const string CurrentTable = "Table1";
    public const string ArchiveTable = "Table11";

    /// <summary>Replace every order in the database with the given rows.</summary>
    public static ImportResult Import(Database db, IEnumerable<SourceRow> rows, IProgress<int>? progress = null)
    {
        var products = db.LoadProducts();
        decimal rate = db.TaxRate;
        int cur = 0, arc = 0, skipped = 0;
        var warnings = new List<string>();

        using var c = db.Open();
        using var tx = c.BeginTransaction();
        Database.Exec(c, "DELETE FROM Orders; DELETE FROM sqlite_sequence WHERE name='Orders';", tx);
        foreach (var row in rows)
        {
            Order o;
            try { o = ToOrder(row); }
            catch (Exception ex)
            {
                skipped++;
                if (warnings.Count < 50) warnings.Add($"{row.Table} invoice {row.Values.GetValueOrDefault("Invoice #")}: {ex.Message}");
                continue;
            }
            db.Save(o, products, rate, c, tx);
            if (o.Source == Sources.Archive) arc++; else cur++;
            if ((cur + arc) % 500 == 0) progress?.Report(cur + arc);
        }
        Database.Exec(c, "UPDATE Meta SET Value = Value + 1 WHERE Key='ChangeCounter'", tx);
        tx.Commit();
        progress?.Report(cur + arc);
        return new ImportResult(cur, arc, skipped, warnings);
    }

    public static Order ToOrder(SourceRow row)
    {
        var v = row.Values;
        object? G(string k) => v.TryGetValue(k, out var x) ? x : null;
        var o = new Order
        {
            Source = row.Table.Equals(ArchiveTable, StringComparison.OrdinalIgnoreCase) ? Sources.Archive : Sources.Current,
            InvoiceNo = ToNullableInt(G("Invoice #")),
            OrderDate = ToDate(G("Date")),
            DeliveryDate = ToDate(G("Delivery Date")),
            LastName = Text(G("Last Name")),
            FirstName = Text(G("First Name")),
            Address = Text(G("Address")),
            City = Text(G("City")),
            State = Text(G("State")),
            Zip = Text(G("Zip")),
            HomePhone = Text(G("Home phone")),
            WorkPhone = Text(G("Work Phone")),
            Directions = Text(G("Directions")),
            SpecialInstructions = Text(G("Special Instructions")),
            LastYearPurchase = Text(G("Last Year Purchase")),
            DeliveryDay = Text(G("Day")),
            DeliveryTime = Text(G("Time")),
            OtherAmount = ToDecimal(G("p11")),
            NonTaxableSubTotal = ToDecimal(G("Non-Taxable Sub-Total")),
        };
        foreach (int s in Catalog.Slots) o.Qty[s] = ToNullableInt(G("qty" + s)) ?? 0;
        return o;
    }

    // ---------- value conversion (works for OLE DB values and for CSV text) ----------

    public static string Text(object? x)
    {
        if (x is null or DBNull) return "";
        string s = Convert.ToString(x, CultureInfo.InvariantCulture) ?? "";
        // Windows text boxes need CR LF line breaks.
        s = s.Replace("\r\n", "\n").Replace('\r', '\n').Replace("\n", "\r\n");
        return s.Trim();
    }

    public static int? ToNullableInt(object? x)
    {
        switch (x)
        {
            case null or DBNull: return null;
            case int i: return i;
            case short sh: return sh;
            case long l: return (int)l;
            case byte b: return b;
            case double d: return (int)Math.Round(d);
            case float f: return (int)Math.Round(f);
            case decimal m: return (int)Math.Round(m);
        }
        string s = Convert.ToString(x, CultureInfo.InvariantCulture)!.Trim();
        if (s.Length == 0) return null;
        if (int.TryParse(s, NumberStyles.Integer, CultureInfo.InvariantCulture, out int r)) return r;
        if (double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out double dd)) return (int)Math.Round(dd);
        throw new FormatException($"'{s}' is not a whole number");
    }

    public static decimal ToDecimal(object? x)
    {
        switch (x)
        {
            case null or DBNull: return 0m;
            case decimal m: return m;
            case double d: return (decimal)d;
            case float f: return (decimal)f;
            case int i: return i;
            case short sh: return sh;
            case long l: return l;
        }
        string s = Convert.ToString(x, CultureInfo.InvariantCulture)!.Trim().TrimStart('$');
        return decimal.TryParse(s, NumberStyles.Number, CultureInfo.InvariantCulture, out var r) ? r : 0m;
    }

    /// <summary>
    /// Accepts DateTime values, or text such as "03/30/21 00:00:00" (mdbtools) or "3/30/2021".
    /// Two-digit years 00-49 are 2000s, 50-99 are 1900s. Impossible dates ("01/00/00") become empty.
    /// </summary>
    public static DateTime? ToDate(object? x)
    {
        if (x is null or DBNull) return null;
        if (x is DateTime dt) return dt.Date;
        string s = Convert.ToString(x, CultureInfo.InvariantCulture)!.Trim();
        if (s.Length == 0) return null;
        string datePart = s.Split(' ')[0];
        var parts = datePart.Split('/', '-');
        if (parts.Length == 3 && int.TryParse(parts[0], out int a) && int.TryParse(parts[1], out int b) && int.TryParse(parts[2], out int c))
        {
            int y, mo, d;
            if (parts[0].Length == 4) { y = a; mo = b; d = c; }       // yyyy-MM-dd
            else { mo = a; d = b; y = c; }                           // MM/dd/yy(yy)
            if (y < 100) y += y < 50 ? 2000 : 1900;
            if (mo is >= 1 and <= 12 && d >= 1 && d <= DateTime.DaysInMonth(y, mo)) return new DateTime(y, mo, d);
            return null;
        }
        return DateTime.TryParse(s, CultureInfo.InvariantCulture, DateTimeStyles.None, out var r) ? r.Date : null;
    }

    // ---------- CSV (as written by mdb-export, or by Access "Export to Text" with headers) ----------

    public static IEnumerable<SourceRow> ReadCsv(string path, string table)
    {
        using var reader = new StreamReader(path, Encoding.UTF8);
        string[]? header = null;
        foreach (var fields in ParseCsv(reader))
        {
            if (header is null) { header = fields.ToArray(); continue; }
            if (fields.Count == 1 && fields[0].Length == 0) continue;
            var dict = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
            for (int i = 0; i < header.Length; i++) dict[header[i]] = i < fields.Count ? fields[i] : null;
            yield return new SourceRow { Table = table, Values = dict };
        }
    }

    /// <summary>RFC 4180 CSV: quoted fields may contain commas, doubled quotes and line breaks.</summary>
    public static IEnumerable<List<string>> ParseCsv(TextReader r)
    {
        var fields = new List<string>();
        var sb = new StringBuilder();
        bool inQuotes = false, any = false;
        int ch;
        while ((ch = r.Read()) != -1)
        {
            char c = (char)ch;
            any = true;
            if (inQuotes)
            {
                if (c == '"')
                {
                    if (r.Peek() == '"') { sb.Append('"'); r.Read(); }
                    else inQuotes = false;
                }
                else sb.Append(c);
            }
            else if (c == '"') inQuotes = true;
            else if (c == ',') { fields.Add(sb.ToString()); sb.Clear(); }
            else if (c == '\n' || c == '\r')
            {
                if (c == '\r' && r.Peek() == '\n') r.Read();
                fields.Add(sb.ToString()); sb.Clear();
                yield return fields;
                fields = new List<string>();
                any = false;
            }
            else sb.Append(c);
        }
        if (any) { fields.Add(sb.ToString()); yield return fields; }
    }
}
