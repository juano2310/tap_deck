<#
Flashes the ready-built Tap Deck firmware to the ESP32 board on USB.

    powershell -ExecutionPolicy Bypass -File .\flash.ps1                # finds the port by itself
    powershell -ExecutionPolicy Bypass -File .\flash.ps1 -Port COM5     # or name it
    powershell -ExecutionPolicy Bypass -File .\flash.ps1 -DryRun        # only show what it would run

It writes the whole 4 MB image, so saved Wi-Fi and room settings are cleared.
It uses esptool: the copy in Arduino's ESP32 core if there is one, otherwise Python's
(installed with pip if missing).
#>
param(
    [string]$Port = "",
    [int]$Baud = 460800,
    [switch]$DryRun
)

$name = "tapdeck-0.1.0-full-4MB.bin"
$image = $null
foreach ($dir in @($PSScriptRoot, (Join-Path $PSScriptRoot "build"))) {
    $candidate = Join-Path $dir $name
    if (Test-Path $candidate) { $image = $candidate; break }
}
if (-not $image) { Write-Host "Cannot find $name next to this script or in its build folder." -ForegroundColor Red; exit 1 }
if ((Get-Item $image).Length -ne 4194304) { Write-Host "$name is not 4,194,304 bytes long. Download it again." -ForegroundColor Red; exit 1 }

function Test-Esptool($cmd) {
    # true when this command line runs esptool and prints its version
    $rest = @()
    if ($cmd.Count -gt 1) { $rest = $cmd[1..($cmd.Count - 1)] }
    try { $out = & $cmd[0] @rest version 2>$null } catch { return $false }
    return ($LASTEXITCODE -eq 0 -and ($out -join " ") -match "\d+\.\d+")
}

function Find-Esptool {
    foreach ($exe in "esptool", "esptool.py") {
        $found = Get-Command $exe -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found -and (Test-Esptool @($found.Source))) { return @($found.Source) }
    }
    if ($env:LOCALAPPDATA) {
        $arduino = Join-Path $env:LOCALAPPDATA "Arduino15\packages\esp32\tools\esptool_py"
        if (Test-Path $arduino) {
            $exes = Get-ChildItem $arduino -Recurse -Filter "esptool.exe" -ErrorAction SilentlyContinue | Sort-Object FullName -Descending
            foreach ($exe in $exes) { if (Test-Esptool @($exe.FullName)) { return @($exe.FullName) } }
        }
    }
    foreach ($py in "py", "python", "python3") {
        if (-not (Get-Command $py -ErrorAction SilentlyContinue)) { continue }
        if (Test-Esptool @($py, "-m", "esptool")) { return @($py, "-m", "esptool") }
    }
    foreach ($py in "py", "python", "python3") {
        if (-not (Get-Command $py -ErrorAction SilentlyContinue)) { continue }
        Write-Host "Installing esptool with $py -m pip ..."
        & $py -m pip install --user esptool 2>$null | Out-Null
        if (Test-Esptool @($py, "-m", "esptool")) { return @($py, "-m", "esptool") }
    }
    return $null
}

function Find-Port {
    # every COM port Windows knows, with its device name
    $all = @(Get-CimInstance Win32_PnPEntity -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.Name -match "\((COM\d+)\)") { New-Object psobject -Property @{ Port = $Matches[1]; Name = $_.Name } }
    })
    # the USB serial chips used on ESP32 boards
    $usb = @($all | Where-Object { $_.Name -match "CH34|CH91|CP21|USB.SERIAL|USB Serial|Silicon Labs|FTDI|UART|JTAG" })
    if ($usb.Count -eq 1) { return $usb[0].Port }
    if ($usb.Count -eq 0) {
        Write-Host "No USB serial port found." -ForegroundColor Red
        Write-Host "Plug the board in with a data cable. If Device Manager shows an unknown device, install the CH340 or CP210x driver."
        if ($all.Count -gt 0) { Write-Host "Other ports here:"; $all | ForEach-Object { Write-Host ("  " + $_.Name) } }
        return $null
    }
    Write-Host "More than one USB serial port:"
    $usb | ForEach-Object { Write-Host ("  " + $_.Name) }
    $answer = Read-Host "Which one is the Tap Deck board (for example COM5)"
    if ($answer -match "^COM\d+$") { return $answer.ToUpper() }
    return $null
}

$esptool = @(Find-Esptool | Where-Object { $_ })
if ($esptool.Count -eq 0) {
    Write-Host "esptool was not found and could not be installed." -ForegroundColor Red
    Write-Host "Install Python from python.org (tick 'Add python.exe to PATH'), open a new PowerShell window and run this again."
    exit 1
}
$rest = @()
if ($esptool.Count -gt 1) { $rest = $esptool[1..($esptool.Count - 1)] }
$version = (& $esptool[0] @rest version 2>$null | Where-Object { $_ -match "^\d+\.\d+" } | Select-Object -Last 1)
$write = "write_flash"
if ($version -and ([int]($version -split "\.")[0]) -ge 5) { $write = "write-flash" }     # esptool 5 renamed the command

if (-not $Port) { $Port = Find-Port }
if (-not $Port) { exit 1 }

$flashArgs = $rest + @("--chip", "esp32", "--port", $Port, "--baud", "$Baud", $write, "0x0", $image)
Write-Host ("esptool " + $version + " on " + $Port)
Write-Host ("> " + $esptool[0] + " " + ($flashArgs -join " "))
if ($DryRun) { exit 0 }

& $esptool[0] @flashArgs
if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "Flashing failed." -ForegroundColor Red
    Write-Host "If it stopped at 'Connecting....', hold the BOOT button on the board, run this again, and let go once it starts writing."
    Write-Host "If the port could not be opened, close Arduino's serial monitor or any other program using $Port."
    exit 1
}
Write-Host ""
Write-Host "Done. The board restarts by itself." -ForegroundColor Green
Write-Host "First start: join the Wi-Fi network TapDeck-Setup, open http://192.168.4.1 and enter your home network."
