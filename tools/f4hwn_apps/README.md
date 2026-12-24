# F4HWN's apps for KLEANFW

Builds the overlay apps (`.app`) of F4HWN's firmware so that they work on
KLEANFW. It needs Docker and a clone of `armel/uv-k1-k5v3-firmware-custom`:

```bash
tools/f4hwn_apps/build.sh ~/uv-k1-k5v3-firmware-custom           # every app
tools/f4hwn_apps/build.sh ~/uv-k1-k5v3-firmware-custom flashmap  # only some
```

The files land in `build/Apps-F4HWN/`, ready for UV Studio. The current commit
of the clone is built, in a container that sees the clone read-only.

## What is adapted

Both firmwares give apps the same functions, so most apps are built as they are.
The script compares those with the files F4HWN published
(`archive/apps/<version>`) and says which are identical.

| App | On KLEANFW as published by F4HWN | Here |
|---|---|---|
| FlashMap | Shows the Messenger data and the FM station names as free space | Names them, and marks as unused what only F4HWN writes |
| RF Log | Opens an empty list: KLEANFW keeps no RX/TX log | Left out |
| AirCopy | Refused: `CHECK APP/FIRMWARE` | Copies channels and settings over the air, see below |
| APRS | Closes at once: it needs a receiver inside the firmware | Has its own receiver, see below |

The three adapted apps are also in `Apps.zip`, in the KLEANFW releases. They keep
their name and have `+klean` in their version. UV Studio takes `-klean` for a
version older than the official one, and would offer to replace the app with it.

The screens of F4HWN's APRS app (`aprsrx`, `aprstx`, `aprsedit`, `aprsdigi`) and
its test helpers are not apps of their own there either.

### APRS

The screens, their keys, the messages and the digipeater are F4HWN's. What
differs:

- It receives, acknowledges and repeats packets only while it is open. The last
  4 packets are kept, until the app is left.
- Key `4` of the TX screen turns the automatic acknowledgement of messages on
  and off (`ACK` on the bottom line). F4HWN has a firmware menu for it. It is off
  at first, and the choice is saved. `F Lock` and `TXLock` still apply.
- Key `7` of the RX screen shows the position as a QR code, with QR Map
  installed. `MENU` opens it in GeoNav, as in the original.
- F4HWN's firmware refuses this version (`NOT SUPPORTED`): with both firmwares in
  the radio, the app list is shared.

### AirCopy

Copies one bank of 128 channels, the settings, or all of it from one radio to
another on 434.5 MHz. The screens, the keys and the way a copy goes are F4HWN's.
What differs:

- Over the air only: no cable, and no copy of the whole flash.
- Channels can also be copied from and to F4HWN v8 with its own AirCopy. One with
  `No FSK TX` or `No Roger` reaches F4HWN without them and with a 12.5 kHz step.
  `SETTINGS` and `ALL MEM+SET` work between two KLEANFW radios only, because the
  two firmwares give some of those bytes different meanings: each refuses the
  other's.
- After receiving something, leaving the app restarts the radio
  (`EXIT WILL RESTART`): the firmware still has the old channels and settings in
  RAM, and would write them back.
- When a copy cannot start, the screen says why. The radio that receives answers
  every frame, so both must be allowed to transmit on 434.5 MHz: `F Lock` on
  `STOCK` or `UNLOCK ALL`.
- It writes only to the channels and settings of the settings bank in use, and to
  one work sector (`0x017000`). Messenger data, keys, FM station names,
  calibration, firmware slots and apps are neither copied nor touched.
- `SETTINGS` carries the sender's `F Lock` and callsign, as in the original. Each
  radio keeps its own battery calibration.
- F4HWN's firmware refuses this version (`NOT SUPPORTED`).

What is already equal is not written again. A bank that is different from end to
end takes about a minute and 10 sector erases, as in the original.

## Good to know

- Apps are identified by name: installing one replaces the app of the same name.
  21 of these share their name with an app of KLEANFW's own set.
- GeoNav takes your own position from the Edit screen of the APRS app built here,
  not from KLEANFW's APRS Edit.
- KISS TNC ignores the VFO on KLEANFW. It uses the frequency set in KLEANFW's
  APRS TX, or 144.800 MHz when that app is not installed.

## Files

| Path | Purpose |
|---|---|
| `build.sh` | The whole build (`--help`) |
| `patches/<app>.patch` | Changes to F4HWN's files, applied to a copy |
| `src/<app>/` | Files added to the app's folder |
| `patches/common.patch` | What more than one adapted app needs |

A patch that does not fit another version of F4HWN's code is reported by name;
the other apps are still built.
