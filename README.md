# CK42X Payload Bay

CK42X Payload Bay: Flipper Zero USB payload lab launcher.

- load one `.txt` payload from `/ext/ck42x-payloads`
- inject the selected file through the built-in HID runner
- open a Mass Storage companion app with `/ext/apps_data/mass_storage/payloadbay.img`
- read the on-device lab notes and authorization boundary

Payload Bay does not ship with payload `.txt` files. The CK42X browser page installs the FAP, creates the payload directory, and installs the Mass Storage companion/disk image. Payload files come from their own review pages or are copied manually by the operator.

## Safety boundary

Use Payload Bay only on systems you own or have written permission to test. It does not bypass Flipper firmware USB-mode limits, silently switch USB modes, steal credentials, or verify legal scope for the operator.

## Build

```bash
ufbt
```

Expected output:

```text
dist/ck42x_payload_bay.fap
```

## Device flow

1. Install the FAP to `/ext/apps/USB/ck42x_payload_bay.fap`.
2. Copy reviewed `.txt` payload files to `/ext/ck42x-payloads`.
3. Open `Apps > USB > Payload Bay`.
4. Choose `1 Load Payload` and select one `.txt` file.
5. Choose `2 Inject` only on an authorized lab host.
6. Choose `3 Mass Storage` when the lab workflow asks for artifact write-back.

## Notes

The app includes a limited DuckyScript-style HID runner for basic lab payloads: comments, delays, text strings, Enter, simple keys, and modifier combos. It is meant for bounded training workflows, not unsupervised payload execution.
