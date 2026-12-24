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
| AirCopy | Refused: `CHECK APP/FIRMWARE` | Not adapted yet, left out |
| APRS | Closes at once: it needs a receiver inside the firmware | Not adapted yet, left out |

Adapted apps keep their name and have `-klean` in their version. The screens of
F4HWN's APRS app (`aprsrx`, `aprstx`, `aprsedit`, `aprsdigi`) and its test
helpers are not apps of their own there either.

## Good to know

- Apps are identified by name: installing one replaces the app of the same name.
  21 of these share their name with an app of KLEANFW's own set.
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
