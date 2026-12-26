<#
Flashes Tap Deck firmware to the LCDwiki 3.5" ESP32-S3 board on USB.

    powershell -ExecutionPolicy Bypass -File .\flash.ps1                # the latest release, finds the port by itself
    powershell -ExecutionPolicy Bypass -File .\flash.ps1 -Update        # keeps Wi-Fi, room and pairings
    powershell -ExecutionPolicy Bypass -File .\flash.ps1 -Port COM5     # or name the port
    powershell -ExecutionPolicy Bypass -File .\flash.ps1 -Local         # the image in the build folder, no download
    powershell -ExecutionPolicy Bypass -File .\flash.ps1 -DryRun        # only show what it would run

Without -Update the saved Wi-Fi, room and pairings are cleared.
It uses esptool: the copy in Arduino's ESP32 core if there is one, otherwise Python's
(installed with pip if missing).
#>
param(
    [string]$Port = "",
    [int]$Baud = 460800,
    [switch]$Update,
    [switch]$Local,
    [switch]$DryRun
)

$board = "3.5-lcdwiki"
$chip = "esp32s3"
$feed = "https://juano2310.github.io/tap_deck/firmware/"
$temp = [System.IO.Path]::GetTempPath()
$image = $null

if (-not $Local) {
    $ProgressPreference = "SilentlyContinue"          # the progress bar makes Windows PowerShell downloads slow
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        $release = Invoke-RestMethod -UseBasicParsing -Uri ($feed + "manifest.json")
        $full = $release.boards.$board.full
        $file = Join-Path $temp $full.file
        Invoke-WebRequest -UseBasicParsing -Uri ($feed + $full.file) -OutFile $file
        if ((Get-FileHash $file -Algorithm SHA256).Hash -ne $full.sha256) { throw "the download is damaged" }
        $image = $file
        Write-Host ("Firmware " + $release.version + ", the latest release")
    } catch {
        Write-Host "Could not get the latest release ($($_.Exception.Message)). Using the image in the build folder." -ForegroundColor Yellow
    }
}
if (-not $image) {
    $image = Join-Path (Join-Path $PSScriptRoot "build") "tapdeck-$board-full.bin"
    if (-not (Test-Path $image)) { Write-Host "Cannot find $image" -ForegroundColor Red; exit 1 }
}

$parts = @("0x0", $image)
if ($Update) {
    # Leave out the settings between 0x9000 and 0xe000. The part at 0xe000 says which of the two
    # firmware slots runs: without it the board could go on starting the old one.
    $bytes = [System.IO.File]::ReadAllBytes($image)
    $slot = Join-Path $temp "tapdeck-slot.bin"
    $app = Join-Path $temp "tapdeck-app.bin"
    [System.IO.File]::WriteAllBytes($slot, [byte[]]$bytes[0xe000..0xffff])
    $rest = New-Object byte[] ($bytes.Length - 0x10000)
    [Array]::Copy($bytes, 0x10000, $rest, 0, $rest.Length)
    [System.IO.File]::WriteAllBytes($app, $rest)
    $parts = @("0xe000", $slot, "0x10000", $app)
}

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
        Write-Host "Plug the board in with a data cable. If Device Manager shows an unknown device, try another cable: this board needs no driver."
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

$flashArgs = $rest + @("--chip", "esp32s3", "--port", $Port, "--baud", "$Baud", $write) + $parts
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
Write-Host "Done. Now unplug the board and plug it in again: the screen only resets when power is cut." -ForegroundColor Green
if (-not $Update) { Write-Host "First start: join the Wi-Fi network TapDeck-Setup, open http://192.168.4.1 and enter your home network." }
