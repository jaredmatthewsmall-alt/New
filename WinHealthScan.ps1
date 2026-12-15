<#
.SYNOPSIS
    WinHealthScan - scans a Windows PC and its event logs to find problems.

.DESCRIPTION
    Runs a series of read-only health checks against the local computer:

      * Event logs (System / Application) - crashes, blue screens, unexpected
        shutdowns, disk & file-system errors, hardware (WHEA) errors, driver and
        service failures, thermal throttling, update failures, and recurring
        unknown errors.
      * Storage - free space, physical disk health, SMART failure prediction,
        reliability counters (wear, temperature, uncorrected errors), dirty volumes.
      * Memory / CPU - current load and the heaviest processes.
      * Device Manager - devices with driver/hardware problems.
      * Services - automatic services that are not running.
      * Security - antivirus status and signature age, firewall profiles, threats.
      * Windows Update - last successful install, recent failed updates.
      * System - uptime, pending reboot, crash dumps, reliability index,
        battery wear, temperatures, startup programs, temp-file bloat,
        network connectivity, Windows image health.

    Results are printed to the console and saved as an HTML report, a JSON file
    and a CSV of the analysed event-log entries.

    Nothing on the system is changed. Run from an elevated (Administrator)
    PowerShell for complete results - some checks need admin rights.

.PARAMETER Days
    How many days of event-log history to analyse. Default: 7.

.PARAMETER OutputPath
    Folder for the reports. Default: a "Reports" folder next to this script.

.PARAMETER Deep
    Also run the slow checks: System File Checker verification (sfc /verifyonly).
    Adds several minutes.

.PARAMETER NoOpen
    Do not open the HTML report in the browser when the scan finishes.

.EXAMPLE
    .\WinHealthScan.ps1
.EXAMPLE
    .\WinHealthScan.ps1 -Days 30 -Deep
#>
[CmdletBinding()]
param(
    [ValidateRange(1, 365)]
    [int]$Days = 7,
    [string]$OutputPath,
    [switch]$Deep,
    [switch]$NoOpen
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'
$ScriptVersion = '1.0.0'

if ($env:OS -ne 'Windows_NT') {
    Write-Error 'WinHealthScan must be run on Windows.'
    exit 1
}

if (-not $OutputPath) {
    $base = if ($PSScriptRoot) { $PSScriptRoot } else { (Get-Location).Path }
    $OutputPath = Join-Path $base 'Reports'
}

# --------------------------------------------------------------------------
# Finding collection helpers
# --------------------------------------------------------------------------
$script:Findings   = New-Object System.Collections.Generic.List[object]
$script:EventRows  = New-Object System.Collections.Generic.List[object]
$script:SystemInfo = [ordered]@{}
$script:SevRank    = @{ Critical = 0; Warning = 1; Info = 2; OK = 3 }

function Add-Finding {
    param(
        [ValidateSet('Critical', 'Warning', 'Info', 'OK')][string]$Severity,
        [string]$Category,
        [string]$Title,
        [string]$Details = '',
        [string]$Recommendation = ''
    )
    $script:Findings.Add([pscustomobject]@{
        Severity       = $Severity
        Category       = $Category
        Title          = $Title
        Details        = $Details
        Recommendation = $Recommendation
    })
}

$script:CheckIndex = 0
$script:CheckTotal = 20
function Invoke-Check {
    param([string]$Name, [scriptblock]$Script)
    $script:CheckIndex++
    $pct = [math]::Min(100, [int](100 * $script:CheckIndex / $script:CheckTotal))
    Write-Progress -Activity 'WinHealthScan' -Status $Name -PercentComplete $pct
    Write-Host ("  [{0,2}] {1}" -f $script:CheckIndex, $Name) -ForegroundColor DarkGray
    try {
        & $Script
    } catch {
        Add-Finding -Severity Info -Category 'Scanner' -Title "Check '$Name' could not complete" `
            -Details $_.Exception.Message `
            -Recommendation 'Run the scan from an elevated (Administrator) PowerShell. Some checks are not supported on every edition/hardware.'
    }
}

function Format-Bytes([double]$Bytes) {
    if ($Bytes -ge 1TB) { return '{0:N2} TB' -f ($Bytes / 1TB) }
    if ($Bytes -ge 1GB) { return '{0:N2} GB' -f ($Bytes / 1GB) }
    if ($Bytes -ge 1MB) { return '{0:N1} MB' -f ($Bytes / 1MB) }
    return '{0:N0} KB' -f ($Bytes / 1KB)
}

function Limit-Text([string]$Text, [int]$Max = 400) {
    if (-not $Text) { return '' }
    $t = ($Text -replace '\s+', ' ').Trim()
    if ($t.Length -gt $Max) { return $t.Substring(0, $Max) + '...' }
    return $t
}

$IsAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
$StartTime = (Get-Date).AddDays(-$Days)

# --------------------------------------------------------------------------
# Event-log knowledge base: known event IDs and what they mean
# --------------------------------------------------------------------------
$EventKB = @(
    # --- Crashes / power ---
    @{ P = 'Kernel-Power$'; Ids = 41; Sev = 'Critical'; Cat = 'Stability'
       T = 'Unexpected shutdown / power loss (Kernel-Power 41)'
       A = 'The PC rebooted without shutting down cleanly: a crash, freeze, power cut or failing PSU. Check for BugCheck events and minidumps, test the power supply, and check temperatures.' }
    @{ P = '^EventLog$'; Ids = 6008; Sev = 'Warning'; Cat = 'Stability'
       T = 'Previous shutdown was unexpected (EventLog 6008)'
       A = 'Correlate with Kernel-Power 41 and BugCheck events to find the cause.' }
    @{ P = 'WER-SystemErrorReporting|BugCheck'; Ids = 1001; Sev = 'Critical'; Cat = 'Stability'
       T = 'Blue screen (BugCheck) recorded'
       A = 'Analyse the minidump in C:\Windows\Minidump (WinDbg "!analyze -v" or BlueScreenView). Update drivers, especially graphics, storage, network and chipset; test RAM with Windows Memory Diagnostic.' }
    @{ P = 'Kernel-Processor-Power'; Ids = 37; Sev = 'Warning'; Cat = 'Hardware'
       T = 'CPU speed limited by firmware (thermal/power throttling)'
       A = 'Clean dust from fans and heatsinks, check cooling and the power plan, and update the BIOS.' }
    # --- Hardware errors ---
    @{ P = 'WHEA-Logger'; Ids = 1, 17, 18, 19, 20, 46, 47; Sev = 'Critical'; Cat = 'Hardware'
       T = 'Hardware error reported by WHEA (CPU / memory / PCIe)'
       A = 'Indicates a hardware fault. Remove overclocks/XMP, update BIOS and chipset drivers, run a memory test, reseat cards and check PCIe/NVMe devices.' }
    # --- Disk / file system ---
    @{ P = '^disk$'; Ids = 7; Sev = 'Critical'; Cat = 'Storage'
       T = 'Bad block on disk (disk 7)'
       A = 'The disk has unreadable sectors. Back up immediately, run "chkdsk /r", and check SMART data; plan to replace the drive.' }
    @{ P = '^disk$'; Ids = 51; Sev = 'Warning'; Cat = 'Storage'
       T = 'Error during paging operation (disk 51)'
       A = 'Can indicate a failing disk, cable or controller. Check cables/connections, SMART data and storage drivers.' }
    @{ P = '^disk$'; Ids = 153, 154; Sev = 'Warning'; Cat = 'Storage'
       T = 'Disk I/O retried (disk 153/154)'
       A = 'The disk is slow to respond or returning errors. Check SMART data, cables and storage controller drivers/firmware.' }
    @{ P = '^disk$'; Ids = 157; Sev = 'Warning'; Cat = 'Storage'
       T = 'Disk surprise-removed (disk 157)'
       A = 'A disk disappeared while in use. Check USB/SATA cables and power, and the drive health.' }
    @{ P = 'storahci|stornvme|iaStor|storport'; Ids = 11, 129; Sev = 'Warning'; Cat = 'Storage'
       T = 'Storage controller reset / timeout'
       A = 'Update the storage controller (AHCI/NVMe/RST) driver and SSD firmware; check cables and power management settings.' }
    @{ P = 'Ntfs'; Ids = 55, 98, 137, 140; Sev = 'Critical'; Cat = 'Storage'
       T = 'NTFS file-system corruption or error'
       A = 'Run "chkdsk <drive>: /f" (schedules at reboot for the system drive) and check disk health.' }
    @{ P = 'volmgr'; Ids = 46, 161; Sev = 'Warning'; Cat = 'Stability'
       T = 'Crash dump could not be created (volmgr)'
       A = 'Make sure a page file exists on the system drive and that there is enough free space, so future crashes can be diagnosed.' }
    # --- Drivers / devices ---
    @{ P = '^Display$'; Ids = 4101; Sev = 'Warning'; Cat = 'Drivers'
       T = 'Display driver stopped responding and recovered (TDR)'
       A = 'Install the latest graphics driver from the GPU vendor (clean install), check GPU temperatures, remove GPU overclocks.' }
    @{ P = 'nvlddmkm|amdkmdag|amdwddmg|igfx'; Ids = 13, 14, 153, 4101; Sev = 'Warning'; Cat = 'Drivers'
       T = 'Graphics driver error'
       A = 'Clean-install the latest GPU driver (DDU), check GPU temperatures and power connectors.' }
    @{ P = 'Kernel-PnP'; Ids = 219, 411; Sev = 'Warning'; Cat = 'Drivers'
       T = 'Driver failed to load for a device (Kernel-PnP)'
       A = 'Check Device Manager for the affected device and update or reinstall its driver.' }
    # --- Services ---
    @{ P = 'Service Control Manager'; Ids = 7000, 7001, 7009, 7011, 7022, 7023, 7024, 7026; Sev = 'Warning'; Cat = 'Services'
       T = 'Service failed to start or hung'
       A = 'Check the named service in services.msc; repair/reinstall the software that owns it, or disable it if it is no longer needed.' }
    @{ P = 'Service Control Manager'; Ids = 7031, 7034; Sev = 'Warning'; Cat = 'Services'
       T = 'Service terminated unexpectedly'
       A = 'A service keeps crashing. Update/repair the owning application and check the Application log for related crashes.' }
    # --- Resources / OS ---
    @{ P = 'Resource-Exhaustion-Detector'; Ids = 2004; Sev = 'Warning'; Cat = 'Performance'
       T = 'Windows ran low on virtual memory'
       A = 'A process is using too much memory (leak) or the page file is too small. Check the process named in the event; add RAM or let Windows manage the page file.' }
    @{ P = 'DNS-Client'; Ids = 1014; Sev = 'Info'; Cat = 'Network'
       T = 'DNS name resolution timed out'
       A = 'Occasional entries are normal. If frequent, check the router/DNS server settings or try a different DNS server.' }
    @{ P = 'WindowsUpdateClient'; Ids = 20; Sev = 'Warning'; Cat = 'Updates'
       T = 'Windows Update failed to install an update'
       A = 'Run the Windows Update troubleshooter; if the same update keeps failing, run "DISM /Online /Cleanup-Image /RestoreHealth" and "sfc /scannow".' }
    @{ P = 'Time-Service'; Ids = 129, 134, 36; Sev = 'Info'; Cat = 'Network'
       T = 'Time synchronisation problem'
       A = 'Check internet connectivity and run "w32tm /resync". A wrong clock breaks certificates and sign-ins.' }
    # --- Applications ---
    @{ P = '^Application Error$'; Ids = 1000; Sev = 'Warning'; Cat = 'Applications'
       T = 'Application crash'
       A = 'Update or repair the crashing application. If many different apps crash, suspect RAM, drivers or system file corruption.' }
    @{ P = '^Application Hang$'; Ids = 1002; Sev = 'Info'; Cat = 'Applications'
       T = 'Application stopped responding (hang)'
       A = 'Update the application. Frequent hangs across many apps can indicate a slow/failing disk or low memory.' }
    @{ P = '^\.NET Runtime$'; Ids = 1026; Sev = 'Info'; Cat = 'Applications'
       T = '.NET application crashed with an unhandled exception'
       A = 'Update or repair the application named in the event; repair the .NET runtime if many .NET apps fail.' }
    @{ P = '^Microsoft-Windows-Perflib$|^Perflib$'; Ids = 1008, 1023; Sev = 'Info'; Cat = 'System'
       T = 'Performance counter library failed to load'
       A = 'Usually harmless. Run "lodctr /R" as Administrator to rebuild performance counters.' }
    # --- Known noise: ignored ---
    @{ P = 'DistributedCOM'; Ids = 10010, 10016; Sev = 'Ignore' }
)

function Find-KBEntry($Evt) {
    foreach ($kb in $EventKB) {
        if (($kb.Ids -contains $Evt.Id) -and ($Evt.ProviderName -match $kb.P)) { return $kb }
    }
    return $null
}

# --------------------------------------------------------------------------
# Checks
# --------------------------------------------------------------------------
Write-Host ''
Write-Host "WinHealthScan v$ScriptVersion - scanning $env:COMPUTERNAME (last $Days day(s) of logs)" -ForegroundColor Cyan
if (-not $IsAdmin) {
    Write-Host '  Not running as Administrator: some checks will be limited.' -ForegroundColor Yellow
    Add-Finding -Severity Info -Category 'Scanner' -Title 'Scan was not run as Administrator' `
        -Details 'Disk reliability counters, SMART, dirty-bit, Windows image health and some logs need elevation.' `
        -Recommendation 'Right-click PowerShell > Run as administrator, or use Run-WinHealthScan.bat.'
}
Write-Host ''

# 1. System information & uptime --------------------------------------------
Invoke-Check 'System information' {
    $os   = Get-CimInstance Win32_OperatingSystem
    $cs   = Get-CimInstance Win32_ComputerSystem
    $cpu  = Get-CimInstance Win32_Processor | Select-Object -First 1
    $bios = Get-CimInstance Win32_BIOS
    $uptime = (Get-Date) - $os.LastBootUpTime

    $script:SystemInfo['Computer']     = $env:COMPUTERNAME
    $script:SystemInfo['OS']           = "$($os.Caption) ($($os.OSArchitecture)) build $($os.BuildNumber)"
    $script:SystemInfo['Manufacturer'] = "$($cs.Manufacturer) $($cs.Model)"
    $script:SystemInfo['CPU']          = ($cpu.Name -replace '\s+', ' ').Trim()
    $script:SystemInfo['Memory']       = Format-Bytes $cs.TotalPhysicalMemory
    $script:SystemInfo['BIOS']         = "$($bios.Manufacturer) $($bios.SMBIOSBIOSVersion) ($(if ($bios.ReleaseDate) { $bios.ReleaseDate.ToString('yyyy-MM-dd') }))"
    $script:SystemInfo['Last boot']    = $os.LastBootUpTime.ToString('yyyy-MM-dd HH:mm')
    $script:SystemInfo['Uptime']       = '{0}d {1}h {2}m' -f $uptime.Days, $uptime.Hours, $uptime.Minutes
    $script:SystemInfo['Install date'] = $os.InstallDate.ToString('yyyy-MM-dd')

    if ($uptime.TotalDays -gt 14) {
        Add-Finding Warning 'System' "PC has not been restarted for $([int]$uptime.TotalDays) days" `
            'Long uptimes delay updates and let memory leaks build up.' 'Restart the computer.'
    }
}

# 2. Pending reboot ---------------------------------------------------------
Invoke-Check 'Pending reboot' {
    $reasons = @()
    if (Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Component Based Servicing\RebootPending') { $reasons += 'Component servicing' }
    if (Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\WindowsUpdate\Auto Update\RebootRequired') { $reasons += 'Windows Update' }
    $sm = Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager' -ErrorAction SilentlyContinue
    if ($sm -and ($sm.PSObject.Properties.Name -contains 'PendingFileRenameOperations') -and $sm.PendingFileRenameOperations) {
        $reasons += 'Pending file rename operations'
    }
    if ($reasons) {
        Add-Finding Warning 'System' 'A restart is pending' ("Reason(s): " + ($reasons -join ', ')) `
            'Restart the computer to finish installing updates/changes.'
    }
}

# 3. Disk free space --------------------------------------------------------
Invoke-Check 'Disk free space' {
    $vols = Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=3'
    $lines = @()
    foreach ($v in $vols) {
        if (-not $v.Size) { continue }
        $pct = [math]::Round(100 * $v.FreeSpace / $v.Size, 1)
        $lines += "$($v.DeviceID) $(Format-Bytes $v.FreeSpace) free of $(Format-Bytes $v.Size) ($pct%)"
        $isSys = ($v.DeviceID -eq $env:SystemDrive)
        if ($pct -lt 5 -or $v.FreeSpace -lt 2GB) {
            Add-Finding Critical 'Storage' "Drive $($v.DeviceID) is almost full ($pct% free)" `
                "$(Format-Bytes $v.FreeSpace) free of $(Format-Bytes $v.Size)." `
                'Free up space: Settings > System > Storage > Temporary files, uninstall unused apps, move large files. Windows needs free space for updates and the page file.'
        } elseif ($pct -lt 15 -or ($isSys -and $v.FreeSpace -lt 20GB)) {
            Add-Finding Warning 'Storage' "Drive $($v.DeviceID) is low on space ($pct% free)" `
                "$(Format-Bytes $v.FreeSpace) free of $(Format-Bytes $v.Size)." `
                'Run Disk Cleanup / Storage Sense and remove unneeded files.'
        }
    }
    $script:SystemInfo['Volumes'] = $lines -join '; '
}

# 4. Physical disk health ---------------------------------------------------
Invoke-Check 'Physical disk health (SMART / reliability)' {
    $disks = @(Get-PhysicalDisk)
    foreach ($d in $disks) {
        $name = "$($d.FriendlyName) [$($d.MediaType), $(Format-Bytes $d.Size)]"
        if ($d.HealthStatus -ne 'Healthy') {
            $sev = if ($d.HealthStatus -eq 'Unhealthy') { 'Critical' } else { 'Warning' }
            Add-Finding $sev 'Storage' "Disk health is '$($d.HealthStatus)': $name" `
                "Operational status: $($d.OperationalStatus -join ', ')" `
                'Back up your data now and replace the drive.'
        }
        if ($IsAdmin) {
            $rc = $null
            try { $rc = $d | Get-StorageReliabilityCounter -ErrorAction Stop } catch { }
            if ($rc) {
                if ($rc.Wear -and $rc.Wear -ge 80) {
                    $sev = if ($rc.Wear -ge 95) { 'Critical' } else { 'Warning' }
                    Add-Finding $sev 'Storage' "SSD wear level is $($rc.Wear)%: $name" `
                        'The drive has used most of its rated write endurance.' 'Plan to replace the SSD and keep backups current.'
                }
                if ($rc.Temperature -and $rc.Temperature -ge 60) {
                    $sev = if ($rc.Temperature -ge 70) { 'Critical' } else { 'Warning' }
                    Add-Finding $sev 'Storage' "Disk temperature is $($rc.Temperature) C: $name" `
                        "Max recorded: $($rc.TemperatureMax) C" 'Improve case airflow or add a heatsink to the drive.'
                }
                $unc = [int64]$rc.ReadErrorsUncorrected + [int64]$rc.WriteErrorsUncorrected
                if ($unc -gt 0) {
                    Add-Finding Critical 'Storage' "Disk reports $unc uncorrected read/write error(s): $name" `
                        "Read: $($rc.ReadErrorsUncorrected), Write: $($rc.WriteErrorsUncorrected)" `
                        'The disk is losing data. Back up immediately and replace the drive.'
                }
            }
        }
    }
    if ($IsAdmin) {
        $smart = @()
        try { $smart = @(Get-CimInstance -Namespace root\wmi -ClassName MSStorageDriver_FailurePredictStatus -ErrorAction Stop) } catch { }
        foreach ($s in $smart) {
            if ($s.PredictFailure) {
                Add-Finding Critical 'Storage' 'SMART predicts imminent disk failure' `
                    "Instance: $($s.InstanceName), reason code $($s.Reason)" 'Back up immediately and replace the drive.'
            }
        }
    }
}

# 5. Volume dirty bit -------------------------------------------------------
Invoke-Check 'File-system dirty flag' {
    if (-not $IsAdmin) { return }
    foreach ($v in Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=3') {
        $out = (& fsutil dirty query $v.DeviceID 2>&1) -join ' '
        if ($out -match 'is Dirty' -and $out -notmatch 'NOT Dirty') {
            Add-Finding Critical 'Storage' "Volume $($v.DeviceID) is marked dirty (file-system errors)" $out `
                "Run 'chkdsk $($v.DeviceID) /f' from an elevated prompt (restart if prompted)."
        }
    }
}

# 6. Memory -----------------------------------------------------------------
Invoke-Check 'Memory usage' {
    $os = Get-CimInstance Win32_OperatingSystem
    $total = [double]$os.TotalVisibleMemorySize * 1KB
    $free  = [double]$os.FreePhysicalMemory * 1KB
    $usedPct = [math]::Round(100 * (1 - $free / $total), 1)
    $commitPct = [math]::Round(100 * (1 - $os.FreeVirtualMemory / $os.TotalVirtualMemorySize), 1)
    $script:SystemInfo['Memory in use'] = "$usedPct% (commit $commitPct%)"

    $top = Get-Process | Sort-Object WorkingSet64 -Descending | Select-Object -First 5 |
        ForEach-Object { "$($_.ProcessName) ($(Format-Bytes $_.WorkingSet64))" }
    if ($usedPct -ge 95 -or $commitPct -ge 95) {
        Add-Finding Critical 'Performance' "Memory is nearly exhausted ($usedPct% RAM, $commitPct% commit)" `
            ("Top processes: " + ($top -join ', ')) 'Close heavy programs, check for memory leaks, or add more RAM.'
    } elseif ($usedPct -ge 85) {
        Add-Finding Warning 'Performance' "High memory usage ($usedPct% of RAM in use)" `
            ("Top processes: " + ($top -join ', ')) 'Close unused programs/browser tabs; consider adding RAM if this is normal for you.'
    }
}

# 7. CPU --------------------------------------------------------------------
Invoke-Check 'CPU load' {
    $samples = @()
    for ($i = 0; $i -lt 3; $i++) {
        $samples += (Get-CimInstance Win32_Processor | Measure-Object -Property LoadPercentage -Average).Average
        Start-Sleep -Milliseconds 700
    }
    $avg = [math]::Round(($samples | Measure-Object -Average).Average, 0)
    $script:SystemInfo['CPU load (sampled)'] = "$avg%"
    if ($avg -ge 85) {
        $top = Get-Process | Where-Object { $_.CPU } | Sort-Object CPU -Descending | Select-Object -First 5 |
            ForEach-Object { "$($_.ProcessName) ($([int]$_.CPU)s CPU)" }
        Add-Finding Warning 'Performance' "CPU is very busy ($avg% while scanning)" `
            ("Top processes by total CPU time: " + ($top -join ', ')) `
            'Check Task Manager for runaway processes; scan for malware if an unknown process is using the CPU.'
    }
}

# 8. Event logs -------------------------------------------------------------
Invoke-Check "Event logs (last $Days days)" {
    $events = New-Object System.Collections.Generic.List[object]
    foreach ($log in 'System', 'Application') {
        try {
            $ev = Get-WinEvent -FilterHashtable @{ LogName = $log; Level = 1, 2, 3; StartTime = $StartTime } -MaxEvents 20000 -ErrorAction Stop
            foreach ($e in $ev) { $events.Add($e) }
        } catch {
            if ($_.Exception.Message -notmatch 'No events were found') { throw }
        }
    }
    $script:SystemInfo['Log entries analysed'] = "$($events.Count) error/warning events since $($StartTime.ToString('yyyy-MM-dd'))"

    $known   = @{}
    $unknown = @{}
    foreach ($e in $events) {
        $kb = Find-KBEntry $e
        if ($kb) {
            if ($kb.Sev -eq 'Ignore') { continue }
            $key = $kb.T
            if (-not $known.ContainsKey($key)) { $known[$key] = @{ KB = $kb; Events = New-Object System.Collections.Generic.List[object] } }
            $known[$key].Events.Add($e)
        } elseif ($e.Level -le 2) {
            $key = "$($e.LogName)|$($e.ProviderName)|$($e.Id)"
            if (-not $unknown.ContainsKey($key)) { $unknown[$key] = New-Object System.Collections.Generic.List[object] }
            $unknown[$key].Add($e)
        }
    }

    foreach ($key in $known.Keys) {
        $kb  = $known[$key].KB
        $evs = @($known[$key].Events | Sort-Object TimeCreated)
        $last = $evs[-1]
        # Summarise which apps/services/devices are involved, where possible
        $subjects = @()
        foreach ($e in $evs) {
            $p = $null
            try { $p = $e.Properties } catch { }
            if ($kb.Cat -in 'Applications', 'Services' -and $p -and $p.Count -gt 0) { $subjects += [string]$p[0].Value }
        }
        $subjects = $subjects | Where-Object { $_ } | Group-Object | Sort-Object Count -Descending | Select-Object -First 6 |
            ForEach-Object { "$($_.Name) (x$($_.Count))" }
        $detail = "$($evs.Count) occurrence(s), $($evs[0].TimeCreated.ToString('yyyy-MM-dd HH:mm')) to $($last.TimeCreated.ToString('yyyy-MM-dd HH:mm'))."
        if ($subjects) { $detail += ' Involved: ' + ($subjects -join ', ') + '.' }
        $detail += ' Latest: ' + (Limit-Text $last.Message 300)

        $sev = $kb.Sev
        # Repeated warnings/info deserve more attention
        if ($sev -eq 'Info' -and $evs.Count -ge 20) { $sev = 'Warning' }
        Add-Finding $sev $kb.Cat ("$($kb.T) - $($evs.Count)x") $detail $kb.A
        foreach ($e in $evs) {
            $script:EventRows.Add([pscustomobject]@{
                Time = $e.TimeCreated; Log = $e.LogName; Level = $e.LevelDisplayName; Source = $e.ProviderName
                EventId = $e.Id; Diagnosis = $kb.T; Message = Limit-Text $e.Message 500 })
        }
    }

    $topUnknown = $unknown.GetEnumerator() | Sort-Object { $_.Value.Count } -Descending | Select-Object -First 25
    foreach ($g in $topUnknown) {
        $evs = @($g.Value | Sort-Object TimeCreated)
        $last = $evs[-1]
        $sev = 'Info'
        if ($last.Level -eq 1) { $sev = 'Critical' } elseif ($evs.Count -ge 5) { $sev = 'Warning' }
        Add-Finding $sev 'Event Log' ("Recurring error: $($last.ProviderName) event $($last.Id) ($($last.LogName)) - $($evs.Count)x") `
            ("Last seen $($last.TimeCreated.ToString('yyyy-MM-dd HH:mm')): " + (Limit-Text $last.Message 300)) `
            "Search for '$($last.ProviderName) event $($last.Id)' for specific guidance. Errors that repeat often are worth fixing; one-off errors are usually harmless."
        foreach ($e in $evs) {
            $script:EventRows.Add([pscustomobject]@{
                Time = $e.TimeCreated; Log = $e.LogName; Level = $e.LevelDisplayName; Source = $e.ProviderName
                EventId = $e.Id; Diagnosis = 'Unclassified error'; Message = Limit-Text $e.Message 500 })
        }
    }

    if ($events.Count -eq 0) {
        Add-Finding OK 'Event Log' 'No errors or warnings in the System/Application logs' "Window: last $Days day(s)."
    }
}

# 9. Crash dumps ------------------------------------------------------------
Invoke-Check 'Crash dumps' {
    $dumpDir = Join-Path $env:SystemRoot 'Minidump'
    $dumps = @()
    if (Test-Path $dumpDir) { $dumps = @(Get-ChildItem $dumpDir -Filter *.dmp -ErrorAction SilentlyContinue) }
    $recent = @($dumps | Where-Object { $_.LastWriteTime -ge $StartTime })
    if ($recent.Count -gt 0) {
        Add-Finding Critical 'Stability' "$($recent.Count) blue-screen crash dump(s) in the last $Days day(s)" `
            ("Files: " + (($recent | Sort-Object LastWriteTime -Descending | Select-Object -First 8 | ForEach-Object { "$($_.Name) ($($_.LastWriteTime.ToString('yyyy-MM-dd HH:mm')))" }) -join ', ')) `
            "Open the dumps with WinDbg ('!analyze -v') or BlueScreenView to find the faulting driver."
    } elseif ($dumps.Count -gt 0) {
        Add-Finding Info 'Stability' "$($dumps.Count) older crash dump(s) found in $dumpDir" `
            "Newest: $(($dumps | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime)" ''
    }
}

# 10. Reliability index -----------------------------------------------------
Invoke-Check 'Reliability index' {
    $m = Get-CimInstance Win32_ReliabilityStabilityMetrics -ErrorAction Stop |
        Sort-Object TimeGenerated -Descending | Select-Object -First 1
    if ($m) {
        $idx = [math]::Round($m.SystemStabilityIndex, 1)
        $script:SystemInfo['Reliability index'] = "$idx / 10"
        if ($idx -lt 5) {
            Add-Finding Warning 'Stability' "Windows reliability index is low ($idx / 10)" `
                'Calculated by Windows from recent crashes and failures.' 'Open "View reliability history" (perfmon /rel) to see the failures day by day.'
        }
    }
}

# 11. Device Manager --------------------------------------------------------
Invoke-Check 'Device Manager problems' {
    $codes = @{
        1 = 'not configured correctly'; 3 = 'driver may be corrupted or system low on memory'; 10 = 'cannot start'
        12 = 'cannot find enough free resources'; 14 = 'needs a restart'; 18 = 'drivers need reinstalling'
        19 = 'registry configuration is damaged'; 21 = 'is being removed'; 22 = 'is disabled'; 24 = 'is not present or not working'
        28 = 'drivers are not installed'; 29 = 'disabled by firmware'; 31 = 'not working properly'; 32 = 'driver service is disabled'
        37 = 'driver failed to initialise'; 38 = 'previous driver instance still loaded'; 39 = 'driver is corrupted or missing'
        41 = 'driver loaded but device not found'; 43 = 'stopped because it reported problems'; 48 = 'driver blocked'
        52 = 'driver signature cannot be verified'
    }
    $bad = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.ConfigManagerErrorCode -and $_.ConfigManagerErrorCode -notin 0, 45 })
    foreach ($d in $bad) {
        $code = [int]$d.ConfigManagerErrorCode
        $desc = if ($codes.ContainsKey($code)) { $codes[$code] } else { 'has a problem' }
        $name = if ($d.Name) { $d.Name } else { $d.DeviceID }
        $sev  = if ($code -eq 22) { 'Info' } else { 'Warning' }
        Add-Finding $sev 'Drivers' "Device $desc (code $code): $name" "Device ID: $($d.DeviceID)" `
            'Open Device Manager, right-click the device > Update driver, or download the driver from the manufacturer. Uninstall and rescan if the problem persists.'
    }
}

# 12. Services --------------------------------------------------------------
Invoke-Check 'Automatic services not running' {
    $uptime = (Get-Date) - (Get-CimInstance Win32_OperatingSystem).LastBootUpTime
    if ($uptime.TotalMinutes -lt 10) { return }
    $ignore = '^(sppsvc|RemoteRegistry|gupdate|gupdatem|edgeupdate|edgeupdatem|MapsBroker|TrustedInstaller|' +
              'tiledatamodelsvc|CDPSvc|wuauserv|BITS|UsoSvc|WaaSMedicSvc|ShellHWDetection|Intel\(R\) TPM Provisioning Service|' +
              'GoogleUpdater.*|MozillaMaintenance|clr_optimization.*|DoSvc|sedsvc|WbioSrvc|InstallService)$'
    $stopped = @(Get-CimInstance Win32_Service -Filter "StartMode='Auto' AND State<>'Running'" | Where-Object {
        $_.Name -notmatch $ignore -and
        -not (Test-Path "HKLM:\SYSTEM\CurrentControlSet\Services\$($_.Name)\TriggerInfo")
    })
    foreach ($s in $stopped) {
        $sev = if ($s.ExitCode -ne 0) { 'Warning' } else { 'Info' }
        Add-Finding $sev 'Services' "Automatic service not running: $($s.DisplayName)" `
            "Service name: $($s.Name), state: $($s.State), exit code: $($s.ExitCode), path: $(Limit-Text $s.PathName 150)" `
            'Try starting it in services.msc. If it fails, reinstall/repair the software that owns it, or set it to Manual if it is not needed.'
    }
}

# 13. Antivirus / Defender --------------------------------------------------
Invoke-Check 'Antivirus protection' {
    $mp = $null
    try { $mp = Get-MpComputerStatus -ErrorAction Stop } catch { }
    if ($mp -and $mp.AntivirusEnabled) {
        if (-not $mp.RealTimeProtectionEnabled) {
            Add-Finding Critical 'Security' 'Microsoft Defender real-time protection is OFF' '' `
                'Turn it on in Windows Security > Virus & threat protection > Manage settings.'
        }
        $age = $mp.AntivirusSignatureAge
        if ($age -ge 7) {
            Add-Finding Warning 'Security' "Antivirus definitions are $age day(s) old" "Last updated: $($mp.AntivirusSignatureLastUpdated)" `
                'Run Windows Update or click "Check for updates" in Windows Security.'
        }
        $script:SystemInfo['Antivirus'] = "Microsoft Defender (signatures $age day(s) old)"
        try {
            $threats = @(Get-MpThreatDetection -ErrorAction Stop | Where-Object { $_.InitialDetectionTime -ge $StartTime })
            if ($threats.Count -gt 0) {
                $names = @()
                foreach ($t in $threats) {
                    $n = (Get-MpThreat -ThreatID $t.ThreatID -ErrorAction SilentlyContinue).ThreatName
                    if ($n) { $names += $n }
                }
                Add-Finding Warning 'Security' "$($threats.Count) threat detection(s) in the last $Days day(s)" `
                    ("Threats: " + (($names | Select-Object -Unique) -join ', ')) `
                    'Review Windows Security > Protection history and run a full scan.'
            }
        } catch { }
    } else {
        # Third-party AV: ask Security Center (workstations only)
        $av = @()
        try { $av = @(Get-CimInstance -Namespace root/SecurityCenter2 -ClassName AntiVirusProduct -ErrorAction Stop) } catch { }
        if ($av.Count -eq 0) {
            Add-Finding Critical 'Security' 'No active antivirus product detected' '' `
                'Enable Microsoft Defender or install a reputable antivirus.'
        } else {
            $names = @()
            $anyOn = $false
            foreach ($p in $av) {
                $hex = '{0:X6}' -f [int]$p.productState
                $on  = $hex.Substring(2, 2) -in '10', '11'
                $upd = $hex.Substring(4, 2) -eq '00'
                if ($on) { $anyOn = $true }
                $names += "$($p.displayName) (enabled=$on, up-to-date=$upd)"
                if ($on -and -not $upd) {
                    Add-Finding Warning 'Security' "Antivirus '$($p.displayName)' is out of date" '' 'Update its definitions.'
                }
            }
            $script:SystemInfo['Antivirus'] = $names -join '; '
            if (-not $anyOn) {
                Add-Finding Critical 'Security' 'Antivirus is installed but not enabled' ($names -join '; ') 'Turn on real-time protection.'
            }
        }
    }
}

# 14. Firewall --------------------------------------------------------------
Invoke-Check 'Firewall' {
    $off = @(Get-NetFirewallProfile -ErrorAction Stop | Where-Object { -not $_.Enabled })
    if ($off.Count -gt 0) {
        Add-Finding Warning 'Security' ("Windows Firewall is disabled for: " + (($off | ForEach-Object Name) -join ', ')) '' `
            'Turn the firewall on in Windows Security > Firewall & network protection (unless another firewall product manages it).'
    }
}

# 15. Windows Update --------------------------------------------------------
Invoke-Check 'Windows Update history' {
    $lastOk = $null
    $failed = @()
    try {
        $session  = New-Object -ComObject Microsoft.Update.Session
        $searcher = $session.CreateUpdateSearcher()
        $count = $searcher.GetTotalHistoryCount()
        if ($count -gt 0) {
            $hist = $searcher.QueryHistory(0, [math]::Min(200, $count))
            foreach ($h in $hist) {
                if (-not $h.Title) { continue }
                if ($h.ResultCode -eq 2 -and (-not $lastOk -or $h.Date -gt $lastOk)) { $lastOk = $h.Date }
                if ($h.ResultCode -in 4, 5 -and $h.Date -ge $StartTime) { $failed += "$($h.Title) ($($h.Date.ToString('yyyy-MM-dd')), 0x" + ('{0:X8}' -f $h.HResult) + ')' }
            }
        }
    } catch {
        $hf = Get-HotFix -ErrorAction SilentlyContinue | Where-Object { $_.InstalledOn } | Sort-Object InstalledOn -Descending | Select-Object -First 1
        if ($hf) { $lastOk = $hf.InstalledOn }
    }
    if ($lastOk) {
        $lastOk = ([datetime]$lastOk).ToLocalTime()
        $age = [int]((Get-Date) - $lastOk).TotalDays
        $script:SystemInfo['Last update installed'] = "$($lastOk.ToString('yyyy-MM-dd')) ($age days ago)"
        if ($age -gt 60) {
            Add-Finding Critical 'Updates' "No updates installed for $age days" '' 'Open Settings > Windows Update and install all available updates.'
        } elseif ($age -gt 35) {
            Add-Finding Warning 'Updates' "No updates installed for $age days" '' 'Open Settings > Windows Update and install available updates.'
        }
    }
    $failed = @($failed | Select-Object -Unique)
    if ($failed.Count -gt 0) {
        Add-Finding Warning 'Updates' "$($failed.Count) update(s) failed to install recently" (($failed | Select-Object -First 8) -join '; ') `
            'Retry Windows Update; for repeat failures run the Windows Update troubleshooter, then "DISM /Online /Cleanup-Image /RestoreHealth".'
    }
}

# 16. Windows image / system files -----------------------------------------
Invoke-Check 'Windows image health' {
    if (-not $IsAdmin) { return }
    $h = Repair-WindowsImage -Online -CheckHealth -ErrorAction Stop
    if ($h.ImageHealthState -ne 'Healthy') {
        Add-Finding Critical 'System' "Windows component store is '$($h.ImageHealthState)'" '' `
            'Run "DISM /Online /Cleanup-Image /RestoreHealth" then "sfc /scannow" from an elevated prompt.'
    }
    if ($Deep) {
        Write-Host '       running sfc /verifyonly (this takes several minutes)...' -ForegroundColor DarkGray
        $out = ((& sfc.exe /verifyonly) -join ' ') -replace "`0", ''
        if ($out -match 'found integrity violations') {
            Add-Finding Critical 'System' 'System File Checker found corrupted Windows files' (Limit-Text $out 300) `
                'Run "sfc /scannow" from an elevated prompt (then DISM RestoreHealth if it cannot repair them).'
        } elseif ($out -match 'did not find any integrity violations') {
            Add-Finding OK 'System' 'System File Checker found no integrity violations' '' ''
        }
    }
}

# 17. Battery ---------------------------------------------------------------
Invoke-Check 'Battery health' {
    $bat = @(Get-CimInstance Win32_Battery -ErrorAction SilentlyContinue)
    if ($bat.Count -eq 0) { return }
    $design = @(Get-CimInstance -Namespace root\wmi -ClassName BatteryStaticData -ErrorAction Stop)
    $full   = @(Get-CimInstance -Namespace root\wmi -ClassName BatteryFullChargedCapacity -ErrorAction Stop)
    for ($i = 0; $i -lt [math]::Min($design.Count, $full.Count); $i++) {
        if (-not $design[$i].DesignedCapacity) { continue }
        $health = [math]::Round(100 * $full[$i].FullChargedCapacity / $design[$i].DesignedCapacity, 0)
        $script:SystemInfo["Battery $($i + 1) health"] = "$health% of design capacity"
        if ($health -lt 50) {
            Add-Finding Warning 'Hardware' "Battery holds only $health% of its original capacity" `
                "Full charge: $($full[$i].FullChargedCapacity) mWh, design: $($design[$i].DesignedCapacity) mWh" `
                'Consider replacing the battery. Run "powercfg /batteryreport" for a detailed history.'
        } elseif ($health -lt 70) {
            Add-Finding Info 'Hardware' "Battery wear: $health% of original capacity remaining" '' 'Run "powercfg /batteryreport" for details.'
        }
    }
}

# 18. Temperatures ----------------------------------------------------------
Invoke-Check 'Temperatures' {
    if (-not $IsAdmin) { return }
    $zones = @()
    try { $zones = @(Get-CimInstance -Namespace root\wmi -ClassName MSAcpi_ThermalZoneTemperature -ErrorAction Stop) } catch { return }
    $temps = @()
    foreach ($z in $zones) {
        $c = [math]::Round($z.CurrentTemperature / 10 - 273.15, 1)
        if ($c -le 0 -or $c -gt 150) { continue }   # bogus sensor
        $temps += "$c C"
        if ($c -ge 90) {
            Add-Finding Critical 'Hardware' "Thermal zone at $c C ($($z.InstanceName))" '' 'The system is overheating. Clean fans/vents and check the CPU cooler.'
        } elseif ($c -ge 80) {
            Add-Finding Warning 'Hardware' "Thermal zone running hot: $c C ($($z.InstanceName))" '' 'Check cooling and airflow.'
        }
    }
    if ($temps) { $script:SystemInfo['Thermal zones'] = $temps -join ', ' }
}

# 19. Network ---------------------------------------------------------------
Invoke-Check 'Network connectivity' {
    $up = @(Get-NetAdapter -Physical -ErrorAction Stop | Where-Object Status -eq 'Up')
    if ($up.Count -eq 0) {
        Add-Finding Warning 'Network' 'No physical network adapter is connected' '' 'Check the cable / Wi-Fi connection.'
        return
    }
    $script:SystemInfo['Network'] = ($up | ForEach-Object { "$($_.Name) ($($_.LinkSpeed))" }) -join '; '
    $cfg = @(Get-NetIPConfiguration -ErrorAction SilentlyContinue | Where-Object { $_.IPv4DefaultGateway })
    if ($cfg.Count -eq 0) {
        Add-Finding Warning 'Network' 'No default gateway configured' '' 'Check the router connection or DHCP settings ("ipconfig /renew").'
    } else {
        $gw = $cfg[0].IPv4DefaultGateway.NextHop
        if (-not (Test-Connection $gw -Count 2 -Quiet -ErrorAction SilentlyContinue)) {
            Add-Finding Warning 'Network' "Default gateway $gw does not answer ping" '' `
                'Some routers block ping; if the internet is also unreachable, restart the router and check cables/Wi-Fi.'
        }
    }
    try {
        $null = [System.Net.Dns]::GetHostAddresses('www.microsoft.com')
    } catch {
        Add-Finding Warning 'Network' 'DNS name resolution failed' $_.Exception.Message `
            'Check internet connectivity, run "ipconfig /flushdns", or try a different DNS server.'
    }
}

# 20. Startup programs & temp files ----------------------------------------
Invoke-Check 'Startup programs and temp files' {
    $startup = @(Get-CimInstance Win32_StartupCommand -ErrorAction SilentlyContinue)
    $script:SystemInfo['Startup programs'] = $startup.Count
    if ($startup.Count -gt 15) {
        Add-Finding Info 'Performance' "$($startup.Count) programs start automatically at sign-in" `
            (($startup | Select-Object -First 20 | ForEach-Object Name) -join ', ') `
            'Disable unneeded entries in Task Manager > Startup apps to speed up boot.'
    }
    $tempBytes = 0
    foreach ($dir in @($env:TEMP, (Join-Path $env:SystemRoot 'Temp')) | Select-Object -Unique) {
        if ($dir -and (Test-Path $dir)) {
            $sum = (Get-ChildItem $dir -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
            if ($sum) { $tempBytes += $sum }
        }
    }
    $script:SystemInfo['Temp files'] = Format-Bytes $tempBytes
    if ($tempBytes -gt 5GB) {
        Add-Finding Info 'Storage' "Temporary folders use $(Format-Bytes $tempBytes)" '' `
            'Clear them with Settings > System > Storage > Temporary files, or Disk Cleanup.'
    }
}

Write-Progress -Activity 'WinHealthScan' -Completed

# --------------------------------------------------------------------------
# Scoring & output
# --------------------------------------------------------------------------
$sorted = @($script:Findings | Sort-Object @{ Expression = { $script:SevRank[$_.Severity] } }, Category, Title)
$nCrit  = @($sorted | Where-Object Severity -eq 'Critical').Count
$nWarn  = @($sorted | Where-Object Severity -eq 'Warning').Count
$nInfo  = @($sorted | Where-Object Severity -eq 'Info').Count
$score  = [math]::Max(0, 100 - 15 * $nCrit - 4 * $nWarn)
$rating = if ($score -ge 85) { 'Good' } elseif ($score -ge 60) { 'Fair' } else { 'Poor' }

# Console summary
Write-Host ''
Write-Host ('=' * 72) -ForegroundColor Cyan
Write-Host (" Health score: {0}/100 ({1})   Critical: {2}   Warnings: {3}   Info: {4}" -f $score, $rating, $nCrit, $nWarn, $nInfo) -ForegroundColor Cyan
Write-Host ('=' * 72) -ForegroundColor Cyan
$colors = @{ Critical = 'Red'; Warning = 'Yellow'; Info = 'Gray'; OK = 'Green' }
foreach ($f in $sorted) {
    Write-Host ("[{0,-8}] " -f $f.Severity.ToUpper()) -ForegroundColor $colors[$f.Severity] -NoNewline
    Write-Host ("{0}: {1}" -f $f.Category, $f.Title)
    if ($f.Recommendation -and $f.Severity -in 'Critical', 'Warning') {
        Write-Host ("           -> {0}" -f $f.Recommendation) -ForegroundColor DarkGray
    }
}
if ($sorted.Count -eq 0) { Write-Host 'No problems found.' -ForegroundColor Green }

# Files
if (-not (Test-Path $OutputPath)) { New-Item -ItemType Directory -Path $OutputPath -Force | Out-Null }
$stamp    = Get-Date -Format 'yyyyMMdd_HHmmss'
$baseName = "HealthReport_$($env:COMPUTERNAME)_$stamp"
$htmlFile = Join-Path $OutputPath "$baseName.html"
$jsonFile = Join-Path $OutputPath "$baseName.json"
$csvFile  = Join-Path $OutputPath "${baseName}_events.csv"

[pscustomobject]@{
    Scanner    = "WinHealthScan $ScriptVersion"
    ScannedAt  = (Get-Date).ToString('o')
    Days       = $Days
    IsAdmin    = $IsAdmin
    Score      = $score
    Rating     = $rating
    SystemInfo = $script:SystemInfo
    Findings   = $sorted
} | ConvertTo-Json -Depth 5 | Set-Content -Path $jsonFile -Encoding UTF8

if ($script:EventRows.Count -gt 0) {
    $script:EventRows | Sort-Object Time -Descending | Export-Csv -Path $csvFile -NoTypeInformation -Encoding UTF8
}

function ConvertTo-HtmlText([string]$s) { [System.Net.WebUtility]::HtmlEncode([string]$s) }

$infoRows = ($script:SystemInfo.GetEnumerator() | ForEach-Object {
    "<tr><th>$(ConvertTo-HtmlText $_.Key)</th><td>$(ConvertTo-HtmlText ([string]$_.Value))</td></tr>"
}) -join "`n"

$findingRows = ($sorted | ForEach-Object {
    $sev = $_.Severity
    "<tr class='f $($sev.ToLower())'><td><span class='badge $($sev.ToLower())'>$sev</span></td>" +
    "<td>$(ConvertTo-HtmlText $_.Category)</td>" +
    "<td><strong>$(ConvertTo-HtmlText $_.Title)</strong>" +
    $(if ($_.Details) { "<div class='det'>$(ConvertTo-HtmlText $_.Details)</div>" } else { '' }) + "</td>" +
    "<td>$(ConvertTo-HtmlText $_.Recommendation)</td></tr>"
}) -join "`n"
if (-not $findingRows) { $findingRows = "<tr><td colspan='4'>No problems found.</td></tr>" }

$eventRowsHtml = ($script:EventRows | Sort-Object Time -Descending | Select-Object -First 300 | ForEach-Object {
    "<tr><td class='nw'>$($_.Time.ToString('yyyy-MM-dd HH:mm:ss'))</td><td>$(ConvertTo-HtmlText $_.Log)</td><td>$(ConvertTo-HtmlText $_.Level)</td>" +
    "<td>$(ConvertTo-HtmlText $_.Source)</td><td>$($_.EventId)</td><td>$(ConvertTo-HtmlText $_.Diagnosis)</td><td class='msg'>$(ConvertTo-HtmlText $_.Message)</td></tr>"
}) -join "`n"

$scoreColor = if ($rating -eq 'Good') { '#1a7f37' } elseif ($rating -eq 'Fair') { '#9a6700' } else { '#cf222e' }

$html = @"
<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<title>Health report - $(ConvertTo-HtmlText $env:COMPUTERNAME)</title>
<style>
 body{font-family:Segoe UI,system-ui,sans-serif;margin:0;background:#f6f8fa;color:#1f2328}
 header{background:#0b3d91;color:#fff;padding:20px 32px}
 header h1{margin:0;font-size:22px} header p{margin:4px 0 0;opacity:.85;font-size:13px}
 main{padding:24px 32px;max-width:1400px}
 .cards{display:flex;gap:16px;flex-wrap:wrap;margin-bottom:24px}
 .card{background:#fff;border:1px solid #d0d7de;border-radius:8px;padding:14px 20px;min-width:140px;cursor:pointer}
 .card .n{font-size:28px;font-weight:600} .card .l{font-size:12px;color:#57606a;text-transform:uppercase}
 .card.active{outline:2px solid #0b3d91}
 section{background:#fff;border:1px solid #d0d7de;border-radius:8px;margin-bottom:24px;overflow:hidden}
 section h2{font-size:16px;margin:0;padding:12px 16px;border-bottom:1px solid #d0d7de;background:#f6f8fa}
 table{border-collapse:collapse;width:100%;font-size:13px}
 th,td{text-align:left;vertical-align:top;padding:8px 12px;border-bottom:1px solid #eaeef2}
 .info th{width:200px;color:#57606a;font-weight:500}
 .badge{display:inline-block;padding:2px 8px;border-radius:10px;font-size:11px;font-weight:600;color:#fff}
 .badge.critical{background:#cf222e}.badge.warning{background:#bf8700}.badge.info{background:#6e7781}.badge.ok{background:#1a7f37}
 tr.critical td:first-child{border-left:4px solid #cf222e} tr.warning td:first-child{border-left:4px solid #bf8700}
 .det{color:#57606a;margin-top:4px;font-size:12px;word-break:break-word}
 .nw{white-space:nowrap} .msg{font-size:12px;color:#57606a;max-width:600px;word-break:break-word}
 details summary{cursor:pointer;padding:12px 16px;font-weight:600}
 footer{color:#57606a;font-size:12px;padding:0 32px 24px}
</style></head><body>
<header><h1>Windows health report: $(ConvertTo-HtmlText $env:COMPUTERNAME)</h1>
<p>Scanned $(Get-Date -Format 'yyyy-MM-dd HH:mm') &middot; event logs from the last $Days day(s) &middot; $(if ($IsAdmin) { 'run as Administrator' } else { 'NOT run as Administrator (partial results)' })</p></header>
<main>
<div class="cards">
 <div class="card" data-f="all"><div class="n" style="color:$scoreColor">$score</div><div class="l">Health score ($rating)</div></div>
 <div class="card" data-f="critical"><div class="n" style="color:#cf222e">$nCrit</div><div class="l">Critical</div></div>
 <div class="card" data-f="warning"><div class="n" style="color:#bf8700">$nWarn</div><div class="l">Warnings</div></div>
 <div class="card" data-f="info"><div class="n" style="color:#6e7781">$nInfo</div><div class="l">Info</div></div>
</div>
<section><h2>Findings</h2>
<table><thead><tr><th>Severity</th><th>Area</th><th>Issue</th><th>What to do</th></tr></thead>
<tbody>
$findingRows
</tbody></table></section>
<section><h2>System</h2><table class="info">
$infoRows
</table></section>
<section><details><summary>Event-log entries behind the findings ($($script:EventRows.Count), newest 300 shown; full list in the CSV)</summary>
<table><thead><tr><th>Time</th><th>Log</th><th>Level</th><th>Source</th><th>ID</th><th>Diagnosis</th><th>Message</th></tr></thead>
<tbody>
$eventRowsHtml
</tbody></table></details></section>
</main>
<footer>Generated by WinHealthScan $ScriptVersion. Read-only scan: nothing on this computer was changed.</footer>
<script>
document.querySelectorAll('.card').forEach(function(c){c.addEventListener('click',function(){
  var f=c.getAttribute('data-f');
  document.querySelectorAll('.card').forEach(function(x){x.classList.toggle('active',x===c&&f!=='all')});
  document.querySelectorAll('tr.f').forEach(function(r){r.style.display=(f==='all'||r.classList.contains(f))?'':'none'});
});});
</script>
</body></html>
"@
Set-Content -Path $htmlFile -Value $html -Encoding UTF8

Write-Host ''
Write-Host "Report saved:" -ForegroundColor Cyan
Write-Host "  HTML : $htmlFile"
Write-Host "  JSON : $jsonFile"
if ($script:EventRows.Count -gt 0) { Write-Host "  CSV  : $csvFile" }

if (-not $NoOpen) {
    try { Start-Process $htmlFile } catch { }
}
