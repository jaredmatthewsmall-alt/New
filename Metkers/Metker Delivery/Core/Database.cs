using System.Globalization;
using Microsoft.Data.Sqlite;

namespace MetkerDelivery;

/// <summary>
/// The SQLite file that replaces the Access .accdb. One file holds orders, product prices and settings.
/// </summary>
public sealed class Database
{
    public string Path { get; }
    private readonly string _connectionString;

    private static readonly string[] TextColumns =
    {
        "LastName", "FirstName", "Address", "City", "State", "Zip", "HomePhone", "WorkPhone",
        "Directions", "SpecialInstructions", "LastYearPurchase", "DeliveryDay", "DeliveryTime",
    };

    public Database(string path)
    {
        Path = path;
        // Pooling off so the file is never held open between operations: several computers share it.
        // DefaultTimeout: when another computer is writing, wait (up to 30 s) instead of failing.
        _connectionString = new SqliteConnectionStringBuilder
        {
            DataSource = path, Pooling = false, DefaultTimeout = 30, Mode = SqliteOpenMode.ReadWriteCreate,
        }.ToString();
        EnsureSchema();
    }

    /// <summary>Who is saving: "user on COMPUTER".</summary>
    public static string CurrentUser => $"{Environment.UserName} on {Environment.MachineName}";

    public SqliteConnection Open()
    {
        var c = new SqliteConnection(_connectionString);
        c.Open();
        // Waits for other computers' locks rather than failing straight away.
        Exec(c, "PRAGMA busy_timeout = 30000;");
        return c;
    }

    private void EnsureSchema()
    {
        using var c = Open();
        // The file may sit in a shared network folder. WAL mode needs shared memory, which does not
        // work across computers, so use the classic rollback journal (what SQLite supports on shares).
        Exec(c, "PRAGMA journal_mode = DELETE;");
        string qtyCols = string.Join("\n", Catalog.Slots.Select(s => $"    Qty{s} INTEGER NOT NULL DEFAULT 0,"));
        Exec(c, $@"
CREATE TABLE IF NOT EXISTS Orders (
    Id INTEGER PRIMARY KEY AUTOINCREMENT,
    Source TEXT NOT NULL DEFAULT 'Current',
    InvoiceNo INTEGER,
    OrderDate TEXT,
    DeliveryDate TEXT,
{string.Join("\n", TextColumns.Select(t => $"    {t} TEXT NOT NULL DEFAULT '',"))}
{qtyCols}
    OtherAmount REAL NOT NULL DEFAULT 0,
    NonTaxableSubTotal REAL NOT NULL DEFAULT 0,
    SubTotal REAL NOT NULL DEFAULT 0,
    Tax REAL NOT NULL DEFAULT 0,
    Total REAL NOT NULL DEFAULT 0,
    Modified TEXT,
    ModifiedBy TEXT NOT NULL DEFAULT '',
    Version INTEGER NOT NULL DEFAULT 1
);
CREATE INDEX IF NOT EXISTS IX_Orders_Delivery ON Orders(DeliveryDate);
CREATE INDEX IF NOT EXISTS IX_Orders_Name ON Orders(LastName, FirstName);
CREATE INDEX IF NOT EXISTS IX_Orders_Invoice ON Orders(InvoiceNo);
CREATE TABLE IF NOT EXISTS Products (
    Slot INTEGER PRIMARY KEY,
    Name TEXT NOT NULL,
    Price REAL NOT NULL,
    SortOrder INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS Settings (
    Key TEXT PRIMARY KEY,
    Value TEXT NOT NULL
);");
        // Databases made before multi-user support get the new columns.
        var cols = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        using (var pi = c.CreateCommand())
        {
            pi.CommandText = "PRAGMA table_info(Orders)";
            using var r = pi.ExecuteReader();
            while (r.Read()) cols.Add(r.GetString(1));
        }
        if (!cols.Contains("ModifiedBy")) Exec(c, "ALTER TABLE Orders ADD COLUMN ModifiedBy TEXT NOT NULL DEFAULT ''");
        if (!cols.Contains("Version")) Exec(c, "ALTER TABLE Orders ADD COLUMN Version INTEGER NOT NULL DEFAULT 1");
        Exec(c, "CREATE TABLE IF NOT EXISTS Meta (Key TEXT PRIMARY KEY, Value INTEGER NOT NULL)");
        Exec(c, "INSERT OR IGNORE INTO Meta(Key, Value) VALUES ('ChangeCounter', 0)");

        if (Scalar<long>(c, "SELECT COUNT(*) FROM Products") == 0)
            SaveProducts(Catalog.Defaults(), c);
        if (GetSetting("TaxRate", c) is null)
            SetSetting("TaxRate", Catalog.DefaultTaxRate.ToString(CultureInfo.InvariantCulture), c);
    }

    // ---------- settings & products ----------

    public string? GetSetting(string key, SqliteConnection? conn = null)
    {
        using var owned = conn is null ? Open() : null;
        var c = conn ?? owned!;
        using var cmd = c.CreateCommand();
        cmd.CommandText = "SELECT Value FROM Settings WHERE Key=$k";
        cmd.Parameters.AddWithValue("$k", key);
        return cmd.ExecuteScalar() as string;
    }

    public void SetSetting(string key, string value, SqliteConnection? conn = null)
    {
        using var owned = conn is null ? Open() : null;
        var c = conn ?? owned!;
        using var cmd = c.CreateCommand();
        cmd.CommandText = "INSERT INTO Settings(Key,Value) VALUES($k,$v) ON CONFLICT(Key) DO UPDATE SET Value=excluded.Value";
        cmd.Parameters.AddWithValue("$k", key);
        cmd.Parameters.AddWithValue("$v", value);
        cmd.ExecuteNonQuery();
    }

    public decimal TaxRate
    {
        get => decimal.TryParse(GetSetting("TaxRate"), NumberStyles.Number, CultureInfo.InvariantCulture, out var r) ? r : Catalog.DefaultTaxRate;
        set => SetSetting("TaxRate", value.ToString(CultureInfo.InvariantCulture));
    }

    public List<Product> LoadProducts()
    {
        using var c = Open();
        using var cmd = c.CreateCommand();
        cmd.CommandText = "SELECT Slot, Name, Price, SortOrder FROM Products ORDER BY SortOrder, Slot";
        using var r = cmd.ExecuteReader();
        var list = new List<Product>();
        while (r.Read())
            list.Add(new Product { Slot = r.GetInt32(0), Name = r.GetString(1), Price = (decimal)r.GetDouble(2), SortOrder = r.GetInt32(3) });
        return list;
    }

    public void SaveProducts(IEnumerable<Product> products, SqliteConnection? conn = null)
    {
        using var owned = conn is null ? Open() : null;
        var c = conn ?? owned!;
        using var tx = c.BeginTransaction();
        foreach (var p in products)
        {
            using var cmd = c.CreateCommand();
            cmd.Transaction = tx;
            cmd.CommandText = @"INSERT INTO Products(Slot,Name,Price,SortOrder) VALUES($s,$n,$p,$o)
                ON CONFLICT(Slot) DO UPDATE SET Name=excluded.Name, Price=excluded.Price, SortOrder=excluded.SortOrder";
            cmd.Parameters.AddWithValue("$s", p.Slot);
            cmd.Parameters.AddWithValue("$n", p.Name);
            cmd.Parameters.AddWithValue("$p", (double)p.Price);
            cmd.Parameters.AddWithValue("$o", p.SortOrder);
            cmd.ExecuteNonQuery();
        }
        tx.Commit();
    }

    // ---------- orders ----------

    public long CountOrders()
    {
        using var c = Open();
        return Scalar<long>(c, "SELECT COUNT(*) FROM Orders");
    }

    /// <summary>Find orders. Text matches invoice #, names, address, city or phone.</summary>
    public List<OrderSummary> Search(string? text, DateTime? deliveryFrom, DateTime? deliveryTo, bool includeArchive, int limit = 50000)
    {
        using var c = Open();
        using var cmd = c.CreateCommand();
        var where = new List<string>();
        if (!includeArchive) where.Add("Source <> 'Archive'");
        if (deliveryFrom is DateTime f) { where.Add("DeliveryDate >= $from"); cmd.Parameters.AddWithValue("$from", ToDb(f)); }
        if (deliveryTo is DateTime t) { where.Add("DeliveryDate <= $to"); cmd.Parameters.AddWithValue("$to", ToDb(t)); }
        if (!string.IsNullOrWhiteSpace(text))
        {
            int i = 0;
            foreach (var word in text.Split(' ', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
            {
                string p = "$w" + i++;
                string digits = new string(word.Where(char.IsDigit).ToArray());
                string clause = $"(LastName LIKE {p} OR FirstName LIKE {p} OR Address LIKE {p} OR City LIKE {p} OR HomePhone LIKE {p} OR WorkPhone LIKE {p}";
                if (digits.Length == word.Length && int.TryParse(word, out int inv))
                {
                    clause += $" OR InvoiceNo = {p}n";
                    cmd.Parameters.AddWithValue(p + "n", inv);
                }
                where.Add(clause + ")");
                cmd.Parameters.AddWithValue(p, "%" + word + "%");
            }
        }
        cmd.CommandText = $@"SELECT Id, InvoiceNo, DeliveryDate, LastName, FirstName, Address, City,
                CASE WHEN HomePhone <> '' THEN HomePhone ELSE WorkPhone END, Source
            FROM Orders {(where.Count > 0 ? "WHERE " + string.Join(" AND ", where) : "")}
            ORDER BY DeliveryDate IS NULL, DeliveryDate DESC, InvoiceNo DESC
            LIMIT {limit}";
        using var r = cmd.ExecuteReader();
        var list = new List<OrderSummary>();
        while (r.Read())
        {
            list.Add(new OrderSummary
            {
                Id = r.GetInt64(0),
                InvoiceNo = r.IsDBNull(1) ? null : r.GetInt32(1),
                DeliveryDate = FromDb(r.IsDBNull(2) ? null : r.GetString(2)),
                LastName = r.GetString(3), FirstName = r.GetString(4), Address = r.GetString(5),
                City = r.GetString(6), Phone = r.GetString(7), Source = r.GetString(8),
            });
        }
        return list;
    }

    public Order? Load(long id)
    {
        using var c = Open();
        using var cmd = c.CreateCommand();
        cmd.CommandText = "SELECT * FROM Orders WHERE Id=$id";
        cmd.Parameters.AddWithValue("$id", id);
        using var r = cmd.ExecuteReader();
        if (!r.Read()) return null;
        string S(string col) => r[col] as string ?? "";
        var o = new Order
        {
            Id = (long)r["Id"],
            Source = S("Source"),
            InvoiceNo = r["InvoiceNo"] is long n ? (int)n : null,
            OrderDate = FromDb(r["OrderDate"] as string),
            DeliveryDate = FromDb(r["DeliveryDate"] as string),
            LastName = S("LastName"), FirstName = S("FirstName"), Address = S("Address"), City = S("City"),
            State = S("State"), Zip = S("Zip"), HomePhone = S("HomePhone"), WorkPhone = S("WorkPhone"),
            Directions = S("Directions"), SpecialInstructions = S("SpecialInstructions"),
            LastYearPurchase = S("LastYearPurchase"), DeliveryDay = S("DeliveryDay"), DeliveryTime = S("DeliveryTime"),
            OtherAmount = (decimal)(double)r["OtherAmount"],
            NonTaxableSubTotal = (decimal)(double)r["NonTaxableSubTotal"],
            Version = (long)r["Version"],
            ModifiedBy = S("ModifiedBy"),
            Modified = DateTime.TryParse(r["Modified"] as string, CultureInfo.InvariantCulture, DateTimeStyles.None, out var m) ? m : null,
        };
        foreach (int s in Catalog.Slots) o.Qty[s] = (int)(long)r["Qty" + s];
        return o;
    }

    /// <summary>
    /// Insert (Id == 0) or update an order. Stored totals are refreshed from current prices.
    /// Updates only succeed if nobody else saved the order since it was loaded (same Version);
    /// otherwise <see cref="ConcurrencyException"/> is thrown and nothing is written.
    /// A new current order whose invoice # another computer has just taken gets the next free number
    /// (check <paramref name="o"/>.InvoiceNo afterwards).
    /// </summary>
    public void Save(Order o, IReadOnlyList<Product>? products = null, decimal? taxRate = null, SqliteConnection? conn = null, SqliteTransaction? tx = null)
    {
        products ??= LoadProducts();
        var totals = o.ComputeTotals(products, taxRate ?? TaxRate);
        using var owned = conn is null ? Open() : null;
        var c = conn ?? owned!;
        // BEGIN IMMEDIATE: take the write lock now, so the invoice # check and the write are one step.
        using var ownTx = tx is null ? c.BeginTransaction(deferred: false) : null;
        var t = tx ?? ownTx!;

        if (o.Id == 0 && o.Source != Sources.Archive && tx is null)
        {
            if (o.InvoiceNo is null || InvoiceTaken(c, t, o.InvoiceNo.Value))
                o.InvoiceNo = (int)Scalar<long>(c, "SELECT IFNULL(MAX(InvoiceNo),0)+1 FROM Orders WHERE Source <> 'Archive'", t);
        }

        using var cmd = c.CreateCommand();
        cmd.Transaction = t;
        var cols = new List<string> { "Source", "InvoiceNo", "OrderDate", "DeliveryDate" };
        cols.AddRange(TextColumns);
        cols.AddRange(Catalog.Slots.Select(s => "Qty" + s));
        cols.AddRange(new[] { "OtherAmount", "NonTaxableSubTotal", "SubTotal", "Tax", "Total", "Modified", "ModifiedBy" });

        var now = DateTime.Now;
        string user = tx is null ? CurrentUser : "Imported from Access";
        cmd.Parameters.AddWithValue("$Source", o.Source);
        cmd.Parameters.AddWithValue("$InvoiceNo", (object?)o.InvoiceNo ?? DBNull.Value);
        cmd.Parameters.AddWithValue("$OrderDate", (object?)ToDb(o.OrderDate) ?? DBNull.Value);
        cmd.Parameters.AddWithValue("$DeliveryDate", (object?)ToDb(o.DeliveryDate) ?? DBNull.Value);
        cmd.Parameters.AddWithValue("$LastName", o.LastName);
        cmd.Parameters.AddWithValue("$FirstName", o.FirstName);
        cmd.Parameters.AddWithValue("$Address", o.Address);
        cmd.Parameters.AddWithValue("$City", o.City);
        cmd.Parameters.AddWithValue("$State", o.State);
        cmd.Parameters.AddWithValue("$Zip", o.Zip);
        cmd.Parameters.AddWithValue("$HomePhone", o.HomePhone);
        cmd.Parameters.AddWithValue("$WorkPhone", o.WorkPhone);
        cmd.Parameters.AddWithValue("$Directions", o.Directions);
        cmd.Parameters.AddWithValue("$SpecialInstructions", o.SpecialInstructions);
        cmd.Parameters.AddWithValue("$LastYearPurchase", o.LastYearPurchase);
        cmd.Parameters.AddWithValue("$DeliveryDay", o.DeliveryDay);
        cmd.Parameters.AddWithValue("$DeliveryTime", o.DeliveryTime);
        foreach (int s in Catalog.Slots) cmd.Parameters.AddWithValue("$Qty" + s, o.Qty.GetValueOrDefault(s));
        cmd.Parameters.AddWithValue("$OtherAmount", (double)o.OtherAmount);
        cmd.Parameters.AddWithValue("$NonTaxableSubTotal", (double)o.NonTaxableSubTotal);
        cmd.Parameters.AddWithValue("$SubTotal", (double)totals.SubTotal);
        cmd.Parameters.AddWithValue("$Tax", (double)totals.Tax);
        cmd.Parameters.AddWithValue("$Total", (double)totals.Total);
        cmd.Parameters.AddWithValue("$Modified", now.ToString("s", CultureInfo.InvariantCulture));
        cmd.Parameters.AddWithValue("$ModifiedBy", user);

        if (o.Id == 0)
        {
            cmd.CommandText = $"INSERT INTO Orders({string.Join(",", cols)}, Version) VALUES({string.Join(",", cols.Select(x => "$" + x))}, 1); SELECT last_insert_rowid();";
            o.Id = (long)cmd.ExecuteScalar()!;
            o.Version = 1;
        }
        else
        {
            cmd.CommandText = $"UPDATE Orders SET {string.Join(",", cols.Select(x => $"{x}=${x}"))}, Version = Version + 1 WHERE Id=$Id AND Version=$Version";
            cmd.Parameters.AddWithValue("$Id", o.Id);
            cmd.Parameters.AddWithValue("$Version", o.Version);
            if (cmd.ExecuteNonQuery() == 0) throw Conflict(c, t, o.Id);
            o.Version++;
        }
        if (tx is null) BumpChangeCounter(c, t);
        ownTx?.Commit();
        o.Modified = now;
        o.ModifiedBy = user;
    }

    /// <summary>Delete an order, unless someone else changed it since it was loaded.</summary>
    public void Delete(long id, long expectedVersion)
    {
        using var c = Open();
        using var t = c.BeginTransaction(deferred: false);
        using var cmd = c.CreateCommand();
        cmd.Transaction = t;
        cmd.CommandText = "DELETE FROM Orders WHERE Id=$id AND Version=$v";
        cmd.Parameters.AddWithValue("$id", id);
        cmd.Parameters.AddWithValue("$v", expectedVersion);
        if (cmd.ExecuteNonQuery() == 0)
        {
            var ex = Conflict(c, t, id);
            if (ex.Deleted) { t.Rollback(); return; } // already gone: nothing to do
            throw ex;
        }
        BumpChangeCounter(c, t);
        t.Commit();
    }

    /// <summary>The order's current version, or null if it was deleted. Cheap; used to spot changes by others.</summary>
    public long? GetVersion(long id)
    {
        using var c = Open();
        using var cmd = c.CreateCommand();
        cmd.CommandText = "SELECT Version FROM Orders WHERE Id=$id";
        cmd.Parameters.AddWithValue("$id", id);
        return cmd.ExecuteScalar() is long v ? v : null;
    }

    /// <summary>Goes up whenever any computer adds, changes or deletes an order (to know when to refresh lists).</summary>
    public long ChangeCounter()
    {
        using var c = Open();
        return Scalar<long>(c, "SELECT Value FROM Meta WHERE Key='ChangeCounter'");
    }

    private static void BumpChangeCounter(SqliteConnection c, SqliteTransaction t) =>
        Exec(c, "UPDATE Meta SET Value = Value + 1 WHERE Key='ChangeCounter'", t);

    private static bool InvoiceTaken(SqliteConnection c, SqliteTransaction t, int invoice)
    {
        using var cmd = c.CreateCommand();
        cmd.Transaction = t;
        cmd.CommandText = "SELECT 1 FROM Orders WHERE InvoiceNo=$n AND Source <> 'Archive' LIMIT 1";
        cmd.Parameters.AddWithValue("$n", invoice);
        return cmd.ExecuteScalar() != null;
    }

    private static ConcurrencyException Conflict(SqliteConnection c, SqliteTransaction t, long id)
    {
        using var cmd = c.CreateCommand();
        cmd.Transaction = t;
        cmd.CommandText = "SELECT ModifiedBy, Modified FROM Orders WHERE Id=$id";
        cmd.Parameters.AddWithValue("$id", id);
        using var r = cmd.ExecuteReader();
        if (!r.Read()) return new ConcurrencyException(true, "", null);
        DateTime? when = DateTime.TryParse(r.IsDBNull(1) ? null : r.GetString(1), CultureInfo.InvariantCulture, DateTimeStyles.None, out var d) ? d : null;
        return new ConcurrencyException(false, r.GetString(0), when);
    }

    /// <summary>Next invoice number, continuing from the highest current (non-archive) invoice.</summary>
    public int NextInvoiceNo()
    {
        using var c = Open();
        return (int)Scalar<long>(c, "SELECT IFNULL(MAX(InvoiceNo),0)+1 FROM Orders WHERE Source <> 'Archive'");
    }

    /// <summary>Copy the database to another file (a consistent snapshot even while open).</summary>
    public void Backup(string destination)
    {
        if (File.Exists(destination)) File.Delete(destination);
        using var c = Open();
        using var cmd = c.CreateCommand();
        cmd.CommandText = "VACUUM INTO $dest";
        cmd.Parameters.AddWithValue("$dest", destination);
        cmd.ExecuteNonQuery();
    }

    /// <summary>
    /// Once a day, the first computer to open the database copies it into a "Backups" folder next to it.
    /// Keeps the newest <paramref name="keep"/> copies. Returns the new backup's path, or null if one already exists today.
    /// </summary>
    public string? DailyBackup(int keep = 30)
    {
        string dir = System.IO.Path.Combine(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(Path))!, "Backups");
        Directory.CreateDirectory(dir);
        string name = System.IO.Path.GetFileNameWithoutExtension(Path);
        string target = System.IO.Path.Combine(dir, $"{name} {DateTime.Today:yyyy-MM-dd}.db");
        if (File.Exists(target)) return null;
        string temp = target + "." + Environment.MachineName + ".tmp";
        Backup(temp);
        try { File.Move(temp, target); }
        catch (IOException) { File.Delete(temp); return null; } // another computer beat us to it
        foreach (var old in new DirectoryInfo(dir).GetFiles(name + " ????-??-??.db").OrderByDescending(f => f.Name).Skip(keep))
            old.Delete();
        return target;
    }

    // ---------- helpers ----------

    public static string? ToDb(DateTime? d) => d?.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture);

    public static DateTime? FromDb(string? s) =>
        DateTime.TryParseExact(s, "yyyy-MM-dd", CultureInfo.InvariantCulture, DateTimeStyles.None, out var d) ? d : null;

    internal static void Exec(SqliteConnection c, string sql, SqliteTransaction? tx = null)
    {
        using var cmd = c.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = sql;
        cmd.ExecuteNonQuery();
    }

    private static T Scalar<T>(SqliteConnection c, string sql, SqliteTransaction? tx = null)
    {
        using var cmd = c.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = sql;
        return (T)Convert.ChangeType(cmd.ExecuteScalar()!, typeof(T), CultureInfo.InvariantCulture);
    }
}

/// <summary>Someone else changed (or deleted) the order after it was opened here.</summary>
public sealed class ConcurrencyException : Exception
{
    public bool Deleted { get; }
    public string ChangedBy { get; }
    public DateTime? ChangedAt { get; }

    public ConcurrencyException(bool deleted, string changedBy, DateTime? changedAt)
        : base(deleted
            ? "This order was deleted on another computer."
            : $"This order was changed by {(changedBy.Length > 0 ? changedBy : "another user")}{(changedAt is DateTime d ? $" at {d:t} on {d:d}" : "")} after you opened it.")
    {
        Deleted = deleted; ChangedBy = changedBy; ChangedAt = changedAt;
    }
}
