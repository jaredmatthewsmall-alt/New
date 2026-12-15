using System.Drawing.Printing;

namespace MetkerDelivery;

public sealed class MainForm : Form
{
    private readonly AppSettings _settings = AppSettings.Load();
    private Database? _db;
    private List<Product> _products = Catalog.Defaults();
    private decimal _taxRate = Catalog.DefaultTaxRate;
    private readonly InvoicePrinter _printer;

    private readonly OrderEditor _editor = new();
    private readonly Panel _editorHost = new() { Dock = DockStyle.Fill, AutoScroll = true, BackColor = SystemColors.ControlDark };
    private readonly DataGridView _grid = new();
    private readonly TextBox _search = new() { PlaceholderText = "Search name, address, phone or invoice #" };
    private readonly CheckBox _useDates = new() { Text = "Delivery dates", AutoSize = true };
    private readonly DateTimePicker _from = new() { Format = DateTimePickerFormat.Short, Width = 100 };
    private readonly DateTimePicker _to = new() { Format = DateTimePickerFormat.Short, Width = 100 };
    private readonly CheckBox _archive = new() { Text = "Include 1996-2004 archive", AutoSize = true };
    private readonly ToolStripStatusLabel _status = new() { Spring = true, TextAlign = ContentAlignment.MiddleLeft };
    private readonly ToolStripStatusLabel _dbLabel = new();
    private readonly System.Windows.Forms.Timer _searchTimer = new() { Interval = 350 };
    /// <summary>Checks every few seconds for changes saved on other computers.</summary>
    private readonly System.Windows.Forms.Timer _syncTimer = new() { Interval = 5000 };
    private long _lastChangeCounter = -1;
    private string _pricesSignature = "";
    private bool _warnedOtherChange;

    private List<OrderSummary> _list = new();
    private Order _current = new();
    private bool _dirty, _suppressSelect;

    public MainForm()
    {
        Text = "Metker Delivery";
        Font = new Font("Segoe UI", 9f);
        Size = new Size(1280, 900);
        StartPosition = FormStartPosition.CenterScreen;
        KeyPreview = true;

        _printer = new InvoicePrinter(() => _products, () => _taxRate);

        BuildMenu();
        BuildLayout();

        _editor.Changed += (_, _) => SetDirty(true);
        _searchTimer.Tick += (_, _) => { _searchTimer.Stop(); RefreshList(); };
        _search.TextChanged += (_, _) => { _searchTimer.Stop(); _searchTimer.Start(); };
        _search.KeyDown += (_, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; _searchTimer.Stop(); RefreshList(); } };
        _useDates.CheckedChanged += (_, _) => { _from.Enabled = _to.Enabled = _useDates.Checked; RefreshList(); };
        _from.ValueChanged += (_, _) => { if (_to.Value < _from.Value) _to.Value = _from.Value; if (_useDates.Checked) RefreshList(); };
        _to.ValueChanged += (_, _) => { if (_useDates.Checked) RefreshList(); };
        _archive.CheckedChanged += (_, _) => RefreshList();
        _from.Enabled = _to.Enabled = false;

        _syncTimer.Tick += (_, _) => SyncWithOtherComputers();
        Activated += (_, _) => SyncWithOtherComputers();
        Shown += (_, _) => { StartUp(); _syncTimer.Start(); };
        FormClosing += (_, e) => { if (!ConfirmLeave()) e.Cancel = true; };
    }

    // ================= layout =================

    private void BuildMenu()
    {
        var menu = new MenuStrip();
        var file = new ToolStripMenuItem("&File");
        file.DropDownItems.Add("&Open Database...", null, (_, _) => OpenDatabaseDialog());
        file.DropDownItems.Add("&Import from Access (.accdb)...", null, (_, _) => ImportFromAccess());
        file.DropDownItems.Add("&Share Database on Network...", null, (_, _) => ShareOnNetwork());
        file.DropDownItems.Add("New &Empty Database...", null, (_, _) => NewDatabaseDialog());
        file.DropDownItems.Add("&Back Up Database...", null, (_, _) => BackupDialog());
        file.DropDownItems.Add(new ToolStripSeparator());
        file.DropDownItems.Add("E&xit", null, (_, _) => Close());

        var order = new ToolStripMenuItem("&Order");
        order.DropDownItems.Add(Item("&New Order", Keys.Control | Keys.N, (_, _) => NewOrder(false)));
        order.DropDownItems.Add(Item("New Order for &Same Customer", Keys.Control | Keys.Shift | Keys.N, (_, _) => NewOrder(true)));
        order.DropDownItems.Add(Item("&Save", Keys.Control | Keys.S, (_, _) => SaveCurrent()));
        order.DropDownItems.Add(Item("&Undo Changes", Keys.None, (_, _) => UndoChanges()));
        order.DropDownItems.Add(Item("&Delete Order", Keys.None, (_, _) => DeleteCurrent()));
        order.DropDownItems.Add(new ToolStripSeparator());
        order.DropDownItems.Add(Item("&Previous", Keys.Control | Keys.Up, (_, _) => MoveBy(-1)));
        order.DropDownItems.Add(Item("Ne&xt", Keys.Control | Keys.Down, (_, _) => MoveBy(+1)));
        order.DropDownItems.Add(Item("&Find...", Keys.Control | Keys.F, (_, _) => { _search.Focus(); _search.SelectAll(); }));

        var print = new ToolStripMenuItem("&Print");
        print.DropDownItems.Add(Item("&Print This Order...", Keys.Control | Keys.P, (_, _) => PrintCurrent(preview: false)));
        print.DropDownItems.Add(Item("Print Pre&view", Keys.None, (_, _) => PrintCurrent(preview: true)));
        print.DropDownItems.Add(new ToolStripSeparator());
        print.DropDownItems.Add(Item("Print &All Listed Orders...", Keys.None, (_, _) => PrintListed(preview: false)));
        print.DropDownItems.Add(Item("Pre&view All Listed Orders", Keys.None, (_, _) => PrintListed(preview: true)));
        print.DropDownItems.Add(new ToolStripSeparator());
        print.DropDownItems.Add(Item("Page Set&up...", Keys.None, (_, _) =>
        {
            using var d = new PageSetupDialog { Document = _printer.Document, EnableMetric = false };
            d.ShowDialog(this);
        }));

        var tools = new ToolStripMenuItem("&Tools");
        tools.DropDownItems.Add("&Prices && Tax...", null, (_, _) => EditPrices());

        var help = new ToolStripMenuItem("&Help");
        help.DropDownItems.Add("&About", null, (_, _) => MessageBox.Show(this,
            "Metker Delivery 1.0\nDelivery orders and invoices for Metker - E.C.H., Inc.\n\n" +
            "Replaces the Microsoft Access \"Metker ECH Database\".\nDatabase file:\n" + (_db?.Path ?? "(none)"),
            "About Metker Delivery"));

        menu.Items.AddRange(new ToolStripItem[] { file, order, print, tools, help });
        MainMenuStrip = menu;

        var bar = new ToolStrip { GripStyle = ToolStripGripStyle.Hidden, ImageScalingSize = new Size(16, 16) };
        bar.Items.Add(Btn("New Order", (_, _) => NewOrder(false)));
        bar.Items.Add(Btn("New for Same Customer", (_, _) => NewOrder(true)));
        bar.Items.Add(Btn("Save", (_, _) => SaveCurrent()));
        bar.Items.Add(Btn("Delete", (_, _) => DeleteCurrent()));
        bar.Items.Add(new ToolStripSeparator());
        bar.Items.Add(Btn("|<", (_, _) => MoveTo(0), "First"));
        bar.Items.Add(Btn("<", (_, _) => MoveBy(-1), "Previous"));
        bar.Items.Add(Btn(">", (_, _) => MoveBy(+1), "Next"));
        bar.Items.Add(Btn(">|", (_, _) => MoveTo(_list.Count - 1), "Last"));
        bar.Items.Add(new ToolStripSeparator());
        bar.Items.Add(Btn("Print...", (_, _) => PrintCurrent(false)));
        bar.Items.Add(Btn("Print Preview", (_, _) => PrintCurrent(true)));
        bar.Items.Add(Btn("Print All Listed...", (_, _) => PrintListed(false)));

        var status = new StatusStrip();
        status.Items.Add(_status);
        status.Items.Add(_dbLabel);

        Controls.Add(bar);
        Controls.Add(menu);
        Controls.Add(status);
        bar.Dock = DockStyle.Top;
        menu.Dock = DockStyle.Top;
        // Docking order: menu above toolbar.
        Controls.SetChildIndex(menu, Controls.Count - 1);
    }

    private static ToolStripMenuItem Item(string text, Keys keys, EventHandler click)
    {
        var i = new ToolStripMenuItem(text, null, click);
        if (keys != Keys.None) i.ShortcutKeys = keys;
        return i;
    }

    private static ToolStripButton Btn(string text, EventHandler click, string? tip = null) =>
        new(text, null, click) { DisplayStyle = ToolStripItemDisplayStyle.Text, ToolTipText = tip ?? text };

    private void BuildLayout()
    {
        var split = new SplitContainer { Dock = DockStyle.Fill, FixedPanel = FixedPanel.Panel1, SplitterWidth = 6 };

        var filters = new TableLayoutPanel { Dock = DockStyle.Top, AutoSize = true, ColumnCount = 1, Padding = new Padding(4) };
        _search.Dock = DockStyle.Fill;
        var dates = new FlowLayoutPanel { AutoSize = true, WrapContents = false, Margin = new Padding(0) };
        dates.Controls.Add(_useDates);
        dates.Controls.Add(_from);
        dates.Controls.Add(new Label { Text = "to", AutoSize = true, Padding = new Padding(0, 5, 0, 0) });
        dates.Controls.Add(_to);
        var today = new Button { Text = "Today", AutoSize = true, Height = 23 };
        today.Click += (_, _) => { _from.Value = _to.Value = DateTime.Today; _useDates.Checked = true; RefreshList(); };
        dates.Controls.Add(today);
        filters.Controls.Add(_search);
        filters.Controls.Add(dates);
        filters.Controls.Add(_archive);

        _grid.Dock = DockStyle.Fill;
        _grid.ReadOnly = true;
        _grid.AllowUserToAddRows = false; _grid.AllowUserToDeleteRows = false; _grid.AllowUserToResizeRows = false;
        _grid.SelectionMode = DataGridViewSelectionMode.FullRowSelect;
        _grid.MultiSelect = false;
        _grid.RowHeadersVisible = false;
        _grid.VirtualMode = true;
        _grid.BackgroundColor = SystemColors.Window;
        _grid.AutoSizeRowsMode = DataGridViewAutoSizeRowsMode.None;
        _grid.RowTemplate.Height = 22;
        void Col(string h, int w) => _grid.Columns.Add(new DataGridViewTextBoxColumn { HeaderText = h, Width = w, SortMode = DataGridViewColumnSortMode.NotSortable });
        Col("Invoice", 60); Col("Delivery", 82); Col("Last Name", 110); Col("First Name", 90); Col("Address", 160); Col("City", 90); Col("Phone", 100);
        _grid.CellValueNeeded += (_, e) =>
        {
            if (e.RowIndex >= _list.Count) return;
            var s = _list[e.RowIndex];
            e.Value = e.ColumnIndex switch
            {
                0 => s.InvoiceNo?.ToString(),
                1 => s.DeliveryDate?.ToString("M/d/yyyy"),
                2 => s.LastName, 3 => s.FirstName, 4 => s.Address, 5 => s.City, 6 => s.Phone, _ => null,
            };
        };
        _grid.CellFormatting += (_, e) =>
        {
            if (e.RowIndex < _list.Count && _list[e.RowIndex].Source == Sources.Archive) e.CellStyle!.ForeColor = Color.Gray;
        };
        _grid.SelectionChanged += (_, _) =>
        {
            if (_suppressSelect || _grid.CurrentRow is null || _grid.CurrentRow.Index >= _list.Count) return;
            var s = _list[_grid.CurrentRow.Index];
            if (s.Id == _current.Id) return;
            if (!ConfirmLeave()) { SelectRowFor(_current.Id); return; }
            ShowOrder(s.Id);
        };

        split.Panel1.Controls.Add(_grid);
        split.Panel1.Controls.Add(filters);

        _editor.Location = new Point(12, 12);
        _editorHost.Controls.Add(_editor);
        _editorHost.Padding = new Padding(12);
        split.Panel2.Controls.Add(_editorHost);

        Controls.Add(split);
        split.BringToFront();
        Load += (_, _) => { split.SplitterDistance = 560; };
    }

    // ================= database =================

    private void StartUp()
    {
        string? path = _settings.DatabasePath;
        if (path != null && File.Exists(path)) { TryOpen(path); return; }

        var import = new TaskDialogCommandLinkButton("Import from the Access database (.accdb)", "Reads Table1 and Table11 from the old Metker ECH Access file.");
        var open = new TaskDialogCommandLinkButton("Open a Metker Delivery database (.db)",
            "Use a database that was already converted, or the shared one in a network folder that other computers use.");
        var empty = new TaskDialogCommandLinkButton("Start with an empty database");
        var page = new TaskDialogPage
        {
            Caption = "Metker Delivery",
            Heading = "Welcome to Metker Delivery",
            Text = "Choose where your orders come from. You can change this later from the File menu.",
            Buttons = { import, open, empty },
            AllowCancel = true,
        };
        var result = TaskDialog.ShowDialog(this, page);
        if (result == import) ImportFromAccess();
        else if (result == open) OpenDatabaseDialog();
        else if (result == empty) TryOpen(AppSettings.DefaultDatabasePath);
        if (_db is null) { _status.Text = "No database open. Use the File menu to open or import one."; }
    }

    private bool TryOpen(string path)
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path))!);
            var db = new Database(path);
            _db = db;
            _settings.DatabasePath = path;
            _settings.Save();
            ReloadPrices();
            _dbLabel.Text = path;
            _lastChangeCounter = db.ChangeCounter();
            try { if (db.DailyBackup() is string b) _status.Text = "Daily backup saved: " + b; }
            catch (Exception ex) { _status.Text = "Daily backup failed: " + ex.Message; }
            _current = new Order();
            SetDirty(false);
            RefreshList();
            if (_list.Count > 0) ShowOrder(_list[0].Id); else NewOrder(false);
            return true;
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, $"Couldn't open {path}:\n\n{ex.Message}", "Metker Delivery", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return false;
        }
    }

    private void ReloadPrices()
    {
        if (_db is null) return;
        _products = _db.LoadProducts();
        _taxRate = _db.TaxRate;
        _pricesSignature = PriceSignature(_products, _taxRate);
        _editor.SetProducts(_products, _taxRate);
    }

    private void OpenDatabaseDialog()
    {
        if (!ConfirmLeave()) return;
        using var d = new OpenFileDialog
        {
            Filter = "Metker Delivery database (*.db)|*.db|All files (*.*)|*.*",
            Title = "Open Metker Delivery database (it can be in a shared network folder)",
        };
        if (d.ShowDialog(this) == DialogResult.OK) TryOpen(d.FileName);
    }

    private void NewDatabaseDialog()
    {
        if (!ConfirmLeave()) return;
        using var d = new SaveFileDialog { Filter = "Metker Delivery database (*.db)|*.db", FileName = "Metker Delivery.db", OverwritePrompt = true };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        if (File.Exists(d.FileName)) File.Delete(d.FileName);
        TryOpen(d.FileName);
    }

    private void BackupDialog()
    {
        if (_db is null) return;
        using var d = new SaveFileDialog
        {
            Filter = "Metker Delivery database (*.db)|*.db",
            FileName = $"Metker Delivery backup {DateTime.Now:yyyy-MM-dd}.db",
        };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        _db.Backup(d.FileName);
        _status.Text = "Backed up to " + d.FileName;
    }

    private async void ImportFromAccess()
    {
        if (!ConfirmLeave()) return;
        using var d = new OpenFileDialog { Filter = "Access database (*.accdb;*.mdb)|*.accdb;*.mdb", Title = "Choose the Metker ECH Access database" };
        if (d.ShowDialog(this) != DialogResult.OK) return;

        if (_db is null && !TryOpen(_settings.DatabasePath ?? AppSettings.DefaultDatabasePath)) return;
        var db = _db!;
        long existing = db.CountOrders();
        if (existing > 0)
        {
            var answer = MessageBox.Show(this,
                $"This replaces the {existing:N0} orders in\n{db.Path}\nwith the orders from the Access file.\n\n" +
                "A backup copy of the current database is saved next to it first.\n\nContinue?",
                "Import from Access", MessageBoxButtons.OKCancel, MessageBoxIcon.Warning);
            if (answer != DialogResult.OK) return;
            db.Backup(Path.Combine(Path.GetDirectoryName(db.Path)!, $"Metker Delivery before import {DateTime.Now:yyyy-MM-dd HHmmss}.db"));
        }

        UseWaitCursor = true; Enabled = false;
        try
        {
            var conn = AccessReader.OpenAccess(d.FileName);
            var progress = new Progress<int>(n => _status.Text = $"Importing... {n:N0} orders");
            var result = await Task.Run(() => Importer.Import(db, AccessReader.ReadRows(conn), progress));
            _current = new Order(); SetDirty(false);
            RefreshList();
            if (_list.Count > 0) ShowOrder(_list[0].Id);
            string msg = $"Imported {result.Current:N0} current orders (Table1) and {result.Archive:N0} archive orders from 1996-2004 (Table11).";
            if (result.Skipped > 0) msg += $"\n\n{result.Skipped} rows were skipped:\n" + string.Join("\n", result.Warnings.Take(10));
            _status.Text = msg.Split('\n')[0];
            MessageBox.Show(this, msg, "Import finished", MessageBoxButtons.OK, MessageBoxIcon.Information);
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "Import from Access", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally { Enabled = true; UseWaitCursor = false; }
    }

    private void EditPrices()
    {
        if (_db is null) return;
        using var f = new PricesForm(_products, _taxRate);
        if (f.ShowDialog(this) != DialogResult.OK) return;
        bool wasDirty = _dirty;
        var onScreen = new Order { Id = _current.Id, Source = _current.Source };
        _editor.ReadInto(onScreen);
        _db.SaveProducts(f.Products);
        _db.TaxRate = f.TaxRate;
        ReloadPrices();
        _editor.Bind(onScreen);
        _current = onScreen;
        SetDirty(wasDirty);
    }

    // ================= list & records =================

    private void RefreshList(long? selectId = null, bool keepScroll = false)
    {
        if (_db is null) return;
        _list = _db.Search(_search.Text, _useDates.Checked ? _from.Value.Date : null, _useDates.Checked ? _to.Value.Date : null, _archive.Checked);
        int firstRow = _grid.RowCount > 0 ? _grid.FirstDisplayedScrollingRowIndex : 0;
        _suppressSelect = true;
        try
        {
            _grid.RowCount = 0;
            _grid.RowCount = _list.Count;
            _grid.Invalidate();
            if (keepScroll && firstRow > 0 && firstRow < _list.Count) _grid.FirstDisplayedScrollingRowIndex = firstRow;
        }
        finally { _suppressSelect = false; }
        SelectRowFor(selectId ?? _current.Id, scrollTo: !keepScroll);
        _status.Text = $"{_list.Count:N0} order{(_list.Count == 1 ? "" : "s")} listed";
    }

    private void SelectRowFor(long id, bool scrollTo = true)
    {
        int i = _list.FindIndex(s => s.Id == id);
        _suppressSelect = true;
        try
        {
            _grid.ClearSelection();
            if (i >= 0)
            {
                if (scrollTo) _grid.CurrentCell = _grid.Rows[i].Cells[0];
                _grid.Rows[i].Selected = true;
            }
        }
        finally { _suppressSelect = false; }
    }

    private void ShowOrder(long id)
    {
        if (_db?.Load(id) is not Order o) return;
        _current = o;
        _editor.Bind(o);
        SetDirty(false);
        _warnedOtherChange = false;
        SelectRowFor(id);
        ShowLastSaved();
        _editorHost.AutoScrollPosition = Point.Empty;
    }

    private void MoveBy(int delta)
    {
        int i = _list.FindIndex(s => s.Id == _current.Id);
        MoveTo(i < 0 ? 0 : i + delta);
    }

    private void MoveTo(int index)
    {
        if (_list.Count == 0) return;
        index = Math.Clamp(index, 0, _list.Count - 1);
        if (_list[index].Id == _current.Id) return;
        if (!ConfirmLeave()) return;
        ShowOrder(_list[index].Id);
    }

    private void NewOrder(bool sameCustomer)
    {
        if (_db is null) return;
        if (!ConfirmLeave()) return;
        Order o;
        if (sameCustomer && _current.Id != 0)
        {
            o = _current.CopyCustomer(_products);
        }
        else
        {
            o = new Order { OrderDate = DateTime.Today, State = "OH" };
        }
        o.InvoiceNo = _db.NextInvoiceNo();
        _current = o;
        _editor.Bind(o);
        SetDirty(false);
        _grid.ClearSelection();
        _editorHost.AutoScrollPosition = Point.Empty;
        _editor.FocusLastName();
        _status.Text = sameCustomer ? "New order for the same customer. Last year's purchase was filled in." : "New order";
    }

    private bool SaveCurrent()
    {
        if (_db is null) return false;
        if (!ValidateChildren()) return false;
        string? error = _editor.ReadInto(_current);
        if (error != null) { MessageBox.Show(this, error, "Can't save", MessageBoxButtons.OK, MessageBoxIcon.Warning); return false; }
        if (_current.LastName.Length == 0 && _current.FirstName.Length == 0 && _current.Address.Length == 0)
        {
            MessageBox.Show(this, "Enter the customer's name or address before saving.", "Can't save", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return false;
        }
        int? askedInvoice = _current.InvoiceNo;
        bool isNew = _current.Id == 0;
        try
        {
            _db.Save(_current, _products, _taxRate);
        }
        catch (ConcurrencyException ex)
        {
            if (!ResolveConflict(ex)) return false;
        }
        SetDirty(false);
        _warnedOtherChange = false;
        _editor.Bind(_current);
        _lastChangeCounter = _db.ChangeCounter();
        RefreshList(_current.Id, keepScroll: !isNew);
        _status.Text = $"Saved invoice {_current.InvoiceNo} ({_current.LastName})";
        if (isNew && askedInvoice != null && askedInvoice != _current.InvoiceNo)
            MessageBox.Show(this, $"Invoice # {askedInvoice} was just used on another computer, so this order was saved as invoice # {_current.InvoiceNo}.",
                "Invoice number changed", MessageBoxButtons.OK, MessageBoxIcon.Information);
        return true;
    }

    /// <summary>
    /// Someone else saved or deleted this order while it was being edited here. Ask what to do.
    /// Returns true if the order ended up saved.
    /// </summary>
    private bool ResolveConflict(ConcurrencyException ex)
    {
        var db = _db!;
        if (ex.Deleted)
        {
            var r = MessageBox.Show(this, ex.Message + "\n\nSave your copy as a new order?", "Order was deleted",
                MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
            if (r != DialogResult.Yes) return false;
            _current.Id = 0;
            _current.Version = 0;
            db.Save(_current, _products, _taxRate);
            return true;
        }

        var mine = new TaskDialogCommandLinkButton("Save my changes", "Replace what the other person saved with what is on this screen.");
        var theirs = new TaskDialogCommandLinkButton("Show their version", "Discard my changes and load the order as it is now.");
        var cancel = new TaskDialogCommandLinkButton("Cancel", "Keep my changes on screen without saving.");
        var page = new TaskDialogPage
        {
            Caption = "Metker Delivery",
            Heading = "Someone else changed this order",
            Text = ex.Message + "\n\nTip: choose \"Show their version\" to see what changed, then re-enter your edit.",
            Icon = TaskDialogIcon.Warning,
            Buttons = { mine, theirs, cancel },
            AllowCancel = true,
        };
        var choice = TaskDialog.ShowDialog(this, page);
        if (choice == mine)
        {
            if (db.GetVersion(_current.Id) is not long v) return ResolveConflict(new ConcurrencyException(true, "", null));
            _current.Version = v;
            try { db.Save(_current, _products, _taxRate); return true; }
            catch (ConcurrencyException again) { return ResolveConflict(again); }
        }
        if (choice == theirs)
        {
            SetDirty(false);
            ShowOrder(_current.Id);
        }
        return false;
    }

    /// <summary>Pick up orders and prices saved on other computers.</summary>
    private void SyncWithOtherComputers()
    {
        if (_db is null || !Enabled || !ContainsFocus && WindowState == FormWindowState.Minimized) return;
        _syncTimer.Stop();
        try
        {
            // Prices or tax changed elsewhere.
            if (!_dirty)
            {
                var p = _db.LoadProducts(); var rate = _db.TaxRate;
                if (PriceSignature(p, rate) != _pricesSignature) { ReloadPrices(); _editor.Bind(_current); }
            }

            long counter = _db.ChangeCounter();
            if (counter == _lastChangeCounter) return;
            _lastChangeCounter = counter;

            if (_current.Id != 0)
            {
                long? v = _db.GetVersion(_current.Id);
                if (v != _current.Version)
                {
                    if (!_dirty)
                    {
                        if (v is null) { _status.Text = $"Invoice {_current.InvoiceNo} was deleted on another computer."; _current = new Order(); }
                        else
                        {
                            var pos = _editorHost.AutoScrollPosition;
                            ShowOrder(_current.Id);
                            _editorHost.AutoScrollPosition = new Point(-pos.X, -pos.Y);
                            _status.Text = $"Updated: invoice {_current.InvoiceNo} was changed by {_current.ModifiedBy}.";
                        }
                    }
                    else if (!_warnedOtherChange)
                    {
                        _warnedOtherChange = true;
                        _status.Text = v is null
                            ? "Warning: this order was deleted on another computer."
                            : "Warning: someone else just saved this order. You'll be asked what to do when you save.";
                        System.Media.SystemSounds.Exclamation.Play();
                    }
                }
            }
            if (!_search.Focused) RefreshList(keepScroll: true);
        }
        catch (Exception ex)
        {
            // Network folder briefly unavailable, etc. Try again on the next tick.
            _status.Text = "Can't reach the database right now: " + ex.Message;
        }
        finally { _syncTimer.Start(); }
    }

    private static string PriceSignature(IEnumerable<Product> products, decimal rate) =>
        rate + "|" + string.Join("|", products.Select(p => $"{p.Slot}:{p.Name}:{p.Price}:{p.SortOrder}"));

    private void ShowLastSaved()
    {
        _dbLabel.Text = (_current.ModifiedBy.Length > 0 && _current.Modified is DateTime m
            ? $"Last saved by {_current.ModifiedBy}, {m:g}   |   " : "") + _db?.Path;
    }

    /// <summary>Copy this database into a shared network folder and switch to it, so every computer uses one file.</summary>
    private void ShareOnNetwork()
    {
        if (_db is null || !ConfirmLeave()) return;
        using var d = new FolderBrowserDialog
        {
            Description = "Choose a shared network folder that every computer can open and change (for example \\\\OFFICE-PC\\Metker).",
            UseDescriptionForTitle = true,
            ShowNewFolderButton = true,
        };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        string target = Path.Combine(d.SelectedPath, "Metker Delivery.db");
        if (File.Exists(target))
        {
            var r = MessageBox.Show(this, $"{target} already exists.\n\nUse that existing shared database instead of copying this one over it?",
                "Share database", MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
            if (r == DialogResult.Cancel) return;
            if (r == DialogResult.Yes) { TryOpen(target); return; }
            File.Delete(target);
        }
        _db.Backup(target);
        if (!TryOpen(target)) return;
        MessageBox.Show(this,
            "This computer now uses the shared database:\n" + target + "\n\n" +
            "On each other computer: install Metker Delivery, then File > Open Database and choose that same file. " +
            "Everyone can then add and edit orders at the same time.\n\n" +
            "Your old local copy was left where it was and is no longer used.",
            "Database shared", MessageBoxButtons.OK, MessageBoxIcon.Information);
    }

    private void UndoChanges()
    {
        if (!_dirty) return;
        if (_current.Id != 0) ShowOrder(_current.Id);
        else { _editor.Bind(_current); SetDirty(false); }
    }

    private void DeleteCurrent()
    {
        if (_db is null) return;
        if (_current.Id == 0) { SetDirty(false); if (_list.Count > 0) ShowOrder(_list[0].Id); return; }
        var r = MessageBox.Show(this, $"Delete invoice {_current.InvoiceNo} for {_current.FirstName} {_current.LastName}?\n\nThis can't be undone.",
            "Delete order", MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2);
        if (r != DialogResult.Yes) return;
        int i = _list.FindIndex(s => s.Id == _current.Id);
        try { _db.Delete(_current.Id, _current.Version); }
        catch (ConcurrencyException ex)
        {
            MessageBox.Show(this, ex.Message + "\n\nIt was not deleted. The latest version is shown now; delete again if you still want to.",
                "Delete order", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            SetDirty(false);
            ShowOrder(_current.Id);
            return;
        }
        _lastChangeCounter = _db.ChangeCounter();
        SetDirty(false);
        _current = new Order();
        RefreshList();
        if (_list.Count > 0) ShowOrder(_list[Math.Clamp(i, 0, _list.Count - 1)].Id);
        else NewOrder(false);
    }

    /// <summary>Returns false if the user cancels. Offers to save unsaved changes.</summary>
    private bool ConfirmLeave()
    {
        if (!_dirty) return true;
        var r = MessageBox.Show(this, "Save changes to this order?", "Metker Delivery",
            MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
        if (r == DialogResult.Cancel) return false;
        if (r == DialogResult.Yes) return SaveCurrent();
        SetDirty(false);
        return true;
    }

    private void SetDirty(bool dirty)
    {
        _dirty = dirty;
        string who = _current.Id == 0 ? "New order" : $"Invoice {_current.InvoiceNo}";
        Text = $"Metker Delivery - {who}{(dirty ? " *" : "")}";
    }

    // ================= printing =================

    private void PrintCurrent(bool preview)
    {
        if (!ValidateChildren()) return;
        // Print what is on screen, saved or not.
        var o = new Order { Id = _current.Id, Source = _current.Source };
        string? error = _editor.ReadInto(o);
        if (error != null) { MessageBox.Show(this, error, "Print", MessageBoxButtons.OK, MessageBoxIcon.Warning); return; }
        Print(new[] { o }, preview);
    }

    private void PrintListed(bool preview)
    {
        if (_db is null || _list.Count == 0) { MessageBox.Show(this, "No orders are listed. Use the search or delivery dates to list the orders to print.", "Print"); return; }
        if (!ConfirmLeave()) return;
        if (_list.Count > 25)
        {
            var r = MessageBox.Show(this, $"That is {_list.Count:N0} orders ({_list.Count:N0} pages).\n\nTip: tick \"Delivery dates\" to list just one day's deliveries.\n\nContinue?",
                "Print all listed", MessageBoxButtons.OKCancel, MessageBoxIcon.Question);
            if (r != DialogResult.OK) return;
        }
        // Oldest invoice first, as a driver would work through the day.
        var orders = _list.AsEnumerable().Reverse().Select(s => _db.Load(s.Id)).OfType<Order>().ToList();
        Print(orders, preview);
    }

    private void Print(IReadOnlyList<Order> orders, bool preview)
    {
        _printer.SetOrders(orders);
        try
        {
            if (preview)
            {
                using var p = new PrintPreviewDialog { Document = _printer.Document, Width = 900, Height = 1000, UseAntiAlias = true };
                ((Form)p).WindowState = FormWindowState.Normal;
                p.ShowDialog(this);
            }
            else
            {
                using var d = new PrintDialog { Document = _printer.Document, UseEXDialog = true, AllowSomePages = false };
                if (d.ShowDialog(this) == DialogResult.OK) _printer.Document.Print();
            }
        }
        catch (InvalidPrinterException ex)
        {
            MessageBox.Show(this, "No printer is available.\n\n" + ex.Message, "Print", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing) { _printer.Dispose(); _searchTimer.Dispose(); _syncTimer.Dispose(); }
        base.Dispose(disposing);
    }
}
