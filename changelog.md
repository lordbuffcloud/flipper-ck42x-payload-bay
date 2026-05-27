# Changelog

## v0.4

- First public catalog submission.
- Loads selected text payloads from the /ext/ck42x-payloads folder.
- Adds built-in HID runner for basic DuckyScript-style lab payloads.
- Adds Mass Storage companion launch path for artifact write-back labs.
- Adds on-device lab notes and authorization boundary copy.

## v0.6

- Align with ck42x.com browser installer v0.6 (badkb_exfil device path).
- Remove embedded payload staging from the on-device menu.
- Exfil Disk auto-handoff after successful inject; Load Payload / Inject / Exfil Disk menu.

## v0.7

- Menu: 1 PayloadBay CLI (downloads payloadbay.ps1 on host), 2 Load Payload, 3 Inject, 4 Exfil Disk.
- STORAGE-HANDOFF payloads auto-open Exfil Disk after inject; host runs scripts from PAYLOADBAY disk.
- Matches ck42x.com hub v0.7 and payloadbay-exfil-fat16.img with scripts/browser_copy.ps1 and scripts/osint_cli.ps1.
