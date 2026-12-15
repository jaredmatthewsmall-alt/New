// Usage: ImportCheck <Table1.csv> <Table11.csv> <output.db>   (sample/ holds made-up test rows)
// Builds a Metker Delivery database from CSV exports of the two Access tables
// (for example from `mdb-export metker.accdb Table1`) and checks the result.
using MetkerDelivery;

if (args.Length != 3) { Console.Error.WriteLine("usage: ImportCheck <Table1.csv> <Table11.csv> <output.db>"); return 2; }
if (File.Exists(args[2])) File.Delete(args[2]);
var db = new Database(args[2]);
var rows = Importer.ReadCsv(args[0], Importer.CurrentTable).Concat(Importer.ReadCsv(args[1], Importer.ArchiveTable));
var result = Importer.Import(db, rows);
Console.WriteLine($"Imported current={result.Current} archive={result.Archive} skipped={result.Skipped}");
foreach (var w in result.Warnings) Console.WriteLine("  warn: " + w);

int failures = 0;
void Check(bool ok, string what) { Console.WriteLine((ok ? "PASS " : "FAIL ") + what); if (!ok) failures++; }

var products = db.LoadProducts();
Check(products.Count == 12, "12 product lines");
Check(db.TaxRate == 0.065m, "tax rate 6.5%");

// Table1 row: invoice 17018, 4 x qty6 (Brown Dyed) + 6 x qty9 (Delivery).
var hit = db.Search("Sample 17018", null, null, false);
Check(hit.Count == 1, "search by name + invoice finds one order");
var o = db.Load(hit[0].Id)!;
Check(o.Qty[6] == 4 && o.Qty[9] == 6, "quantities carried over");
Check(o.DeliveryDate == new DateTime(2022, 3, 31), "two-digit year 22 -> 2022");
var t = o.ComputeTotals(products, db.TaxRate);
Check(t.SubTotal == 4 * 34m + 6 * 5m && t.Tax == 10.79m && t.Total == 176.79m, $"totals 166.00 / 10.79 / 176.79 (got {t.SubTotal}/{t.Tax}/{t.Total})");
Check(o.Directions.Length == 0 || !o.Directions.Contains('\n') || o.Directions.Contains("\r\n"), "line breaks are CR LF");

// Archive rows keep their own (overlapping) invoice numbers.
var arc = db.Search("Archiveperson", null, null, true).Where(s => s.Source == Sources.Archive).ToList();
Check(arc.Count >= 1 && arc.Any(a => a.InvoiceNo == 1), "archive invoice 1 present");
Check(db.Search("Archiveperson", null, null, false).All(s => s.Source != Sources.Archive), "archive hidden unless asked");

// Next invoice continues from the current table only.
Check(db.NextInvoiceNo() == 20816, $"next invoice 20816 (got {db.NextInvoiceNo()})");

// Round trip: new order, edit, delete.
var n = o.CopyCustomer(products);
n.InvoiceNo = db.NextInvoiceNo(); n.DeliveryDate = new DateTime(2027, 4, 1); n.Qty[3] = 5; n.OtherAmount = 12.5m; n.Qty[11] = 1;
db.Save(n);
var back = db.Load(n.Id)!;
Check(back.LastName == "Sample" && back.Qty[3] == 5 && back.OtherAmount == 12.5m && back.LastYearPurchase.Contains("4 Brown Dyed"), $"new order round-trips (last year: '{back.LastYearPurchase}')");
Check(db.Search(null, new DateTime(2027, 4, 1), new DateTime(2027, 4, 1), false).Count == 1, "delivery-date filter");
db.Delete(n.Id, db.Load(n.Id)!.Version);
Check(db.Load(n.Id) is null, "delete");

// ---------- several computers sharing the same file ----------
var pcA = new Database(args[2]);   // two independent connections to the same file,
var pcB = new Database(args[2]);   // like two computers opening it from a network folder
long counter0 = pcA.ChangeCounter();
var x = new Order { LastName = "Concurrency", FirstName = "Test", InvoiceNo = pcA.NextInvoiceNo() };
pcA.Save(x);
Check(pcB.ChangeCounter() > counter0, "other computer sees the change counter move");
var onA = pcA.Load(x.Id)!; var onB = pcB.Load(x.Id)!;
onA.Qty[3] = 4; pcA.Save(onA);                       // A saves first
onB.Qty[5] = 7;
bool conflict = false; string msg = "";
try { pcB.Save(onB); } catch (ConcurrencyException ce) { conflict = !ce.Deleted; msg = ce.Message; }
Check(conflict && msg.Contains(Database.CurrentUser), $"second save is refused, not silently overwritten ({msg})");
Check(pcA.Load(x.Id)!.Qty[3] == 4 && pcA.Load(x.Id)!.Qty[5] == 0, "first person's change kept");
onB.Version = pcB.GetVersion(x.Id)!.Value; pcB.Save(onB); // B chooses "overwrite"
Check(pcA.Load(x.Id)!.Qty[5] == 7, "overwrite after warning works");

// Two computers create new orders at the same time with the same suggested invoice number.
int suggested = pcA.NextInvoiceNo();
var na = new Order { LastName = "A", InvoiceNo = suggested };
var nb = new Order { LastName = "B", InvoiceNo = pcB.NextInvoiceNo() };
pcA.Save(na); pcB.Save(nb);
Check(na.InvoiceNo == suggested && nb.InvoiceNo == suggested + 1, $"no duplicate invoice numbers ({na.InvoiceNo}, {nb.InvoiceNo})");

// Delete of an order someone else just changed is refused.
var delA = pcA.Load(nb.Id)!; var chB = pcB.Load(nb.Id)!; chB.City = "Hartville"; pcB.Save(chB);
bool refused = false; try { pcA.Delete(nb.Id, delA.Version); } catch (ConcurrencyException) { refused = true; }
Check(refused && pcA.Load(nb.Id) != null, "delete refused when someone else changed the order");

// Edited from another computer while it was deleted.
var gone = pcA.Load(na.Id)!; pcB.Delete(na.Id, pcB.Load(na.Id)!.Version);
bool deletedSeen = false; try { pcA.Save(gone); } catch (ConcurrencyException ce) { deletedSeen = ce.Deleted; }
Check(deletedSeen, "saving an order deleted elsewhere is reported as deleted");

// Parallel writers: 4 threads x 25 new orders, all must land with unique invoice numbers.
var tasks = Enumerable.Range(0, 4).Select(k => Task.Run(() =>
{
    var mine = new Database(args[2]);
    for (int j = 0; j < 25; j++) mine.Save(new Order { LastName = $"Parallel{k}", InvoiceNo = mine.NextInvoiceNo() });
})).ToArray();
Task.WaitAll(tasks);
var par = pcA.Search("Parallel", null, null, false);
Check(par.Count == 100 && par.Select(p => p.InvoiceNo).Distinct().Count() == 100, $"100 orders from 4 simultaneous writers, unique invoice numbers ({par.Count})");
foreach (var id in new[] { x.Id, nb.Id }.Concat(par.Select(p => p.Id))) pcA.Delete(id, pcA.GetVersion(id)!.Value);

string daily = pcA.DailyBackup()!;
Check(daily != null && File.Exists(daily) && pcB.DailyBackup() == null, "one daily backup per day, shared by all computers");
Directory.Delete(Path.GetDirectoryName(daily)!, true);

Check(Importer.ToDate("01/00/00 00:00:00") is null, "impossible date -> empty");
Check(Importer.ToDate("02/25/97 00:00:00") == new DateTime(1997, 2, 25), "97 -> 1997");

string backup = args[2] + ".bak";
db.Backup(backup);
Check(new Database(backup).CountOrders() == result.Current + result.Archive, "backup holds every order");
File.Delete(backup);

Console.WriteLine(failures == 0 ? "ALL CHECKS PASSED" : $"{failures} CHECK(S) FAILED");
return failures == 0 ? 0 : 1;
