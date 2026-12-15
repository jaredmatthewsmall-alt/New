using System.Globalization;

namespace MetkerDelivery;

/// <summary>
/// The order form on screen, laid out like the Access "Main Form" (positions converted from twips).
/// </summary>
public sealed class OrderEditor : UserControl
{
    public event EventHandler? Changed;

    private readonly Label _company = new(), _address = new(), _phone = new(), _source = new();
    private readonly TextBox _invoice = new(), _day = new(), _time = new();
    private readonly DateTimePicker _orderDate = new(), _deliveryDate = new();
    private readonly TextBox _last = new(), _first = new(), _addr = new(), _city = new(), _state = new(), _zip = new();
    private readonly TextBox _home = new(), _work = new(), _lastYear = new(), _directions = new(), _special = new();
    private readonly TextBox _otherAmount = new();
    private readonly Label _subTotal = new(), _tax = new(), _total = new();
    private readonly Dictionary<int, NumericUpDown> _qty = new();
    private readonly Dictionary<int, Label> _amount = new();
    private readonly Dictionary<int, Label> _price = new();
    private readonly Dictionary<int, Label> _name = new();

    private IReadOnlyList<Product> _products = Catalog.Defaults();
    private decimal _taxRate = Catalog.DefaultTaxRate;
    private Order _order = new();
    private bool _loading;
    private Font _boldFont = null!;

    private static int P(int twips) => (int)Math.Round(twips / 15.0); // twips -> pixels at 96 dpi

    public OrderEditor()
    {
        AutoScaleMode = AutoScaleMode.Font;
        Font = new Font("Segoe UI", 9f);
        _boldFont = new Font(Font, FontStyle.Bold);
        BackColor = Color.White;
        Size = new Size(P(9300), P(14000));

        Lbl(_company, InvoicePrinter.CompanyLines[0], 0, P(60), P(9000), 34, new Font("Baskerville Old Face", 18f, FontStyle.Bold), ContentAlignment.MiddleCenter);
        Lbl(_address, InvoicePrinter.CompanyLines[1], P(1900), P(620), P(5200), 18, new Font("Baskerville Old Face", 10f), ContentAlignment.MiddleCenter);
        Lbl(_phone, InvoicePrinter.CompanyLines[2], P(1900), P(880), P(5200), 18, new Font("Baskerville Old Face", 10f), ContentAlignment.MiddleCenter);

        Caption("Invoice #", 0, P(620), P(1000));
        Box(_invoice, P(1000), P(600), P(900));
        Caption("Order Date", P(6900), P(560), P(1500));
        Date(_orderDate, P(6900), P(800), P(1900));
        Lbl(_source, "", P(6900), P(330), P(2200), 16, new Font(Font, FontStyle.Italic), ContentAlignment.MiddleLeft);
        _source.ForeColor = Color.DarkRed;

        Caption("Delivery Date", P(540), P(1200), P(2000));
        Date(_deliveryDate, P(540), P(1500), P(2700));
        Caption("Delivery Day", P(3780), P(1200), P(1500));
        Box(_day, P(3780), P(1500), P(1600));
        Caption("Delivery Time", P(7020), P(1200), P(1560));
        Box(_time, P(7020), P(1500), P(1560));

        Caption("Last Name", P(120), P(2010), P(1500)); Box(_last, P(1680), P(1980), P(2880));
        Caption("First Name", P(4700), P(2010), P(1300)); Box(_first, P(6000), P(1980), P(2580));
        Caption("Address", P(120), P(2490), P(1500)); Box(_addr, P(1680), P(2460), P(6900));
        Caption("City", P(120), P(2970), P(1500)); Box(_city, P(1680), P(2940), P(2280));
        Caption("State", P(4080), P(2970), P(720)); Box(_state, P(4800), P(2940), P(900));
        Caption("Zip", P(6000), P(2970), P(540)); Box(_zip, P(6600), P(2940), P(1980));
        Caption("Home phone", P(120), P(3390), P(1500)); Box(_home, P(1680), P(3360), P(2580));
        Caption("Work Phone", P(4700), P(3390), P(1300)); Box(_work, P(6000), P(3360), P(2580));

        Caption("Qty", P(1920), P(3760), P(900)).TextAlign = ContentAlignment.MiddleCenter;
        Caption("Price", P(5000), P(3760), P(1100)).TextAlign = ContentAlignment.MiddleRight;
        Caption("Amount", P(7000), P(3760), P(1580)).TextAlign = ContentAlignment.MiddleRight;
        // Product rows are created in SetProducts.

        Caption("Sub-Total", P(240), P(9150), P(1300));
        Lbl(_subTotal, "", P(1500), P(9120), P(1300), 22, new Font(Font, FontStyle.Bold), ContentAlignment.MiddleRight);
        Caption("Tax", P(3100), P(9150), P(600));
        Lbl(_tax, "", P(3600), P(9120), P(1300), 22, new Font(Font, FontStyle.Bold), ContentAlignment.MiddleRight);
        Caption("TOTAL", P(5640), P(9140), P(1100)).Font = new Font(Font.FontFamily, 11f, FontStyle.Bold);
        Lbl(_total, "", P(6700), P(9110), P(1880), 24, new Font(Font.FontFamily, 11f, FontStyle.Bold), ContentAlignment.MiddleRight);

        Caption("Last Year Purchase:", P(120), P(9870), P(2160));
        Box(_lastYear, P(2280), P(9840), P(6300));
        Caption("Directions", P(120), P(10350), P(2100));
        Box(_directions, P(2280), P(10320), P(6300), P(1520));
        Caption("Special Instructions", P(120), P(11970), P(2160));
        Box(_special, P(2280), P(11940), P(6300), P(760));

        var disclaimer = Lbl(new Label(), InvoicePrinter.Disclaimer, 0, P(12780), P(8640), 34, new Font(Font, FontStyle.Italic), ContentAlignment.MiddleCenter);
        disclaimer.ForeColor = Color.DimGray;
        Lbl(new Label(), InvoicePrinter.ThankYou, P(1900), P(13300), P(5200), 26, new Font("Lucida Calligraphy", 11f), ContentAlignment.MiddleCenter);

        _otherAmount.TextAlign = HorizontalAlignment.Right;
        _otherAmount.Validating += (_, e) =>
        {
            if (!TryParseMoney(_otherAmount.Text, out decimal _)) { e.Cancel = true; _otherAmount.SelectAll(); }
        };
        _otherAmount.Leave += (_, _) => { if (TryParseMoney(_otherAmount.Text, out var m)) _otherAmount.Text = m.ToString("0.00"); };
    }

    /// <summary>Build (or rebuild) the product lines, e.g. after prices change.</summary>
    public void SetProducts(IReadOnlyList<Product> products, decimal taxRate)
    {
        foreach (var c in _qty.Values.Cast<Control>().Concat(_amount.Values).Concat(_price.Values).Concat(_name.Values))
        { Controls.Remove(c); c.Dispose(); }
        _qty.Clear(); _amount.Clear(); _price.Clear(); _name.Clear();
        Controls.Remove(_otherAmount);

        _products = products;
        _taxRate = taxRate;
        int top = 3960, step = 420;
        int tab = 100;
        foreach (var p in products)
        {
            var q = new NumericUpDown
            {
                Location = new Point(P(1920), P(top) - 2), Width = P(900), Minimum = -9999, Maximum = 99999,
                TextAlign = HorizontalAlignment.Center, TabIndex = tab++,
            };
            q.ValueChanged += (_, _) => OnEdited();
            q.Enter += (_, _) => q.Select(0, q.Text.Length);
            Controls.Add(q); _qty[p.Slot] = q;

            _name[p.Slot] = Lbl(new Label(), p.Name, P(2880), P(top), P(3000), 20, null, ContentAlignment.MiddleLeft);
            _price[p.Slot] = Lbl(new Label(), p.IsManualAmount ? "" : p.Price.ToString("C"), P(5000), P(top), P(1100), 20, null, ContentAlignment.MiddleRight);
            _price[p.Slot].ForeColor = Color.DimGray;

            if (p.IsManualAmount)
            {
                _otherAmount.Location = new Point(P(7400), P(top) - 2);
                _otherAmount.Width = P(1180);
                _otherAmount.TabIndex = tab++;
                Controls.Add(_otherAmount);
            }
            else
            {
                _amount[p.Slot] = Lbl(new Label(), "", P(7000), P(top), P(1580), 20, null, ContentAlignment.MiddleRight);
            }
            top += step;
        }
        _otherAmount.TextChanged -= OtherChanged;
        _otherAmount.TextChanged += OtherChanged;
        _lastYear.TabIndex = tab++; _directions.TabIndex = tab++; _special.TabIndex = tab++;
        Bind(_order);
    }

    private void OtherChanged(object? s, EventArgs e) => OnEdited();

    public Order Order => _order;

    public void Bind(Order o)
    {
        _loading = true;
        try
        {
            _order = o;
            _source.Text = o.Source == Sources.Archive ? "1996-2004 archive record" : (o.Id == 0 ? "New order (not saved)" : "");
            _invoice.Text = o.InvoiceNo?.ToString() ?? "";
            SetDate(_orderDate, o.OrderDate);
            SetDate(_deliveryDate, o.DeliveryDate);
            _day.Text = o.DeliveryDay; _time.Text = o.DeliveryTime;
            _last.Text = o.LastName; _first.Text = o.FirstName; _addr.Text = o.Address; _city.Text = o.City;
            _state.Text = o.State; _zip.Text = o.Zip; _home.Text = o.HomePhone; _work.Text = o.WorkPhone;
            _lastYear.Text = o.LastYearPurchase; _directions.Text = o.Directions; _special.Text = o.SpecialInstructions;
            foreach (var (slot, box) in _qty)
                box.Value = Math.Clamp(o.Qty.GetValueOrDefault(slot), (int)box.Minimum, (int)box.Maximum);
            _otherAmount.Text = o.OtherAmount == 0 ? "" : o.OtherAmount.ToString("0.00");
        }
        finally { _loading = false; }
        RefreshAmounts();
    }

    /// <summary>Copy what's on screen into the order. Returns an error message, or null when valid.</summary>
    public string? ReadInto(Order o)
    {
        if (!TryParseMoney(_otherAmount.Text, out var other)) return "The \"Other\" amount isn't a valid dollar amount.";
        string inv = _invoice.Text.Trim();
        if (inv.Length > 0 && !int.TryParse(inv, out _)) return "Invoice # must be a number.";
        o.InvoiceNo = inv.Length > 0 ? int.Parse(inv) : null;
        o.OrderDate = GetDate(_orderDate);
        o.DeliveryDate = GetDate(_deliveryDate);
        o.DeliveryDay = _day.Text.Trim(); o.DeliveryTime = _time.Text.Trim();
        o.LastName = _last.Text.Trim(); o.FirstName = _first.Text.Trim(); o.Address = _addr.Text.Trim();
        o.City = _city.Text.Trim(); o.State = _state.Text.Trim(); o.Zip = _zip.Text.Trim();
        o.HomePhone = _home.Text.Trim(); o.WorkPhone = _work.Text.Trim();
        o.LastYearPurchase = _lastYear.Text.Trim(); o.Directions = _directions.Text.TrimEnd(); o.SpecialInstructions = _special.Text.TrimEnd();
        foreach (var (slot, box) in _qty) o.Qty[slot] = (int)box.Value;
        o.OtherAmount = other;
        return null;
    }

    public void FocusLastName() => _last.Focus();

    private void OnEdited()
    {
        if (_loading) return;
        RefreshAmounts();
        Changed?.Invoke(this, EventArgs.Empty);
    }

    private void RefreshAmounts()
    {
        var temp = new Order();
        foreach (var (slot, box) in _qty) temp.Qty[slot] = (int)box.Value;
        temp.OtherAmount = TryParseMoney(_otherAmount.Text, out var m) ? m : 0;
        foreach (var p in _products)
        {
            if (_amount.TryGetValue(p.Slot, out var lbl))
            {
                decimal a = temp.LineAmount(p);
                lbl.Text = a == 0 ? "" : a.ToString("C");
            }
            bool used = temp.Qty.GetValueOrDefault(p.Slot) != 0 || temp.LineAmount(p) != 0;
            if (_name.TryGetValue(p.Slot, out var n)) n.Font = used ? _boldFont : Font;
        }
        var t = temp.ComputeTotals(_products, _taxRate);
        _subTotal.Text = t.SubTotal.ToString("C");
        _tax.Text = t.Tax.ToString("C");
        _total.Text = t.Total.ToString("C");
    }

    private static bool TryParseMoney(string text, out decimal value)
    {
        text = text.Trim().Replace("$", "").Replace(",", "");
        if (text.Length == 0) { value = 0; return true; }
        return decimal.TryParse(text, NumberStyles.Number, CultureInfo.CurrentCulture, out value);
    }

    // ---------- layout helpers ----------

    private Label Caption(string text, int x, int y, int w)
    {
        var l = Lbl(new Label(), text, x, y, w, 18, new Font(Font, FontStyle.Bold), ContentAlignment.MiddleLeft);
        return l;
    }

    private Label Lbl(Label l, string text, int x, int y, int w, int h, Font? font, ContentAlignment align)
    {
        l.Text = text; l.Location = new Point(x, y); l.Size = new Size(w, h); l.TextAlign = align;
        l.AutoSize = false; l.BackColor = Color.Transparent;
        if (font != null) l.Font = font;
        Controls.Add(l);
        return l;
    }

    private void Box(TextBox t, int x, int y, int w, int h = 0)
    {
        t.Location = new Point(x, y - 2); t.Width = w;
        if (h > 0) { t.Multiline = true; t.Height = h; t.ScrollBars = ScrollBars.Vertical; t.AcceptsReturn = true; }
        t.TextChanged += (_, _) => OnEdited();
        Controls.Add(t);
    }

    private void Date(DateTimePicker d, int x, int y, int w)
    {
        d.Location = new Point(x, y - 2); d.Width = w;
        d.Format = DateTimePickerFormat.Custom; d.CustomFormat = "ddd  M/d/yyyy";
        d.ShowCheckBox = true;
        d.ValueChanged += (_, _) => OnEdited();
        Controls.Add(d);
    }

    private static void SetDate(DateTimePicker d, DateTime? value)
    {
        if (value is DateTime v && v >= d.MinDate && v <= d.MaxDate) { d.Value = v; d.Checked = true; }
        else { d.Value = DateTime.Today; d.Checked = false; }
    }

    private static DateTime? GetDate(DateTimePicker d) => d.Checked ? d.Value.Date : null;
}
