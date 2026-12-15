# WinHealthScan

A read-only PowerShell tool that scans a Windows PC and its event logs, finds problems, and explains what to do about them.

## How to run it

1. Download `WinHealthScan.ps1` and `Run-WinHealthScan.bat` into the same folder.
2. Double-click **`Run-WinHealthScan.bat`**. It asks for administrator rights, runs the scan and opens the HTML report.

Or run it from an **Administrator** PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\WinHealthScan.ps1
```

| Option | Meaning |
|---|---|
| `-Days 30` | How many days of event-log history to analyse (default 7). |
| `-Deep` | Also runs `sfc /verifyonly` to check for corrupted system files (adds several minutes). |
| `-OutputPath C:\Reports` | Where to save the reports (default: `Reports` next to the script). |
| `-NoOpen` | Don't open the report in the browser when the scan finishes. |

Works with Windows PowerShell 5.1 (built into Windows 10/11) and PowerShell 7. Without admin rights the scan still runs but skips some checks.

## What it checks

| Area | Checks |
|---|---|
| **Event logs** | Blue screens (BugCheck), unexpected shutdowns (Kernel-Power 41 / 6008), WHEA hardware errors, disk bad blocks and I/O retries, NTFS corruption, storage-controller resets, display-driver crashes, driver load failures, service crashes, low virtual memory, CPU throttling, Windows Update failures, app crashes and hangs. Errors it doesn't recognise are grouped and listed by how often they recur. Known noise (DCOM 10016) is ignored. |
| **Storage** | Free space on each drive, physical disk health, SMART failure prediction, SSD wear, disk temperature, uncorrected read/write errors, volumes flagged dirty. |
| **Performance** | Memory and commit usage, CPU load, the heaviest processes, number of startup programs, temp-folder size. |
| **Drivers & services** | Devices with problems in Device Manager, automatic services that aren't running. |
| **Security** | Antivirus enabled, real-time protection and definition age (Defender or third-party), recent threat detections, firewall profiles. |
| **Updates** | Date of the last successful update, recently failed updates, pending restart. |
| **System** | Uptime, crash dump files, the Windows reliability index, Windows component-store health (DISM), battery wear, thermal-zone temperatures, network adapter, gateway and DNS. |

## Output

- **Console:** a colour-coded list of findings with what to do about each one.
- **`HealthReport_<PC>_<time>.html`:** the full report, with a health score, findings you can filter by severity, system details and the event-log entries behind each finding.
- **`.json`:** the same findings in machine-readable form.
- **`_events.csv`:** every event-log entry behind the findings.

Severities are **Critical** (fix soon, e.g. a failing disk or blue screens), **Warning** (worth looking at) and **Info**. The health score starts at 100 and loses 15 points per critical finding and 4 per warning.

The scan changes nothing on your computer. It only reads logs, settings and hardware status.
