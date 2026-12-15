namespace MetkerDelivery;

/// <summary>One line on the delivery form (Garden Soil, Bark Mulch, ...).</summary>
public sealed class Product
{
    /// <summary>The qtyN column number from the original Access table (1-11, 13).</summary>
    public int Slot { get; set; }
    public string Name { get; set; } = "";
    public decimal Price { get; set; }
    public int SortOrder { get; set; }

    /// <summary>The "Other" line has no unit price: its dollar amount is typed in.</summary>
    public bool IsManualAmount => Slot == Catalog.OtherSlot;
}

public static class Catalog
{
    public const int OtherSlot = 11;

    /// <summary>Every qty column the Access table had (there was never a qty12).</summary>
    public static readonly int[] Slots = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13 };

    public const decimal DefaultTaxRate = 0.065m;

    /// <summary>
    /// Product names, prices and on-form order recovered from the original Access "Main Form"
    /// (labels, positions and the =[qtyN]*price expressions).
    /// </summary>
    public static List<Product> Defaults() => new()
    {
        new() { Slot = 1,  Name = "Garden Soil",                    Price = 38m, SortOrder = 1 },
        new() { Slot = 2,  Name = "Economy Mulch (Dbl. Shred)",     Price = 24m, SortOrder = 2 },
        new() { Slot = 3,  Name = "Bark Mulch (Dbl. Shred)",        Price = 31m, SortOrder = 3 },
        new() { Slot = 4,  Name = "Red Dyed",                       Price = 34m, SortOrder = 4 },
        new() { Slot = 5,  Name = "Black Dyed",                     Price = 34m, SortOrder = 5 },
        new() { Slot = 6,  Name = "Brown Dyed",                     Price = 34m, SortOrder = 6 },
        new() { Slot = 7,  Name = "Limestone",                      Price = 45m, SortOrder = 7 },
        new() { Slot = 8,  Name = "Gravel",                         Price = 35m, SortOrder = 8 },
        new() { Slot = 13, Name = "Gravel (3+4)",                   Price = 50m, SortOrder = 9 },
        new() { Slot = 10, Name = "Top-Soil (Screened)",            Price = 31m, SortOrder = 10 },
        new() { Slot = 11, Name = "Other (In Special Instructions)", Price = 0m, SortOrder = 11 },
        new() { Slot = 9,  Name = "Delivery / Truck",               Price = 5m,  SortOrder = 12 },
    };
}

public static class Sources
{
    /// <summary>Orders from Access "Table1" (2006 on) and orders entered in this program.</summary>
    public const string Current = "Current";
    /// <summary>Orders from Access "Table11" (1996-2004). Their invoice numbers repeat Table1's.</summary>
    public const string Archive = "Archive";

    public static string Describe(string source) =>
        source == Archive ? "1996-2004 archive (Access Table11)" : "Current";
}

public sealed class Order
{
    public long Id { get; set; }
    public string Source { get; set; } = Sources.Current;
    public int? InvoiceNo { get; set; }
    public DateTime? OrderDate { get; set; }
    public DateTime? DeliveryDate { get; set; }
    public string LastName { get; set; } = "";
    public string FirstName { get; set; } = "";
    public string Address { get; set; } = "";
    public string City { get; set; } = "";
    public string State { get; set; } = "";
    public string Zip { get; set; } = "";
    public string HomePhone { get; set; } = "";
    public string WorkPhone { get; set; } = "";
    public string Directions { get; set; } = "";
    public string SpecialInstructions { get; set; } = "";
    public string LastYearPurchase { get; set; } = "";
    public string DeliveryDay { get; set; } = "";
    public string DeliveryTime { get; set; } = "";
    public Dictionary<int, int> Qty { get; } = Catalog.Slots.ToDictionary(s => s, _ => 0);
    /// <summary>Dollar amount for the "Other" line (Access column p11).</summary>
    public decimal OtherAmount { get; set; }
    /// <summary>Carried over from Access ("Non-Taxable Sub-Total"); not on the form.</summary>
    public decimal NonTaxableSubTotal { get; set; }

    // ----- multi-user bookkeeping -----
    /// <summary>Goes up by one on every save; used to detect two people editing the same order.</summary>
    public long Version { get; set; }
    /// <summary>Who last saved it ("user on COMPUTER") and when.</summary>
    public string ModifiedBy { get; set; } = "";
    public DateTime? Modified { get; set; }

    public decimal LineAmount(Product p) =>
        p.IsManualAmount ? OtherAmount : Qty.GetValueOrDefault(p.Slot) * p.Price;

    public Totals ComputeTotals(IEnumerable<Product> products, decimal taxRate)
    {
        decimal sub = products.Sum(LineAmount);
        decimal tax = Math.Round(sub * taxRate, 2, MidpointRounding.AwayFromZero);
        return new Totals(sub, tax, sub + tax);
    }

    /// <summary>A short text like "4 Brown Dyed, 6 Delivery / Truck" for the next year's "Last Year Purchase".</summary>
    public string DescribePurchase(IEnumerable<Product> products)
    {
        var parts = products
            .Where(p => p.Slot != 9 && Qty.GetValueOrDefault(p.Slot) > 0)
            .Select(p => $"{Qty[p.Slot]} {p.Name}");
        string text = string.Join(", ", parts);
        if (DeliveryDate is DateTime d && text.Length > 0) text += $" ({d:yyyy})";
        return text;
    }

    /// <summary>A new order for the same customer: address, phones and directions copied.</summary>
    public Order CopyCustomer(IEnumerable<Product> products) => new()
    {
        LastName = LastName, FirstName = FirstName, Address = Address, City = City, State = State,
        Zip = Zip, HomePhone = HomePhone, WorkPhone = WorkPhone, Directions = Directions,
        LastYearPurchase = DescribePurchase(products),
        OrderDate = DateTime.Today,
    };
}

public readonly record struct Totals(decimal SubTotal, decimal Tax, decimal Total);

/// <summary>A row in the order list.</summary>
public sealed class OrderSummary
{
    public long Id { get; set; }
    public int? InvoiceNo { get; set; }
    public DateTime? DeliveryDate { get; set; }
    public string LastName { get; set; } = "";
    public string FirstName { get; set; } = "";
    public string Address { get; set; } = "";
    public string City { get; set; } = "";
    public string Phone { get; set; } = "";
    public string Source { get; set; } = "";
}
