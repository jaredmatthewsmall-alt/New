using System.Globalization;

namespace MetkerDelivery;

/// <summary>Edit product names, unit prices, line order and the sales-tax rate.</summary>
public sealed class PricesForm : Form
{
    private readonly DataGridView _grid = new();
    private readonly NumericUpDown _tax = new();
    private readonly List<Product> _products;

    public List<Product> Products => _products;
    public decimal TaxRate => _tax.Value / 100m;

    public PricesForm(IEnumerable<Product> products, decimal taxRate)
    {
        _products = products.Select(p => new Product { Slot = p.Slot, Name = p.Name, Price = p.Price, SortOrder = p.SortOrder }).ToList();
        Text = "Prices & Tax";
        Font = new Font("Segoe UI", 9f);
        StartPosition = FormStartPosition.CenterParent;
        Size = new Size(560, 520);
        MinimizeBox = false; MaximizeBox = false;

        var note = new Label
        {
            Dock = DockStyle.Top, Height = 48, Padding = new Padding(8, 8, 8, 0),
            Text = "Prices apply to every order shown or printed, old and new, the same way the Access form " +
                   "calculated them. \"Other\" has no unit price: its amount is typed on each order.",
        };

        _grid.Dock = DockStyle.Fill;
        _grid.AutoGenerateColumns = false;
        _grid.AllowUserToAddRows = false; _grid.AllowUserToDeleteRows = false;
        _grid.RowHeadersVisible = false;
        _grid.Columns.Add(new DataGridViewTextBoxColumn { HeaderText = "Order", DataPropertyName = nameof(Product.SortOrder), Width = 60 });
        _grid.Columns.Add(new DataGridViewTextBoxColumn { HeaderText = "Product", DataPropertyName = nameof(Product.Name), AutoSizeMode = DataGridViewAutoSizeColumnMode.Fill });
        _grid.Columns.Add(new DataGridViewTextBoxColumn
        {
            HeaderText = "Unit price", DataPropertyName = nameof(Product.Price), Width = 100,
            DefaultCellStyle = { Format = "C2", Alignment = DataGridViewContentAlignment.MiddleRight },
        });
        _grid.Columns.Add(new DataGridViewTextBoxColumn { HeaderText = "Access column", Width = 100, ReadOnly = true });
        _grid.DataSource = new System.ComponentModel.BindingList<Product>(_products);
        _grid.CellFormatting += (_, e) =>
        {
            if (e.ColumnIndex == 3 && e.RowIndex >= 0) e.Value = "qty" + _products[e.RowIndex].Slot;
            if (e.ColumnIndex == 2 && e.RowIndex >= 0 && _products[e.RowIndex].IsManualAmount) { e.Value = "(typed)"; e.FormattingApplied = true; }
        };
        _grid.CellBeginEdit += (_, e) => { if (e.ColumnIndex == 2 && _products[e.RowIndex].IsManualAmount) e.Cancel = true; };
        _grid.CellParsing += (_, e) =>
        {
            if (e.ColumnIndex == 2 && decimal.TryParse(e.Value?.ToString()?.Replace("$", ""), NumberStyles.Number, CultureInfo.CurrentCulture, out var d))
            { e.Value = d; e.ParsingApplied = true; }
        };
        _grid.DataError += (_, e) => { MessageBox.Show(this, "Please enter a number.", Text); e.Cancel = true; };

        var bottom = new FlowLayoutPanel { Dock = DockStyle.Bottom, Height = 44, FlowDirection = FlowDirection.RightToLeft, Padding = new Padding(6) };
        var cancel = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, Width = 90 };
        var ok = new Button { Text = "Save", Width = 90 };
        ok.Click += (_, _) =>
        {
            _grid.EndEdit();
            if (_products.Any(p => string.IsNullOrWhiteSpace(p.Name))) { MessageBox.Show(this, "Every product needs a name.", Text); return; }
            DialogResult = DialogResult.OK;
        };
        _tax.DecimalPlaces = 3; _tax.Increment = 0.25m; _tax.Maximum = 30; _tax.Value = taxRate * 100m; _tax.Width = 80;
        bottom.Controls.Add(cancel);
        bottom.Controls.Add(ok);
        bottom.Controls.Add(new Label { Width = 40 });
        bottom.Controls.Add(new Label { Text = "%", AutoSize = true, Padding = new Padding(0, 6, 0, 0) });
        bottom.Controls.Add(_tax);
        bottom.Controls.Add(new Label { Text = "Sales tax rate:", AutoSize = true, Padding = new Padding(0, 6, 0, 0) });
        AcceptButton = ok; CancelButton = cancel;

        Controls.Add(_grid);
        Controls.Add(note);
        Controls.Add(bottom);
    }
}
