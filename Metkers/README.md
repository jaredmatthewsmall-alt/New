# Metker Delivery

A Windows program that replaces the Microsoft Access **Metker ECH Database**.
It keeps delivery orders for Metker - E.C.H., Inc., shows them on a form laid out like
the old Access "Main Form", and prints the delivery invoice. Several people can use
the same database at the same time from different computers on the office network.

## What's on the form

The original Access form was decoded so nothing changes for the people using it:

| Line | Access column | Product | Price |
|---|---|---|---|
| 1 | qty1 | Garden Soil | $38 |
| 2 | qty2 | Economy Mulch (Dbl. Shred) | $24 |
| 3 | qty3 | Bark Mulch (Dbl. Shred) | $31 |
| 4 | qty4 | Red Dyed | $34 |
| 5 | qty5 | Black Dyed | $34 |
| 6 | qty6 | Brown Dyed | $34 |
| 7 | qty7 | Limestone | $45 |
| 8 | qty8 | Gravel | $35 |
| 9 | qty13 | Gravel (3+4) | $50 |
| 10 | qty10 | Top-Soil (Screened) | $31 |
| 11 | qty11 / p11 | Other (In Special Instructions): amount typed in | |
| 12 | qty9 | Delivery / Truck | $5 |

Sales tax is 6.5%. Prices, product names and the tax rate can be changed under **Tools > Prices & Tax**.
As in Access, amounts are calculated from the current prices whenever an order is shown or printed.

The two Access tables are both kept:

* **Table1** (2006 on, the table behind the Access form): the current orders.
* **Table11** (1996-2004): kept as the **archive**. Its invoice numbers repeat Table1's, so archive
  orders are marked and hidden from the list unless **Include 1996-2004 archive** is ticked.

New invoice numbers continue from the highest current invoice number.

## Installing

1. Copy `Metker Delivery.exe` to each computer (for example to the Desktop). Nothing else is needed:
   it includes everything it needs, and it does not need Access.
2. Start it. The first time, it asks where the orders come from:
   * **Import from the Access database (.accdb)**: reads Table1 and Table11 from the old file.
     This uses the Access database engine that comes with Microsoft Access. On a computer without Access,
     use the ready-made `.db` file instead.
   * **Open a Metker Delivery database (.db)**: use an already-converted database, such as the shared one.

The program is 32-bit on purpose: the Access database engine installed with 32-bit Office only works
with 32-bit programs.

## Several people at the same time (network)

All computers open **one database file in a shared network folder**, the same way a shared Access
database works.

1. On one computer, use **File > Share Database on Network...** and pick a shared folder that every
   computer can read and write (for example `\\OFFICE-PC\Metker`). The program copies the database
   there and switches to it.
2. On every other computer: **File > Open Database...** and choose that same `Metker Delivery.db`.

What happens when people work at the same time:

* **Everyone sees each other's changes.** Each computer checks every 5 seconds and refreshes the
  order list. An order on screen that someone else saved is reloaded, if it has no unsaved edits here.
* **No one silently overwrites anyone.** If two people edit the same order, the second person to save
  is told who changed it and when, and can choose **Save my changes**, **Show their version** or **Cancel**.
  The status bar warns as soon as it notices someone else saved the order you are editing.
* **No duplicate invoice numbers.** If two people start new orders at the same moment, the second one
  saved gets the next free number, and the program says so.
* **Deletes are checked too.** An order that someone else changed after you opened it isn't deleted
  until you've seen the latest version.
* **Daily backups.** The first computer to open the database each day saves a copy in a `Backups`
  folder next to it. The last 30 days are kept. **File > Back Up Database...** makes one at any time.

Keep the database on a normal Windows shared folder or NAS on the office network. Don't put it in a
OneDrive, Dropbox or Google Drive folder: those sync copies of the file between computers instead of
sharing one file, and can lose changes.

## Using it

* **Find an order:** type in the search box (name, address, city, phone or invoice #). Several words
  narrow it down, e.g. `smith hartville`.
* **A day's deliveries:** tick **Delivery dates** (or press **Today**) to list just those orders, then
  **Print > Print All Listed Orders** to print one invoice per page.
* **Repeat customer:** open last year's order and click **New for Same Customer**. Name, address,
  phones and directions are copied and **Last Year Purchase** is filled in (e.g. "4 Brown Dyed (2022)").
* **Keyboard:** Ctrl+N new order, Ctrl+S save, Ctrl+P print, Ctrl+F search, Ctrl+Up/Down previous/next.
* Unsaved changes are never lost by accident: moving to another order or closing asks to save.

## Printing

**Print > Print This Order** prints what is on screen (saved or not) on one letter page:
company heading, invoice #, delivery date/day/time, customer, the product lines with quantities,
prices and amounts, sub-total, tax, total, last year's purchase, directions, special instructions,
the curb disclaimer and the thank-you line. **Print Preview** shows it first. **Page Setup** picks
the paper and margins.

## For developers

* `Metker Delivery/`: the Windows Forms app (.NET 8, C#). `Core/` holds the database, import
  and pricing code, which has no Windows dependency.
* `tests/ImportCheck/`: runs the real import and database code against CSV exports and checks it:
  totals, dates, search, invoice numbering, and simultaneous editing from several connections.
  `sample/` holds made-up rows. The real customer data is never committed (see `.gitignore`).
* Data is stored in a single SQLite file. Orders carry a `Version` that goes up on every save.
  Updates and deletes only succeed if the version is unchanged (optimistic locking). Writes take the
  lock up front (`BEGIN IMMEDIATE`) and wait up to 30 s for other computers. The rollback journal
  (not WAL) is used because WAL does not work across computers.

Build and test:

```bash
dotnet run --project tests/ImportCheck -- tests/ImportCheck/sample/Table1.csv tests/ImportCheck/sample/Table11.csv sample.db
```

```bash
dotnet publish "Metker Delivery/MetkerDelivery.csproj" -c Release -r win-x86 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -o publish
```

Every push that touches `Metkers/` is also built on Windows by GitHub Actions (`.github/workflows/metker-delivery.yml`).
It runs the tests, builds `Metker Delivery.exe` and renders a sample printed invoice. Both are kept as
the run's downloadable artifact.
