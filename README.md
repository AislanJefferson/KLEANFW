# KLEANFW

**Field-ready firmware for the Quansheng UV-K1 / UV-K5 V3: radio-to-radio
text, hopping voice inversion and a firmware that goes easy on its own flash.**

[![Latest release](https://img.shields.io/github/v/release/AislanJefferson/KLEANFW?style=flat-square&label=release)](https://github.com/AislanJefferson/KLEANFW/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/AislanJefferson/KLEANFW/total?style=flat-square&label=downloads&color=blue)](https://github.com/AislanJefferson/KLEANFW/releases)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-green?style=flat-square)](LICENSE)
[![Stars](https://img.shields.io/github/stars/AislanJefferson/KLEANFW?label=stars&color=yellow)](https://github.com/AislanJefferson/KLEANFW)

> [!IMPORTANT]
> Only for UV-K1 / UV-K5 V3 radios with the **PY32F071 MCU and BK4829 RF chip**.
> Never flash it on UV-K5 V1/V2 or other BK4819 radios. KLEANFW is an
> independent project; read the [Legal notices](#legal-notices) before you
> flash it or transmit with it.

## Why KLEANFW

KLEANFW is aimed at small groups that carry the same radio: a team on a trail,
a club net or a family on a trip. When several people run the same firmware,
the radios can exchange short texts, confirm who is in range and, where the
rules allow it, keep casual listeners from following the conversation.

What sets KLEANFW apart:

- **Shared key, shared group.** One passphrase (CryKey) drives both the voice
  hopping and the message encryption.
- **Flash that lasts.** The SPI flash is erased far less often, so settings
  saves, Messenger traffic and tuning do not wear it out.
- **Safe defaults.** On a first install, transmit is limited to the stock UV-K5/K1
  bands (144–148, 220–225 and 430–440 MHz) until you change F Lock.
- **Room for fixes.** Rarely used features were moved out of the build so that
  bug fixes still fit the 118 KiB program flash.

## Screenshots

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/screenshots/kleanfw-receipts.png" width="384" alt="A sent message, Reached the top, back at camp 5 PM, with the line ACK: SWEEP BASE below it"><br>
      <b>Know who got your message.</b> 36 characters from radio to
      radio, no phone network. With receipts on, the radios that confirm it are
      named at the bottom.
    </td>
    <td width="50%" valign="top">
      <img src="docs/screenshots/kleanfw-heard.png" width="384" alt="The HEARD list with the radios LEAD, SWEEP and TRUCK, each with battery voltage, signal bars and signal level"><br>
      <b>See who is in range.</b> Send a PING, and each radio that
      answers shows up with its battery voltage and signal strength.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/screenshots/kleanfw-hop.png" width="384" alt="The main screen receiving on the channel TRAIL TEAM, 464.500 MHz, with the wave icon inverted"><br>
      <b>Keep the conversation in the group.</b> HOP changes the voice
      scrambler every 500 ms. The inverted wave icon, next to WIDE, shows this
      radio is in step. Only
      <a href="#legal-notices">where the rules allow it</a>.
    </td>
    <td width="50%" valign="top">
      <img src="docs/screenshots/kleanfw-spectrum.png" width="384" alt="The Spectrum of 48 memory channels, stopped on the peak of the channel SUMMIT RPT, 146.940 MHz"><br>
      <b>Find the activity at a glance.</b> Spectrum sweeps a range or
      your scan list, names the channel and lets you listen on the spot.
    </td>
  </tr>
</table>

<sub>Screens drawn by the KLEANFW 0.5.3 release firmware, running in an emulator
of the radio. Names and signals are examples.</sub>

## Highlights

**Talk**

- **HOP voice scrambler.** The inversion carrier changes every 500 ms in a
  sequence derived from the CryKey. Short data bursts at each PTT keep
  receivers in step, and late listeners catch up within 16 s.
- **Fixed scrambler** (2600–3500 Hz) for radios that only know classic
  inversion. Both scramblers work on FM only.
- **CALLTX.** A call melody sent over the air with F+9.

**Text**

- **Messenger.** 36-character messages with delivery receipts, retries,
  a 16-message Inbox, 8 sent messages and 8 reusable drafts. It listens in the
  background on any screen.
- **CryKey encryption.** With a passphrase set, the message text is sent
  XTEA-CTR encrypted. Radios without the same key simply never see it.
- **HEARD, Range Check and Auto Check.** See who answered, with battery voltage
  and signal strength, on demand or every 30 s to 10 min.

**Listen and scan**

- **Spectrum.** Sweep a frequency range, or only the channels of the current
  channel's scan list, then listen to a peak or jump straight to its saved
  channel.
- **Scanning** with an RSSI trail, scan-list switching on the fly and Full
  Watch over up to four channels.
- **Broadcast FM** with 48 named memories, through two small overlay apps.

**Built to last**

- Deferred flash erases, Messenger IDs reserved 64 at a time, and no
  calibration-sector writes on mute.
- **F Lock**: STOCK (default on a first install), GMRS/FRS, DISABLE ALL or
  UNLOCK ALL. It always applies; the per-channel TXLock can only block TX
  further.
- **Multiboot** with up to five firmware images and separate settings banks,
  plus room for up to 96 overlay apps (APRS, SSTV, tools, games), in the same
  shared memory pool as F4HWN v8.
- The **Quansheng stock firmware** can run from a slot too, with the same
  selector and a settings bank of its own (`tools/stockpatch`).

## Get started

1. **Back up.** Save a full CHIRP image, including calibration, with the module
   of the firmware you are running now. Keep a DFU recovery image at hand.
2. **Download** the files from the
   [latest release](https://github.com/AislanJefferson/KLEANFW/releases/latest):

   | File | What it is for |
   | --- | --- |
   | `KLEANFW-v0.5.3.bin` | The firmware |
   | `KLEANFW-v0.5.3-multiboot.bin` | The same image, named for a multiboot slot |
   | `KLEANFW_0.5.3_chirp_module.py` | CHIRP module for this version |
   | `FM-Search-Apps.zip` | Only `FMVFO.app`, `FMMemory.app` and `Search.app` |
   | `Apps.zip` | 27 apps, those three included. Games and demos are in the UV Studio catalog |
   | `SHA256SUMS.txt` | Checksums |

3. **Flash** the firmware with your usual tool (UV Studio, DFU, k5prog).
4. **Install the apps** from the **Apps** page of UV Studio, with the radio
   running. Broadcast FM needs both FM apps; frequency and tone search need
   `Search.app`. For AirCopy, APRS and FlashMap, use the files in `Apps.zip`,
   which are adapted to KLEANFW, and not the ones in the UV Studio catalog.
5. **Load the CHIRP module** with **File → Load Module**, then pick
   **Quansheng → UV-K1 / UV-K5 V3 KLEANFW**. Modules from other firmwares or
   versions can overwrite fields.

> [!NOTE]
> The first boot copies the firmware to the multiboot backup slot and shows
> `Init Main`: **do not switch the radio off** until it finishes. A version
> change also unlocks the keypad, turns display inversion off and turns
> `SetRxG` back ON. Coming from KLEANFW, your other settings stay. Coming from
> the original or another firmware, the side keys, light, beep and display start
> with [KLEANFW's own values](MANUAL.md#23-primeiro-boot-após-instalar-ou-atualizar),
> and `TXLock` is turned off on every channel: turn it on again where you only
> want to receive. Channels and calibration stay.

## Essential keys

Press **F**, release it, then press the second key.

| To | Press |
| --- | --- |
| Open Messenger | **F + MENU** |
| Listen to broadcast FM | **F + 0** |
| Switch between VFO and memory channels | **F + 3** |
| Search a frequency / a tone | **F + 4** / **F + STAR** |
| Open Spectrum | **F + 5** |
| Open the app list | **F + 7** |
| Start scanning | Hold **STAR** |
| Lock or unlock the keypad | Hold **F** |
| Pick a firmware slot | Hold **MENU** while switching on |
| Open the Service menu, where F Lock is | Hold **PTT + SIDE1** while switching on |

HEARD, where Range Check starts, has no fixed key: assign it to a side key or
to a long MENU press in **MENU → Keys**. The manual has the
[full key list](MANUAL.md#4-referência-rápida-de-atalhos).

## HOP and CryKey in 60 seconds

On **every** radio of the group:

1. **MENU → Msg → CryKey**: type the same passphrase, up to 10 characters
   (case sensitive).
2. On the channel you will use: **Channels → Scramb = HOP**, FM modulation.
3. Do not scan while you listen. While HOP is active the radio sets
   **MsgRx ON** and **VOX OFF** by itself.

After pressing PTT, **wait for the red LED before talking**, about 0.8 s: the
sync burst is sent twice and the microphone stays muted until the second one
ends. In a long transmission the LED goes off for a moment at each resync: pause
until it is back. A soft tick every half second on receive is normal.

With a CryKey set, message **text** is encrypted. Callsigns, message IDs,
receipts, PING/PONG and battery voltage still go out in clear, and there is no
message authentication. Without a CryKey the messages go out in plain text, and any
KLEANFW without a CryKey understands your HOP: **Scramb** then shows `NO KEY`.

> [!WARNING]
> HOP is spectrum inversion with a changing carrier, not encryption, and the
> Messenger encryption is not authenticated. Neither is meant for real
> security. Both are **forbidden on amateur bands** and restricted on many
> other services. See [Legal notices](#legal-notices).

## Compatibility

- **Messenger** talks to GOGUFW radios in plain text. Encrypted text needs
  KLEANFW and the same CryKey on both ends.
- **HOP** needs KLEANFW 0.2.0 or newer on every radio.
- **Apps** use the official F4HWN API 5, so the apps of F4HWN v8 and v7 work.
  The exceptions: AirCopy is refused with `CHECK APP/FIRMWARE`, F4HWN's
  all-in-one APRS closes at once and RFLog opens empty. `Apps.zip` has AirCopy
  and APRS adapted to KLEANFW, and [this tool](tools/f4hwn_apps/README.md) builds
  them together with the other F4HWN apps. The apps built on the KLEANFW
  extension need builds from 0.3.0 or newer; older ones show
  `CHECK APP/FIRMWARE`.
- **AirCopy** between two KLEANFW radios copies channels and settings; between
  KLEANFW and F4HWN v8, channels only.
- **Apps already installed** with 0.4.7 or older keep working, with their
  settings. Only the ones in the last positions (49 to 64) have to be installed
  again.
- **UV Studio and CHIRP** see `KLEANFW v8.0.0` over USB, which selects the F4HWN
  v8 app catalog. The radio itself shows `KLEANFW v0.5.3`.

## Documentation

The full user manual is in Portuguese: [MANUAL.md](MANUAL.md). Good places to
start:

- [Every menu item](MANUAL.md#6-menu): what it does, its options and default
- [Messenger](MANUAL.md#9-messenger) and [CryKey](MANUAL.md#11-criptografia-crykey)
- [Voice scrambler, fixed and HOP](MANUAL.md#12-scrambler-de-voz-fixo-e-hop)
- [Spectrum](MANUAL.md#17-spectrum) and [CHIRP](MANUAL.md#25-chirp)
- [Troubleshooting](MANUAL.md#28-solução-de-problemas) and
  [legal notices](MANUAL.md#30-avisos-legais-e-licenças)

What changed: [0.5.3 release notes](docs/releases/v0.5.3.md) and the full
[CHANGELOG](CHANGELOG.md). Found a bug? Open a
[GitHub issue](https://github.com/AislanJefferson/KLEANFW/issues) with the
firmware version, the channel settings and the steps to reproduce.

## Build

```bash
./compile-with-docker.sh   # firmware only -> build/Fusion/kleanfw.bin
./build-all.sh             # firmware + all apps + CHIRP module check -> build/dist/

# Without Docker: CMake, Ninja and arm-none-eabi-gcc
cmake --preset Fusion --fresh && cmake --build --preset Fusion
```

The image must fit in **120,832 bytes**, multiboot loader included; 0.5.3 uses
120,344. Setup guides: [VS Code with Docker](BUILD_WITH_VSCODE.md) and
[native on macOS](BUILD_VSCODE_MAC.md).

## Credits and license

KLEANFW builds on several generations of Quansheng community work; its code
base was originally derived from GOGUFW 3.6.2. The attribution below
describes the parts that directly reached this project or served as a
documented design reference.

| Project / contributor | Contribution used by KLEANFW |
| --- | --- |
| [Dual Tachyon](https://github.com/DualTachyon/uv-k5-firmware) | Original open UV-K5 firmware foundation, hardware drivers and AirCopy/FSK plumbing that the Messenger RF layer adapts on the BK4829 platform. |
| [OneOfEleven](https://github.com/OneOfEleven/uv-k5-firmware-custom) | Core custom-radio work inherited through the firmware lineage, including the AM-fix, scrambler and low-level radio foundations. |
| [fagci](https://github.com/fagci/uv-k5-firmware-fagci-mod) | Original Spectrum Analyzer implementation inherited and further adapted through egzumer, F4HWN, GOGUFW and KLEANFW. |
| [egzumer](https://github.com/egzumer/uv-k5-firmware-custom) | The custom-firmware base that brought together the OneOfEleven modifications, fagci Spectrum and the broader extended radio feature set. |
| [Armel / F4HWN](https://github.com/armel/uv-k1-k5v3-firmware-custom) | The Fusion base of GOGUFW, including the UV-K1/UV-K5 V3 integration, radio/UI improvements, menu categories, Action Picker, official multiboot implementation, overlay app ABI and UV Studio, and the original RF Log feature. Also the AirCopy, APRS and FlashMap apps (modified for KLEANFW) and the Sonde and Spectrum apps (unmodified) in `Apps.zip`. |
| [Johan Denoyer F4WAT](https://github.com/jdenoy) | The EPIRB 406, KISS TNC and QR Map apps (modified for KLEANFW) and the PMR446 app (unmodified) in `Apps.zip`. |
| [muzkr](https://github.com/muzkr/uv-k1-k5v3-firmware-custom) | Joint UV-K1/UV-K5 V3 PY32F071 port, board support, drivers and external SPI-flash/settings work used by the current platform. |
| [mrkusypl](https://github.com/mrkusypl/uv-k1-k5v3-firmware-custom) and [Tunas1337](https://github.com/Tunas1337) | Upstream optimization, FM/UI/Spectrum and hardware-support work incorporated through the F4HWN base. |
| [joaquimorg](https://github.com/joaquimorg/UV-KX-firmware) and [Kamil / NUNU](https://github.com/kamilsss655/uv-k5-firmware-custom) | Earlier UV-K5 radio-to-radio Messenger work that helped establish the feature and provided comparison material. NUNU's manual Spectrum behavior also served as a reference while correcting GOGUFW's manual mode. |
| [Gogu-Qs / GOGUFW](https://github.com/Gogu-Qs/GOGUFW-UV-K1-Messenger) | Original code base of KLEANFW (GOGUFW 3.6.2): Messenger, HEARD, multi-radio Range Check, wake/ACK/PONG reliability work, the CALLTX feature and melodies, FM names and Live RSSI, channel policies, the fixed per-channel scrambler integration, UI adaptations and CHIRP integration. |
| [Jacek Lipkowski SQ5BPF](https://github.com/sq5bpf/uvk5-reverse-engineering), EGZUMER, JOC2 and F4HWN | The Quansheng UV-K5 CHIRP driver and its adaptations, from which the KLEANFW CHIRP module is derived. |
| [AislanJefferson](https://github.com/AislanJefferson) | KLEANFW: HOP voice scrambler, CryKey and encrypted Messenger text, Spectrum rework, flash-wear reduction, F Lock STOCK and GMRS/FRS plans, menu-category integration, the fixes listed in the CHANGELOG and the user manual. |

The GOGUFW project also thanks [lohtse](https://github.com/lohtse),
[mkalin22](https://github.com/mkalin22), Konstantin Leibovitch and
[Robby69](https://github.com/robby69), as well as the other community members
who supplied reproducible real-radio reports, build-configuration feedback and
regression testing for Messenger, Range Check, Spectrum, FM and radio safety.

**Licenses.** The firmware is distributed under the
[Apache License 2.0](LICENSE). Copyright and license headers already present in
individual source files remain in force; files changed by KLEANFW carry a
"Modified by AislanJefferson for KLEANFW" notice and files added by KLEANFW
carry their own header. The [NOTICE](NOTICE) file must be kept with any
redistribution. The CHIRP module (`KLEANFW_*_chirp_module.py`) is licensed
under the GNU GPL v2 or later ([LICENSE-GPL-2.0.txt](LICENSE-GPL-2.0.txt)).
Bundled third-party components keep their own licenses: Arm CMSIS
(Apache-2.0), CherryUSB (Apache-2.0) and mpaland's embedded printf (MIT).

## Legal notices

- **No warranty.** KLEANFW is provided "AS IS", without warranties or
  conditions of any kind, and the authors are not liable for any damage
  (Apache License 2.0, sections 7 and 8). Flashing custom firmware can brick
  the radio or erase its calibration. Back up the radio and its calibration
  first, and keep a DFU recovery image.
- **No affiliation.** KLEANFW is an independent project, not affiliated with,
  sponsored by or endorsed by Gogu-Qs, Armel / F4HWN, Quansheng or any other
  project named here. Quansheng, UV-K1 and UV-K5 are trademarks of their
  owners; GOGUFW is the name of the Gogu-Qs project. These names are used only
  to describe the code's origin and the supported hardware.
- **Radio regulations.** You are responsible for complying with the licensing,
  frequency, power, emission and equipment-certification rules of your
  country. Modified firmware can void the type approval (for example Anatel
  homologation) of the radio. `F Lock = UNLOCK ALL` allows TX outside the
  frequencies you may be authorised to use.
- **Scrambler and encryption.** Transmissions encoded to obscure their meaning
  are prohibited in the amateur service by national rules in most countries
  (for example FCC 47 CFR §97.113(a)(4) in the USA) and, between countries,
  by the ITU Radio Regulations (Article 25.2A). They are restricted on many
  other services too. Use the scrambler, HOP and CryKey only where they are allowed.
  None of them provides security: HOP is a hopping spectrum inversion, and
  the Messenger encryption has no authentication.
- **Cryptography.** The firmware contains cryptographic software (XTEA). Check
  the laws of your country on using, importing and exporting it.
