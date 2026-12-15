namespace MetkerDelivery;

internal static class Program
{
    [STAThread]
    private static int Main(string[] args)
    {
        // Test aid: "Metker Delivery.exe" --render-invoice <database.db> <search text> <output.png>
        // draws the first matching order's printed page to a picture, without a printer.
        if (args.Length == 4 && args[0] == "--render-invoice")
            return RenderInvoice(args[1], args[2], args[3]);

        ApplicationConfiguration.Initialize();
        Application.ThreadException += (_, e) =>
            MessageBox.Show(e.Exception.Message, "Metker Delivery", MessageBoxButtons.OK, MessageBoxIcon.Error);
        Application.Run(new MainForm());
        return 0;
    }

    private static int RenderInvoice(string dbPath, string search, string output)
    {
        var db = new Database(dbPath);
        var hit = db.Search(search, null, null, includeArchive: true).FirstOrDefault();
        if (hit is null || db.Load(hit.Id) is not Order order) return 1;
        var products = db.LoadProducts();
        using var printer = new InvoicePrinter(() => products, () => db.TaxRate);
        const int dpi = 150;
        using var bmp = new Bitmap((int)(8.5 * dpi), 11 * dpi);
        bmp.SetResolution(dpi, dpi);
        using (var g = Graphics.FromImage(bmp))
        {
            g.Clear(Color.White);
            g.ScaleTransform(dpi / 100f, dpi / 100f); // drawing is in 1/100 inch, as on a printer
            g.TranslateTransform((850 - 9000 / 14.4f) / 2f, 50);
            printer.Draw(g, order, products, db.TaxRate);
        }
        bmp.Save(output, System.Drawing.Imaging.ImageFormat.Png);
        return 0;
    }
}
