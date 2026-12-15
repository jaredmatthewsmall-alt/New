using System.Drawing.Printing;

namespace MetkerDelivery;

/// <summary>
/// Prints orders as the delivery invoice, one order per letter page. Positions come from the
/// original Access "Main Form" (measured there in twips, 1440 per inch).
/// </summary>
public sealed class InvoicePrinter : IDisposable
{
    public static readonly string[] CompanyLines =
    {
        "Metker- E.C.H. Inc.",
        "1173 W. Maple St.  Hartville Ohio 44632",
        "(330) 877-3313",
    };
    public const string Disclaimer = "We do not take responsibility for delivery beyond the curb.  Any damage beyond the curb is the owner's responsibility.";
    public const string ThankYou = "Thank-you from Metker - E.C.H., Inc.";

    private const float FormWidthTwips = 9000f;

    public PrintDocument Document { get; } = new();
    private readonly Func<IReadOnlyList<Product>> _products;
    private readonly Func<decimal> _taxRate;
    private IReadOnlyList<Order> _queue = Array.Empty<Order>();
    private int _next;

    private readonly Font _title = new("Baskerville Old Face", 22f, FontStyle.Bold);
    private readonly Font _company = new("Baskerville Old Face", 11f);
    private readonly Font _label = new("Arial", 8.5f, FontStyle.Bold);
    private readonly Font _value = new("Arial", 10f);
    private readonly Font _valueBold = new("Arial", 10f, FontStyle.Bold);
    private readonly Font _small = new("Arial", 8f, FontStyle.Italic);
    private readonly Font _total = new("Arial", 11f, FontStyle.Bold);
    private readonly Font _thanks = new("Lucida Calligraphy", 12f);

    public InvoicePrinter(Func<IReadOnlyList<Product>> products, Func<decimal> taxRate)
    {
        _products = products;
        _taxRate = taxRate;
        Document.DocumentName = "Metker Delivery";
        Document.DefaultPageSettings.Margins = new Margins(50, 50, 50, 50);
        Document.BeginPrint += (_, _) => _next = 0;
        Document.PrintPage += OnPrintPage;
    }

    /// <summary>Set the orders to print, in order. Each takes one page.</summary>
    public void SetOrders(IReadOnlyList<Order> orders)
    {
        _queue = orders;
        Document.DocumentName = orders.Count == 1
            ? $"Invoice {orders[0].InvoiceNo} {orders[0].LastName}"
            : $"Metker Delivery - {orders.Count} invoices";
    }

    private void OnPrintPage(object? sender, PrintPageEventArgs e)
    {
        if (_queue.Count == 0) { e.HasMorePages = false; return; }
        var g = e.Graphics!;
        g.PageUnit = GraphicsUnit.Display; // 1/100 inch
        // Centre the form on the paper (coordinates start at the printer's hard margin).
        float formWidth = FormWidthTwips / 14.4f;
        float left = Math.Max(e.MarginBounds.Left, (e.PageBounds.Width - formWidth) / 2f) - e.PageSettings.HardMarginX;
        float top = e.MarginBounds.Top - e.PageSettings.HardMarginY;
        g.TranslateTransform(left, top);
        Draw(g, _queue[_next], _products(), _taxRate());
        _next++;
        e.HasMorePages = _next < _queue.Count;
    }

    private static float T(float twips) => twips / 14.4f; // twips -> 1/100 inch

    public void Draw(Graphics g, Order o, IReadOnlyList<Product> products, decimal taxRate)
    {
        g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
        g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
        float W = T(FormWidthTwips);
        using var pen = new Pen(Color.Black, 1f);
        using var thin = new Pen(Color.Gray, 0.5f);
        var center = new StringFormat { Alignment = StringAlignment.Center };
        var right = new StringFormat { Alignment = StringAlignment.Far };

        // Heading
        g.DrawString(CompanyLines[0], _title, Brushes.Black, new RectangleF(0, 0, W, T(560)), center);
        g.DrawString(CompanyLines[1], _company, Brushes.Black, new RectangleF(0, T(640), W, T(280)), center);
        g.DrawString(CompanyLines[2], _company, Brushes.Black, new RectangleF(0, T(900), W, T(280)), center);

        Field(g, "Invoice #", o.InvoiceNo?.ToString() ?? "", 0, T(640), T(1000));
        if (o.OrderDate is DateTime od) Field(g, "Order Date", od.ToString("M/d/yyyy"), T(6900), T(640), T(1000));
        if (o.Source == Sources.Archive)
            g.DrawString("(1996-2004 archive record)", _small, Brushes.Gray, T(6900), T(900));

        // Delivery row
        float dy = T(1260);
        Field(g, "Delivery Date", o.DeliveryDate?.ToString("dddd, M/d/yyyy") ?? "", T(300), dy, T(1300), below: true);
        Field(g, "Delivery Day", o.DeliveryDay, T(3780), dy, T(1300), below: true);
        Field(g, "Delivery Time", o.DeliveryTime, T(7020), dy, T(1300), below: true);
        g.DrawLine(pen, 0, T(1880), W, T(1880));

        // Customer
        Field(g, "Last Name", o.LastName, T(120), T(1980), T(1500));
        Field(g, "First Name", o.FirstName, T(4620), T(1980), T(1250));
        Field(g, "Address", o.Address, T(120), T(2460), T(1500));
        Field(g, "City", o.City, T(120), T(2940), T(1500));
        Field(g, "State", o.State, T(4080), T(2940), T(700));
        Field(g, "Zip", o.Zip, T(6420), T(2940), T(550));
        Field(g, "Home phone", o.HomePhone, T(120), T(3400), T(1500));
        Field(g, "Work Phone", o.WorkPhone, T(4620), T(3400), T(1350));

        // Products table
        float tableTop = T(3820), rowH = T(420);
        float qtyX = T(1680), nameX = T(2700), priceX = T(5400), amtX = T(6900), amtRight = W;
        g.DrawLine(pen, T(1600), tableTop, W, tableTop);
        g.DrawString("Qty", _label, Brushes.Black, new RectangleF(qtyX, tableTop - T(250), T(900), T(240)), center);
        g.DrawString("Price", _label, Brushes.Black, new RectangleF(priceX, tableTop - T(250), T(1200), T(240)), right);
        g.DrawString("Amount", _label, Brushes.Black, new RectangleF(amtX, tableTop - T(250), amtRight - amtX, T(240)), right);
        float y = tableTop;
        foreach (var p in products)
        {
            int qty = o.Qty.GetValueOrDefault(p.Slot);
            decimal amount = o.LineAmount(p);
            bool used = qty != 0 || amount != 0;
            var b = used ? Brushes.Black : Brushes.DimGray;
            var f = used ? _total : _value;
            float ty = y + T(70);
            g.DrawString(qty != 0 ? qty.ToString() : "", f, b, new RectangleF(qtyX, ty, T(900), rowH), center);
            g.DrawString(p.Name, used ? _valueBold : _value, b, nameX, ty);
            if (!p.IsManualAmount)
                g.DrawString(p.Price.ToString("C"), _value, Brushes.DimGray, new RectangleF(priceX, ty, T(1200), rowH), right);
            g.DrawString(amount != 0 ? amount.ToString("C") : "", f, b, new RectangleF(amtX, ty, amtRight - amtX, rowH), right);
            y += rowH;
            g.DrawLine(thin, T(1600), y, W, y);
        }

        // Totals
        var t = o.ComputeTotals(products, taxRate);
        float totY = y + T(160);
        g.DrawRectangle(pen, 0, totY - T(60), W, T(480));
        Field(g, "Sub-Total", t.SubTotal.ToString("C"), T(240), totY, T(1100));
        Field(g, "Tax", t.Tax.ToString("C"), T(3100), totY, T(500));
        g.DrawString("TOTAL", _total, Brushes.Black, T(5800), totY - T(10));
        g.DrawString(t.Total.ToString("C"), _total, Brushes.Black, new RectangleF(T(6600), totY - T(10), W - T(6600) - T(80), T(360)), right);

        // Notes
        float ny = totY + T(620);
        Field(g, "Last Year Purchase:", o.LastYearPurchase, 0, ny, T(2160));
        ny += T(480);
        ny = Block(g, "Directions", o.Directions, ny, T(1600));
        ny = Block(g, "Special Instructions", o.SpecialInstructions, ny + T(120), T(900));

        g.DrawString(Disclaimer, _small, Brushes.Black, new RectangleF(0, ny + T(180), W, T(500)), center);
        g.DrawString(ThankYou, _thanks, Brushes.Black, new RectangleF(0, ny + T(620), W, T(420)), center);
    }

    private void Field(Graphics g, string label, string value, float x, float y, float labelWidth, bool below = false)
    {
        g.DrawString(label, _label, Brushes.Black, x, y + T(20));
        if (below) g.DrawString(value, _value, Brushes.Black, x, y + T(270));
        else g.DrawString(value, _value, Brushes.Black, x + labelWidth, y);
    }

    private float Block(Graphics g, string label, string text, float y, float minHeight)
    {
        float x = T(2280), w = T(FormWidthTwips) - x;
        g.DrawString(label, _label, Brushes.Black, 0, y + T(20));
        var size = g.MeasureString(text, _value, (int)w);
        float h = Math.Max(minHeight, size.Height + T(80));
        using var p = new Pen(Color.Gray, 0.5f);
        g.DrawRectangle(p, x - T(60), y - T(40), w + T(60), h);
        g.DrawString(text, _value, Brushes.Black, new RectangleF(x, y, w - T(60), h - T(40)));
        return y + h;
    }

    public void Dispose()
    {
        Document.Dispose();
        foreach (var f in new[] { _title, _company, _label, _value, _valueBold, _small, _total, _thanks }) f.Dispose();
    }
}
