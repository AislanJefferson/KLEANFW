# Changelog

KLEANFW is a modified version of GOGUFW by Gogu-Qs. The KLEANFW releases come
first. The GOGUFW history (upstream, by Gogu-Qs) is kept unchanged below them.

## KLEANFW 0.5.4 — 2027-01-01

On a channel with **Scramb**, the scrambler now covers the voice for the whole over.
A HOP over no longer goes silent when the radio that listens is busy, nor garbled when
the signal fades for less than 2 s with Dual or Full Watch on. An answer without the
scrambler after a HOP over is now heard with **STE** OFF too.

An upgrade no longer turns **SetRxG** back ON, and a program on the cable gets less in
the way of PTT. Most of what is not about the scrambler comes from F4HWN 8.0.0.
**Install the Beacon and KISS TNC apps again**, from `Apps.zip`: UV Studio offers
neither, because its catalog only has the official apps. The other apps are those of
0.5.3. Image 119,336 / 120,832 bytes (1,496 bytes free).

The changes to PTT, the light, the USB and Beacon were tested on a radio. Those to the
scrambler and HOP, **SetRxG** after an upgrade and the incomplete commands were only
checked in a simulator of the radio.

Published again on the same day, with **SetCtr** 10 on a first install. Only the firmware
image changed: the apps and the CHIRP module are the same files.

### Fixed

- **Scrambler**: on a channel with **Scramb**, fixed or HOP, every over began with a
  moment of voice in the clear: 10 ms, or 0.3 s with **PTT ID**. With PTT ID at the end
  and **D ST** ON, 60 ms more after PTT was released. The voice now only goes out with
  the scrambler on.
- **Scramb menu during HOP**: with the menu open on **Scramb**, part of an over sent in
  HOP went out in the clear, and an over received in HOP could not be understood.
- **HOP over that went silent**: when the radio that listens was busy just as a burst
  ended, for example saving the second of two settings changed during the over, it could
  stay silent for up to 16 s. It was rare. Only the radio that listens needs this version.
- **HOP with Dual or Full Watch**: the radio could go back to its other channels in the
  middle of a HOP over, and the rest was garbled for up to 16 s. This happened when the
  signal faded for more than 1 s with **RxMode** on `MAIN TX DUAL RX` or
  `MAIN TX FULL RX`, the one of a first install. It also happened in any Dual or Full
  Watch mode when a weak signal only opened the squelch after the start of the over. Once
  it has received a burst, the radio now stays on the HOP channel until the over ends, or
  until 2 s pass without a signal. Only the radio that listens needs this version.
- **Answer without the scrambler after a HOP over**: with **STE** OFF on either radio, an
  answer that started in the first 2 s after the over (1 s in `MAIN TX DUAL RX` and
  `MAIN TX FULL RX`) sounded garbled to its end. A HOP over now always ends with the 0.2 s
  tone that **STE** sends, and a radio with **STE** OFF listens for it too, without cutting
  its audio. The answer is clear from 0.5 s after the over on. For the full effect, both
  radios need this version.
  - It still sounds garbled when the end of the over does not arrive: a signal that fades
    before it, a radio on 0.5.3 or older with **STE** OFF, or a repeater, which usually
    does not pass that tone on. To hear it, hold SIDE1 twice (the **SCRAMBLE** action):
    once turns the scrambler off, twice turns it on again for the next HOP over.
  - With **STE** OFF, each HOP over is 0.2 s longer.
  - A rare case is worse with **STE** OFF on the radio that listens, and is now as with
    **STE** ON: if it mistakes a sound for that tone and the signal then fades for 0.5
    to 2 s, the voice is garbled until the next burst, up to 16 s later.
- **SetRxG after an upgrade**: each new version turned it back ON. It now stays as you
  left it. It still starts ON when you come from the original or another firmware.
- **PTT in ONEPUSH with a program connected**: with **SetPTT** on ONEPUSH, CHIRP or UV
  Studio made the radio press its own PTT about 25 times a second. It did not transmit,
  but it erased the number being typed, and the first press of PTT after the program was
  done could be ignored.
- **Transmission cut by UV Studio**: when UV Studio read the list of firmware slots, a
  transmission in progress ended, with any **SetPTT**. It now goes on. Connecting a
  program, or reading and writing the radio, still ends it.
- **KISS TNC**: the test packet (key 2) cut a longer callsign to 6 characters, which made
  it someone else's, and let a `/` through. It now only carries a callsign of 1 to 6
  letters and digits, and `NOCALL` in any other case.
- **Commands over the cable**: a write command that arrived incomplete could put old
  bytes in the channels or settings. It is now ignored. CHIRP, UV Studio and
  `install_app.py` work as before.
- **Radio not found over USB after installing the firmware**: with the cable connected,
  the computer could go on seeing the radio in install mode, and UV Studio or CHIRP only
  found it after you switched it off and on. At each start the radio now leaves the USB
  and comes back, which adds 0.05 s.

### Changed

- **HOP without a CryKey**: **Scramb** now shows `NO KEY` under `HOP`, because any KLEANFW
  without a CryKey understands that voice.
- **Light with the cable**: connecting CHIRP or UV Studio no longer turns the light of the
  screen off. **BLTime** goes on counting from the last key.
- **Beacon 1.6+klean**: with CALL or CALL MOE chosen and no callsign in the radio, the
  screen now asks for it with `Set CllSgn`, instead of showing `FOX CALL`.
- **SetCtr on a first install**: the contrast of the screen now starts at 10 instead of 15,
  on a radio that comes from the original firmware or from another one, after `Reset ALL`
  and on a settings bank never used. An upgrade of KLEANFW keeps the value that the radio
  has, and so does a radio already on 0.5.4: choose 10 in the menu if you want it. Only
  checked in the simulator. Added when 0.5.4 was published again on 2027-01-01.

## KLEANFW 0.5.3 — 2026-12-31

Broadcast FM: calls are no longer missed while a scan is stopped on a station, the
auto scan and Ch Save keep the right stations, and PTT answers a call. **Install both
FM apps again**, `FMVFO.app` and `FMMemory.app` 3.6.4: most of this is in them. The
other apps are those of 0.5.2. The call melody (F+9) arrives whole on the other radio.
Image 120,344 / 120,832 bytes (488 bytes free).

### Fixed

- **CALLTX (F+9)**: from a Wide channel, the melody closed the squelch of the radio that
  receives it, and only the first note of each half was heard. It is now always sent in
  Narrow (N+ with **SetNFM** NARROWER), whatever the W/N of the channel. A radio in Wide
  hears it quieter than before. Only the radio that sends needs this version.
- **Calls while an FM scan is stopped**: after `*` stopped on a station, the selected
  channel stayed silent until EXIT. A call now interrupts FM there too. When FM comes
  back, UP/DOWN goes on with the scan.
- **FM in CROSS BAND**: FM listened to the VFO that transmits. Signals on it interrupted
  FM, and calls on the VFO that receives were missed.
- **FM silent for 5 seconds**: this could happen right after opening FM, or when it
  came back from a call, with nothing on the channel.
- **FM on a channel with CTCSS/DCS**: a signal without the tone of the channel turned FM
  off for as long as it lasted, and 5 seconds more, with nothing to hear. FM now goes on,
  and only a call with the right tone interrupts it.
- **FM auto scan**: UP, DOWN and F+1 changed its direction or its band halfway, and the
  memories ended up with repeated or missing stations. They now do nothing until it
  ends. An auto scan that finds no station in FM Memory goes to FM VFO.
- **Ch Save in FM**: with only one digit typed, MENU saved over a memory that was not
  on the screen. Now any key other than a digit only drops it. Over a memory in use,
  the box asks `SAVE?` instead of repeating its name.
- **FM signal bars**: they could show the level of the station before, and with
  **Live RSSI** OFF they stayed that way.
- **FM manual scan**: its first step was too quick and could skip the next station.
- **Typing an FM frequency**: `9`, EXIT, `1` `0` `1` `3` did not tune 101.3.
- **FM without `FMMemory.app`**: an auto scan or F+3 closed FM, and F+0 did not open it
  any more. FM now stays in the VFO. Both apps are still needed to use the memories.
- **Battery icon in FM**: it kept showing the charge of when FM was opened.
- **MONITOR and apps**: with MONITOR on, the first call received after opening an app
  from F+7 never ended, even after leaving the app, and FM did not come back. Opening
  an app now turns MONITOR off.
- **FM right after a HOP call**: opened during the call or just after it, FM played with
  the noise of the empty channel on top, until the next call.
- **Memory wear**: an FM auto scan writes less to the radio's memory when no station
  has a name.
- **Building with an option off**: the firmware did not compile without CALLTX, VOX, FM,
  UART, USB or nine other options of the `Fusion` preset. This does not affect the
  published image.

### Added

- **PTT answers a call in FM**: during a call that interrupted FM, and in the 5 seconds
  after it, PTT closes FM. That press does not transmit: release it and press again to
  talk. With the keypad locked (hold `F`), PTT does nothing and only EXIT closes FM.

### Changed

- **FM band of a first install**: 87.5–108 MHz, instead of 64–76 MHz. An upgrade does
  not change the band: if FM opens at 64 MHz, press F+1.

## KLEANFW 0.5.2 — 2026-12-26

HOP no longer goes silent for seconds after a damaged burst, more of its overs start
in step on a weak signal, and the red LED tells when to talk. A first install starts
with settings chosen for KLEANFW. HOP sends the same as before, so it works with
radios from 0.2.0 on. The apps are those of 0.5.1. Image 119,976 / 120,832 bytes
(856 bytes free).

### Fixed

- **HOP after a damaged burst**: when a HOP burst arrived with errors, as it can
  on a weak signal, the receiver went silent until the next good one: up to 8 s at
  the start of an over, and up to 16 s later on, even if it was already in step.
  The voice now goes on right after the burst, and a first burst with errors no
  longer keeps the radio from using its repetition 0.5 s later, in Dual and Full
  Watch too. With another CryKey the over stays mute, as before. What goes on the
  air did not change: only the radio that listens needs this version.
- **Whistle at the start of a HOP over**: on a channel with CTCSS or DCS, or when
  the squelch opened late, the second burst could be heard. It is now silent.
- **HOP over that went silent**: when the radio took something in a strong signal
  for the end of the transmission, or `Sql` was changed during a HOP over, the rest
  of that over could stay silent: 2 times in 100, in simulation. The radio now
  notices that the signal is still there.
- **HOP and saving a setting**: on a radio whose memory is slow to write, a setting
  saved just as a burst arrived put the receiver's hops up to 0.3 s late, and the
  start of every hop was heard scrambled until the next resync. It now keeps the
  timing it already had. The first resync of an over, at 8 s, can still be affected.
- **Roger MDC**: the microphone stayed on while the MDC signal was sent at the end
  of a transmission, and about 0.2 s of voice went out without the scrambler, on HOP
  channels too. It is now cut.

### Added

- **HOP on a weak signal**: a burst with a single wrong bit in its data is corrected
  and used, so more overs start in step. By calculation, with 1% of the bits wrong
  the chance goes from 62% to 86%.
- **Answer in the clear after a HOP over**: whoever answered without the scrambler
  less than 2 s after a HOP over was heard scrambled from start to end. The radio
  now leaves the HOP session 0.5 s after the over, if **STE** is ON in both radios,
  as it is by default.
- **Red LED in HOP**: it tells when to talk. It stays off while the bursts cut the
  microphone, for about 0.8 s after the PTT and 0.3 s at each resync. The radio is
  already transmitting in that time.

### Changed

- **Settings of a first install**: a radio that comes from the original firmware or
  from another one, a radio after `Reset ALL` and a settings bank never used
  (`SetCfg`) now start with `F1Long` = SCRAMBLE, `Beep` = OFF, `SetRxA` = SOFT in AM
  and USB, `SetTmr` = OFF, `BLMax` = 1, `SetMet` = CLASSIC and `SetGUI` = TINY.
  `F1Shrt` = MONITOR, `F2Shrt` = COMPAND RX, `F2Long` = WIDE NARROW, `M Long` = MODE
  and `BLMin` = 0 were already the defaults after `Reset ALL`, and are now set when
  coming from another firmware too. **An upgrade of KLEANFW changes none of these
  settings.** `BLMax` = 1 is the dimmest light: raise it if the screen is hard to
  read. With `Beep` OFF, the double beep of a refused key and the low battery beep are
  silent too; the battery icon still blinks.

## KLEANFW 0.5.1 — 2026-12-24

Receiving a message no longer changes the W/N of the channel, and F4HWN's
AirCopy, APRS and FlashMap come adapted to KLEANFW, in `Apps.zip`. No installed
app has to be replaced: eight have new files, but only their version text changed,
because of UV Studio. Image 119,484 / 120,832 bytes (1,348 bytes free).

### Fixed

- **Messenger and W/N**: while a message, a PING or an ACK was arriving, the
  radio changed the W/N of the channel to Narrow, and gave it back later. On a
  Wide channel, if the signal dropped in the middle of a message, and with
  **MsgAck** OFF possibly after a whole one too, the next voice was heard through
  the narrow filter, which distorts a Wide signal. A key pressed at that moment
  found the wrong width: **F+6**, **UP** and **DOWN** could save the VFO as
  Narrow, and **WIDE NARROW** did nothing. Receiving no longer touches the
  channel. Messages still go out with the narrow deviation. A W/N already saved
  wrong does not come back by itself: if a VFO shows `NAR` or `N` and you did not
  choose it, set **W/N** to WIDE again.
- **UV Studio and the adapted apps**: UV Studio compares the version of an
  installed app with its catalog, and reads `-klean` at the end as a test version.
  It offered to replace KLEANFW's ACARS RX, QR Map, Sonde M10, Sonde MRZ, Sonde
  RS41, SSTV and SystemInfo with the official apps, and showed EPIRB 406 as
  incompatible with the firmware. Their versions now end in `+klean`, which it
  does not compare, so it will not announce new official versions of them. Nothing
  else changed in them: install them again only to be rid of the notices. Their
  settings are kept.

### Added

- **F4HWN's apps, built for KLEANFW**: `tools/f4hwn_apps/build.sh` builds 50 apps
  from a clone of F4HWN's repository. For v8.0.0, 47 of them are the official
  files byte for byte. The other three are adapted. The official AirCopy and APRS
  still do not work on KLEANFW, and RFLog is left out because its list would
  always be empty.
- **AirCopy, adapted**: copies channels and settings from one radio to another on
  434.5 MHz. Channels can also be copied from and to F4HWN v8. The radio that
  receives restarts on leaving the app, so that the new channels and settings are
  the ones in use. Messages, CryKey, FM station names, calibration and apps are
  not copied.
- **APRS, adapted**: F4HWN's all-in-one app, with its own receiver. It receives,
  exchanges messages with acknowledgement and repeats packets while it is open,
  and opens a received position in QR Map or in F4HWN's GeoNav.
- **FlashMap, adapted**: names the Messenger data and the FM station names, which
  the official one shows as free space.

### Changed

- **`Apps.zip`** holds 27 apps. New in it: the adapted AirCopy, APRS and FlashMap,
  and the official Spectrum, Sonde and PMR446 of F4HWN v8, which UV Studio leaves
  out when it cannot read its catalog on the Internet. The games and demos
  (Breakout, Minesweeper, RapidRoll, Snake, SpaceImpact, Tetris, Cube3D and
  Plasma) are no longer in it: UV Studio always has them. The ones already on the
  radio keep working.

## KLEANFW 0.5.0 — 2026-12-24

The radio runs the apps of F4HWN v8, keys and menus used during a scan no longer
leave it on a frequency the scan was passing, and AM and USB get a new sound
profile, which the CHIRP module offers too. The app files are repacked for the
new app memory; only ACARS RX and the apps in positions 49 to 64 have to be
installed again. Image 119,512 / 120,832 bytes (1,320 bytes free).

### Fixed

- **SetRxA** and **SetRxG**: confirming either menu while the radio was
  receiving on another VFO switched that signal to the main VFO's demodulator.
  With `A` in FM and `B` in AM, the AM station on `B` was heard as FM until the
  next signal or channel change. The signal on the air now keeps its own.
- **MUTE** and **SetVol**: turning MUTE on and off, or opening SetVol, during a
  reception left the audio a little lower until the next signal: about 2 dB
  with the usual calibration (DAC gain 14 instead of 15), in every mode. The
  level now stays the same.
- **ACARS RX**: the app listened with the FM demodulator settings, because the
  firmware forced FM on the frequency it opens. It now gets AM, as the app
  expects. APRS RX, APRS DIGI and KISS TNC follow the same rule: they receive in
  AM if the APRS profile is set between 108 and 137 MHz. The apps that tune
  elsewhere do not change. Not confirmed yet with a real ACARS signal.
- **Search** (F+4 and F+*): the app now always receives in FM, the only mode
  with CTCSS and DCS. Opened from an AM VFO, it used the AM demodulator. No need
  to reinstall it.
- **Dual RX** and **Full RX** stopped alternating after closing ACARS RX, APRS
  RX, APRS TX, APRS DIGI, KISS TNC, Sonde MTS01 or EPIRB 406. The radio stayed on
  one channel until a signal there, a transmission, F+2 or battery saving.
- **SetNFM**: confirming the menu keyed the transmitter for about 10 ms on the
  VFO's frequency, without checking F Lock or TXLock.
- **`*` in the menu**: pressing it while the radio was receiving on another VFO
  made the firmware act as if the main VFO were on the air. In DUAL RX RESPOND,
  the PTT then transmitted on the main VFO; it now answers on the VFO that was
  receiving. In CROSS, the tone search in RxCTCS and RxDCS now depends on the
  main VFO's mode, the one it listens to.
- **F+1** on the 470 MHz band jumps to 1 GHz, but only on the screen: reception
  stayed on the old frequency until the next change, and so did a transmission.
  Both now follow the screen. As with a typed frequency, tones, offset and
  Reverse are turned off. The jump is still not saved.
- **F+1, F+2 and F+3 during a scan**, also as held keys, and holding 9: the
  scan went on and wrote its frequency into the band, VFO or channel the key had
  just selected. The radio could then transmit there, and save it. The side-key
  actions VFO A VFO B, VFO MEM and RX MODE did the same, and an RX mode chosen
  with RX MODE or MAIN ONLY could be lost when the scan ended. All of them now
  end the scan first, as EXIT does. In a memory scan, F+1 and F+3 take the
  channel it found to the VFO, or the starting channel if it found none; F+1
  used to do nothing there. On the 470 MHz band, F+1 ends the scan too, instead
  of going on from 1 GHz.
- **F+9** and the CALLTX action transmitted the call melody during a scan, on
  the frequency the scan was passing. The radio now refuses with the double beep
  and transmits nothing, as it already did while receiving.
- **Settings changed during a VFO or A–B range scan** (power, step, Reverse,
  modulation or scrambler) saved the frequency the scan was passing as if it were
  the VFO's own. Nothing showed until the radio was turned off and on: a scan
  started on 145.000 came back on 145.275. The VFO now keeps the frequency the
  scan started from. The scan stays where it is when the setting changes, so
  COMPANDER RX no longer drops the signal it had stopped on. And changing the
  modulation or the scrambler while an A–B range passes 108 to 137 MHz no longer
  turns off the VFO's repeater offset.
- **Messenger and HEARD opened during a scan** (F+MENU or a side key) left the
  radio on whatever the scan was passing: with a memory scan started on 147.300,
  the next transmission went out on 146.525. CROSS BAND, which a scan holds off,
  stayed off too. The scan now ends properly. With a signal or a message on the
  air it ends right there, without cutting it. Otherwise it ends as MENU does, on
  the last signal it found or, if none, where it started.
- **CROSS BAND after a scan**: EXIT, or MENU and PTT when nothing had been found,
  put the mode back but left the radio listening to the VFO it had scanned. The
  other VFO, the one this mode receives on, was not heard again until you
  transmitted or changed a channel or a setting. The radio now goes back to it as
  the scan ends. After MENU or PTT on a signal it still stays on that signal, until
  you do one of these.
- **A message arriving during a scan** was often lost when MENU, PTT or the held
  `*` ended the scan or changed its list: the radio retuned, and the key's beep
  turned the receiver off for about 0.2 s. Once a message is recognised, MENU,
  PTT and, in a VFO or A–B range scan, `*` now end the scan right there without
  retuning. In a memory scan, `*` is ignored until the message and its ACK are
  over, because changing the list leaves the channel. With MsgRx ON the keys do
  not beep while a scan is held by a signal. EXIT still goes back to the start,
  and UP and DOWN still leave the channel.
- **Apps opened from F+7 during a scan** worked on the frequency the scan was
  passing: one that transmits went out on 144.675 instead of 144.400, and the
  scan went on after the app closed. The scan now ends when the app starts, by
  the same rule.
- **Leaving a fast A–B range scan** for an app or the Messenger, just as a signal
  opened the squelch: the green LED could stay on, and the radio went on as if
  the signal were there until the next one. The radio now ignores what the chip
  still has to report about the frequency it has just left.
- **Signals that end during a beep**: a beep turns the receiver off for about
  0.2 s. When a signal without the channel's tone ended during the beep of a
  key, the green LED stayed on until the next signal. In a scan with **MsgRx**
  OFF, the radio could stay on an empty channel, with the noise in the speaker,
  until a key was pressed. It now notices by itself that the signal is gone.
- **Apps list (F+7)**: a key pressed within about 0.15 s of releasing `7`, or
  0.25 s with **Beep** ON, was ignored. The list now reads the keys as soon as it
  opens.
- **Keys during a fast scan**: a short press, of 0.05 s or less, was often lost,
  and with **Beep** ON so was the second of two quick presses. The scan now waits
  for the key, and takes presses as short as out of a scan. Scanning or not, a
  press that begins and ends during the beep (about 0.2 s) is still not read.
- **Memory scan started right after a change of channel** (within about half a
  second): the radio saved a channel the scan was passing instead of the one just
  chosen, and came back on it after a power cycle. The choice is now saved before
  the scan starts.
- **Holding MENU** with a plain VFO scan stopped on a signal took the frequency
  for a channel number. It wrote to an invalid address, which could freeze the
  radio, or on a few frequencies (145.500 MHz is one) left an unrelated memory
  channel out of the scan. It now does nothing there: only a memory scan and an
  A–B range have something to leave out.
- **A–B range scan**: when EXIT, MENU or PTT ended it on a signal, the line with
  the signal's CTCSS or DCS stayed on the screen until the next key or signal. It
  now goes away with the scan.
- **Spectrum (F+5)** in MR: when it was opened from a channel that is not in FM,
  the graph could fall out of sight after `4` switched to a list of FM channels,
  leaving only the strongest signals. The sweep kept the demodulator of the
  channel it was opened from. MR now always sweeps in FM, as it already did from
  an FM channel, and each channel is still heard in its own mode. The audio also
  waits for that mode to be set, instead of opening just before. VFO and A–B
  still sweep in the VFO's mode.
- **Battery voltage**: the first reading after an app that decodes audio could
  take part of the audio level for the battery, and any reading could return an
  older conversion. The radio now drops the first of two conversions, as F4HWN
  v8 does.
- **BatCal**: the key that raises every other menu value lowered the voltage
  shown. It now raises it. The number under the voltage is labelled `CAL`; it
  divides the reading, so it goes the other way. Same change as in F4HWN v8.

### Added

- **F4HWN v8 apps**: the radio now has the official app API 5 and keeps the apps
  in the same memory pool as F4HWN v8: up to 96 apps, each taking only the 4 KiB
  pages it needs. UV Studio shows the v8.0.0 catalog, with the new Spectrum, one
  Sonde app for M10, M20, MRZ and RS41, Bad Apple, and POCSAG RX and ACARS RX
  with a history that survives EXIT and power off. Of the 51 official apps, 48
  work. AirCopy is refused with `CHECK APP/FIRMWARE`, the all-in-one APRS closes
  at once (KLEANFW has its own APRS apps), and RFLog opens empty, because the
  firmware does not keep that log.
- **Beam, PMR446 and Scan406**, which older versions refused. Beam sends the
  channel on the screen to another radio, with KLEANFW or F4HWN, on 434.5 MHz.
  Where F Lock does not allow that frequency it shows `TX DISABLE` and nothing
  goes out. PMR446 receives with any plan and transmits only with `UNLOCK ALL`.
  F4HWN's EPIRB 406 can open Sig Finder on 121.5 MHz (`8`) or 243 MHz (`9`), and
  the radio gets its VFO back afterwards.
- **Apps installed with 0.4.7 or older** keep working, with their settings. The
  first power-on finds them without erasing anything, and going back to 0.4.7
  finds them too. Only the ones in positions 49 to 64 have to be installed
  again. F4HWN v8 in another multiboot slot does not see them, and may install
  other apps over them.
- **Apps list (F+7)**: follows the order set in UV Studio, and shows the size of
  the apps larger than 4 KiB.
- **F Lock and TXLock hold for every app**: an app is expected to ask before it
  transmits, but nothing made it do so. The firmware now keeps the amplifier off
  on a blocked frequency, also when the app tunes away from the VFO first.
- **Station callsign**: the apps that transmit a callsign use the one set in
  F4HWN's CW Mem Edit, then the Messenger's `CllSgn`, then the boot message.
- `App/apps/install_app.py`, F4HWN's command-line installer.
- **SetRxA** in AM and USB: new `SOFT` profile, with the register values of the
  original UV-K1 firmware: less hiss and a duller voice than `SHARP`, which
  stays the default. The profile also appears in the RxA side-key action and in
  the CHIRP module. Going back to 0.4.7 or earlier turns `SOFT` into `SHARP`.

### Changed

- **USB** reception now uses the settings the original UV-K10 Pro firmware uses
  for SSB on the same radio chip: the AM demodulator block, with the filter at
  3 kHz in `W` and 2 kHz in `N` instead of 7 and 4 kHz. `N` with `SetRxA` =
  `SOFT` gives the same demodulator and filter settings as that firmware; the
  audio level can differ. SSTV, Sonde M10, MRZ and RS41, Spectrum3D and
  FoxHunt in F2A take the selected VFO's demodulator: open them from an FM VFO,
  as was already the case with AM.
- **SetRxA** also works in USB, which had no options, and shares its choice with
  AM. The default, `SHARP`, turns off the FM de-emphasis that used to dull the
  voice in USB.
- **SetNFM** only applies to FM. AM never followed it, but the screen showed
  `N+`; AM and USB now show `W` or `N`.
- FM transmission always starts from the FM register set, also right after
  receiving AM or USB on another VFO.
- In AM, the S-meter and the RX arrow on the main screen refresh every 2 s
  instead of twice a second. An F4HWN user heard display updates as clicks on
  AM signals.
- **ACARS RX** 0.2.2 listens on the selected VFO when it is between 129 and
  137 MHz, and on 131.550 MHz, the worldwide primary channel, otherwise. It was
  fixed at 131.725 MHz, a European channel. Reinstall the app to get this.
- **Spectrum (F+5)** in AM: with a 12.5k or 6.25k bandwidth, listening now uses
  the AM filter of the main screen (3.5 kHz, 3 kHz on a weak signal) instead of
  the FM one, which closed to 2 kHz on a weak signal.
- **UVK1**, the factory `CllSgn`, no longer counts as a callsign for the apps:
  APRS TX sent it as if it were yours. It now shows `No callsign` until you set
  one.
- **UV Studio and CHIRP** see `KLEANFW v8.0.0` over USB (it was v7.0.0), which
  selects the v8 app catalog.
- **F+4** and **F+*** always open KLEANFW's Search, also with F4HWN's RFLog or
  Beam installed, which use the same shortcut numbers. **F+0** opens F4HWN's
  Broadcast FM when KLEANFW's FM apps are not installed.

## KLEANFW 0.4.7 — 2026-12-22

Spectrum (F+5): far fewer ticks while listening in VFO, and MR lists and A–B
ranges now open and hold the audio by the same rules as VFO. Same EEPROM layout
as 0.4.6; the CHIRP module only changes its version. The apps are unchanged
(byte-identical to 0.4.6).

### Fixed

- **Spectrum (F+5)** in VFO: the received audio ticked. Since 0.4.6, any change
  of level that lasted three readings made the radio swap to the sweep filter
  and back with the audio open. RX now learns how much the station itself
  varies and checks again only on a larger change, or about every half minute.
  In the host simulation, a voice signal goes from 44–88 swaps in 30 s to 1–3
  if its level varies by up to about 1 dB, and from 92–118 to 9–22 with about
  3 dB. A moving station goes from 90–147 to 10–38. Some ticks remain, mostly
  on weak or moving stations.
- In exchange, if another signal is still inside the listening filter when the
  station ends, RX in VFO can stay open until the next check, up to about half
  a minute later. 0.4.6 closed it at once. Press `UP` or `DOWN` to go on with
  the sweep.
- **Spectrum (F+5)** in MR and A–B now follows the same rule. Until now, if
  another signal as strong as the station, or stronger, was inside the
  listening filter when the station ended, RX could stay open for as long as
  that signal lasted. It now closes at once or within about half a minute. In
  the host simulation, at the same opening level, a moving station 14–20 dB
  above the noise goes from 53–88 swaps in 30 s to 8–40, and a voice 11–14 dB
  above it from 4–11 to 2–6.
- In exchange, strong stations now tick in MR and A–B too, mostly in the first
  seconds of each transmission, while RX learns how much they vary: 40 dB above
  the noise, a voice goes from no swaps in 30 s to 2–3, and a moving station
  from 1–2 to 9–16. A weak voice (about 15 dB) that ends with another signal of
  the same level in the filter mostly closed at once, and can now be held for up
  to about half a minute. With a 25 kHz step and the trigger lowered to put the
  line 3 dB over the noise, a voice at 6 dB goes from 4–12 swaps to 25–32.
- MR and A–B change little with a 12.5k or 6.25k listening filter and a sweep
  step of 15 kHz or more. The sweep filter is the wider one there, so a check
  would tell nothing, and another signal in the filter can still hold RX with
  no time limit. MR uses the last step chosen in VFO or A–B, 25 kHz by default.
- **Spectrum (F+5)**: MR lists and A–B ranges of up to 128 positions counted a
  signal already on the air twice while calibrating. With few channels this
  left the opening level too high until the next calibration: 28 dB above the
  noise with 4 channels and 41 dB with 2, for a signal 40 dB above it. Each
  position now counts once, and short lists average at least 64 readings.
- `UP`/`DOWN` during an MR reception checks the next signal before opening it.
  If it has ended, the search goes on.
- `PTT` on the MR graph with no reception keeps the sweep filter until RX
  opens. The wider filter of a `W` channel reads more noise than the trigger
  was calibrated for, enough to open RX on it at the new level.

### Changed

- **Spectrum (F+5)** in MR and A–B now opens at the same level as in VFO:
  10 dB above the estimated noise floor, down from 22 dB. As in VFO, RX can
  open on the first pass, each reading waits for the receiver to settle, and
  the strongest candidate (or the runner-up) is checked before the audio and
  the green LED come on. MR lists over 128 channels read every phase before the
  first reception. An MR sweep takes about 1 ms less per channel. A steady weak
  carrier between 10 and 22 dB above the noise now holds RX open in these
  modes too: skip it with `SIDE1` or raise the trigger with `*`.
- An MR list or A–B range with more than one band starts from the noise of the
  noisiest one, so RX does not open on it. The trigger never starts more than
  20 dB above the mean noise, as before. With VHF and UHF together, the gain can
  be smaller than with a single band. A weak signal already on the only channel
  of a band counts as its noise and raises the level, up to that limit: lower
  it with `F`, or hold `MENU` to calibrate again once the channel is quiet.
- The closing line of MR and A–B is now closer to the noise: RX can take about
  0.2 s to close after a signal, instead of 0.1 s (host simulation).
- MR and A–B peaks reach their measured height at the arrow, as in VFO.

VFO opens at the same level as in 0.4.6. Tested on the host with ASan and UBSan
and on the radio with the Fusion build.

Image 120,716 / 120,832 bytes (+188 bytes vs 0.4.6, 116 bytes free); RAM
15,616 / 16,384 bytes (unchanged).

## KLEANFW 0.4.6 — 2026-12-21

Spectrum (F+5) fixes: more sensitive in VFO, `3`/`9` no longer move the
trigger, and the graph no longer covers the text. Same EEPROM layout as 0.4.5;
the CHIRP module only changes its version. The apps are unchanged
(byte-identical to 0.4.5).

### Fixed

- With **SetGUI TINY**, the main screen now draws a distinct diagonal in
  the `N` of `NAR` and `NAR+` so it no longer looks like an `M`. The SCR and
  FSK icons move two pixels to the right to keep the labels clear. Tested on
  the host and on the radio with the Fusion build.
- **Spectrum (F+5) in VFO** can receive on the first pass. The initial
  opening level is 10 dB above the estimated noise floor. The LCD page
  transfer now gives the receiver time to settle before sampling. At the
  end of each pass, Spectrum retunes and checks the strongest candidate
  after 1.5 ms, before enabling audio and the green LED. If it has faded,
  Spectrum checks the runner-up. MR and A–B retain their calibration and
  capture behavior.
- VFO peaks now reach their measured height at the arrow, the upper edge
  matches the last grid point and `8` can undo a `2` pan increment. Spectrum
  rechecks the VFO filter offset when the listening level shifts, so stale
  compensation is less likely to hold RX open.
- **Spectrum (F+5)** in VFO, MR and A–B: the graph now stops below the scan
  step and listening bandwidth. With the scale top at its lowest (`9`), or
  with a strong signal near a corner, it was drawn over that text. The graph
  is 27 rows high at every scale (was 32), and the dotted opening line is no
  longer cut beside the text when it is at the top. -112 bytes.
- **Spectrum (F+5)**, graph and fixed listen: `3` and `9` now change the scale
  only. When `9` took the scale top below the trigger, the trigger went down
  with it and `3` did not bring it back. RX could then open on noise, mostly
  in MR and A–B, where the trigger starts 20 dB above the noise. While the
  trigger is above the scale top, the dotted line and the meter mark are
  hidden and the value stays in the status bar. `3`, `*` or `F` bring them
  back. +12 bytes.

The Spectrum changes passed host tests with ASan and UBSan and were tested on
the radio.

Image 120,528 / 120,832 bytes (-16 bytes vs 0.4.5, 304 bytes free); RAM
15,616 / 16,384 bytes unchanged.

## KLEANFW 0.4.5 — 2026-12-21

New CALLTX melody and `ROGER` beep, and a Spectrum (F+5) tuning fix. Same
EEPROM layout as 0.4.4; the CHIRP module only changes its version. The apps are
unchanged (byte-identical to 0.4.4).

### Fixed

- **Spectrum (F+5)** anchors the VFO center frequency (`vfoCenter`, kept in
  stack-resident `SpectrumScratch_t` with 0 B static RAM) across step
  (`1`/`7`), sample-count (`4`) and long-`MENU` reset changes, so temporarily
  clamping a wide span (such as `1024x`/`2048x` at `50`/`100 kHz`) against RX
  or `350 En` limits no longer shifts the tuned center or breaks channel grid
  alignment when returning to narrower spans (e.g., `32x 100k`). Explicit
  `UP`/`DOWN` panning still updates the anchored center.
- With `350 En` off, VFO windows clamped below the `350–400 MHz` gap now align
  their upper edge to `350 MHz` minus one scan step (`25 kHz` in `8.33 kHz`
  mode) instead of `349.99999 MHz`, avoiding a 10 Hz bin offset when panning
  down from `400 MHz` and ensuring `UP` crosses the gap cleanly even at the
  minimum `10 kHz` pan step (`STILL` keeps exact `349.99999 ↔ 400.00000 MHz`).

### Changed

- **CALLTX (F+9)** has a new call melody, sent once (about 1.7 s) instead of
  repeating for at least 3 s: two groups of eight notes alternating 1568 and
  1976 Hz, with a 333 ms rest between them.
- The **`ROGER`** beep is now two rising 30 ms notes, 1047 and 1319 Hz (was
  1540 and 1310 Hz, 80 ms each). The menu preview plays the same notes.

Image 120,544 / 120,832 bytes (+24 bytes vs 0.4.4, 288 bytes free); RAM
15,616 / 16,384 bytes unchanged; `.mb_ramfunc` unchanged (920 bytes).
Every change is radio-tested; the Spectrum changes are also host-tested with
ASan and UBSan.

## KLEANFW 0.4.4 — 2026-12-19

Spectrum (F+5) closes the audio with an adaptive tolerance. Same EEPROM layout
as 0.4.3; the CHIRP module only changes its version. The apps are unchanged
(byte-identical to 0.4.3).

### Changed

- **Spectrum (F+5)** replaces the fixed 4 dB close hysteresis and relative 10 dB
  abrupt-drop cut with automatic **adaptive listen-close tolerance** referenced
  directly to the visible trigger line (`GetOpenLevel()`) across MR, VFO, A–B
  scan ranges and fixed listening (`STILL`, while preserving `SIDE1` monitor
  mode and CSS tail release):
  - Deep drops (`>= 4 dB` below the line) release after 2 consecutive samples
    (~32–64 ms nominal).
  - Mild drops (`< 4 dB` below the line) release when at least 4 of the last 5
    samples are below the line (~96–128 ms nominal), requiring the latest sample
    to be below the line so recoveries keep RX and isolated noise spikes do not
    reset the full tolerance window.
  - Lightweight single-SPI-read RSSI polling (`REG_67` every 32 ticks, 0 `REG_63`
    glitch reads and 0 `REG_43` swaps during steady audio; CSS tail and status
    refreshes remain on the 320-tick cadence) reduces BK4829 SPI traffic during
    audio compared to 0.4.3 while compensating scan-vs-listen `REG_43` offsets
    in both directions (confirm-before-close for narrower N/N+ filters and
    transition-only risk-band resync for wider filters).
  - Pending `CxCSS_TAIL` interrupt latches (`REG_02`/`REG_3F`) are cleared on RX
    open/close so a residual tail cannot drop the next reception.

Image 120,520 / 120,832 bytes (+412 bytes vs 0.4.3, 312 bytes free); RAM
15,616 / 16,384 bytes unchanged; `.mb_ramfunc` unchanged (920 bytes).
Host-tested with ASan and UBSan; radio-tested.

## KLEANFW 0.4.3 — 2026-12-18

Spectrum (F+5) gets a reworked sweep, tuning and handoff. Same EEPROM layout as
0.4.2; the CHIRP module only changes its version. Spectrum scan filter values,
apps and Spectrum 3D are unchanged (apps byte-identical to 0.4.2). Image
120,108 / 120,832 bytes (-64 bytes vs 0.4.2, 724 bytes free); RAM 15,616 /
16,384 bytes at link time. Host-tested with ASan and UBSan; radio-tested.

### Fixed

- **Spectrum (F+5)** stops a running scan at its starting channel or frequency
  and retains the A–B limits. Both PTT releases are checked at the physical
  switch. The selected A/B/C/D VFO receives the exact peak or fine-tuned
  frequency on return. Later VFO loads keep normal rounding. MR transfers
  retain the saved channel settings.
- Large ranges temporarily use the smallest step that fits 65,535 positions.
  The display reports the effective step and sample count. Interlaced sweeps
  finish at the limit and three 8.33 kHz intervals span exactly 25 kHz.
  Tuning respects RX limits and `350 En`.
- The audio trigger uses current measurements with per-band dBm correction.
  Calibration keeps at least 10 dB of scale. Fixed listening preserves the
  sweep history and changing modulation keeps the tuned RF path. BYP/RAW
  builds use 1 kHz fine tuning for those modes.
- The marker follows grouped samples and preserves ruler delimiters. Peak
  hold decays independently per column. SIDE1 leaves shared neighbours
  visible, changing geometry clears old samples, and panning with UP/DOWN
  replaces old samples directly without blanking the graph. VFO to MR starts
  on ALL. Holding EXIT to wake the display or close the gain menu acts once.
- The VFO window center is kept across all step (`1`/`7`) and sample-count
  (`4`) changes, so 8.33 kHz and 25 kHz airband grids no longer drift
  off-channel when switching steps. Added when 0.4.3 was re-published on
  2026-12-18, like the next two items.
- In `8.33 kHz` mode, VFO panning (`UP`/`DOWN`) and pan-step adjustments
  (`2`/`8`) use exact 25 kHz (3-interval) multiples so long panning keeps
  zero accumulated frequency drift.
- No 32-bit overflow in the frequency ruler (`DrawTicks`) on scan ranges wider
  than 33.82 MHz with fewer than 512 samples.

## KLEANFW 0.4.2 — 2026-12-18

Wide is the default bandwidth on every band (F4HWN standard), and the fast
channel scan shows the scanned channel's own scrambler. Same EEPROM layout as
0.4.1; the CHIRP module only changes its version. Apps byte-identical to 0.4.1.
Image 120,172 / 120,832 bytes (660 bytes free); RAM 15,616 / 16,384 bytes at
link time. Radio-tested.

### Changed

- **Wide is the default bandwidth (F4HWN standard).** Fresh channels and VFOs,
  unwritten records, Reset ALL and Search Frequency saves now start in Wide
  (25 kHz) across all bands, with no per-band GMRS/FRS exception. Search Tone
  saves keep the scanned channel's W/N. Stored channels and VFOs keep their W/N;
  nothing is rewritten. A band VFO or channel whose flags were never saved shows
  W instead of N after the update (CHIRP still reads that unwritten bit as NFM).
  Flash optimizations save 428 bytes against 0.4.1. Radio-tested.

### Fixed

- Fast channel scan shows the scanned channel's own scrambler (a HOP channel
  shows `W`) instead of the one from the RX VFO. Radio-tested.

## KLEANFW 0.4.1 — 2026-12-16

F Lock now always applies, and TXLock ON blocks TX on its channel even inside
the plan. TXLock defaults to OFF, and the first boot clears the old ON bits
(no sector erase). Same EEPROM layout as 0.4.0; the CHIRP module only changes
the TXLock help text and its version. Apps byte-identical to 0.4.0. Image
120,600 / 120,832 bytes (232 bytes free); RAM 15,616 / 16,384 bytes at link
time. Radio-tested.

### Changed

- **F Lock always applies, and TXLock ON blocks TX.** TX is refused when the
  frequency is outside the F Lock plan **or** the channel has TXLock ON. This
  covers voice PTT, Messenger, Range Check and app beacons. Before, TXLock ON
  (the default) meant "follow F Lock" and TXLock OFF let voice TX bypass the
  plan. TXLock now defaults to OFF. When the TX frequency is outside the plan,
  the TXLock menu shows `Outside F Lock Plan` (before: `Inside F Lock Plan`
  when it was inside).
- On the first boot after updating from KLEANFW 0.4.0 or older, or from
  another firmware, TXLock is turned OFF in every channel and VFO. Under the
  old rule, ON was the default. Only bits are cleared, so no sector is
  erased. Uploading a CHIRP image saved under 0.4.0 also restores the old
  version stamp, and the next boot clears those bits again.
- F Lock DISABLE ALL no longer rewrites every channel to TXLock ON. It already
  blocks all TX, and under the new rule the rewrite would have blocked every
  channel for good.
- A channel received through Beam, or written by an app, from an older
  firmware or app can still arrive with TXLock ON and be blocked; set it to
  OFF in the menu.
- CHIRP module: the TXLock help text describes the new rule. Same layout.
- Downgrade: firmware 0.4.0 or older (and F4HWN) reads TXLock OFF as "voice
  TX ignores F Lock". After the migration every channel is OFF, so flashing
  0.4.0 back, uploading a new CHIRP image to an old firmware or Beaming a
  channel to an old radio lets voice TX bypass the plan there.

### Fixed

- In both Full Watch modes, pressing PTT twice in Spectrum now applies the
  peak channel or frequency to the selected position (C or D) in RAM. A, B,
  PriCh1 and PriCh2 keep their original settings. -36 B. Radio-tested. Added
  when 0.4.1 was re-published on 2026-12-17.

## KLEANFW 0.4.0 — 2026-12-16

New first-install defaults: the F Lock plan STOCK (TX only on the stock UV-K5
bands), MAIN TX FULL RX, ScPri ON and PriCh1 on CH-1024 at 146.520 MHz. Radios
updated from KLEANFW keep their settings. BRASIL is renamed GMRS/FRS, the
version stamp now reads `KLEANFW vX.Y.Z`, COMPAND RX works on Full Watch
priority channels, the Compnd menu shows the compander in use, and the stock
firmware in a multiboot slot no longer refuses TX with VOL HIGH. Same EEPROM
layout as 0.3.3, but the CHIRP module is new (six RX modes, four F Lock plans)
and must match. Apps byte-identical to 0.3.3. Image 120,620 / 120,832 bytes
(212 bytes free); RAM 15,616 / 16,384 bytes at link time. All firmware
changes are radio-tested.

### Added

- F Lock plan **STOCK**: TX only on the stock UV-K5 bands, 144–148, 220–225
  and 430–440 MHz (upper edge excluded). These are the TX ranges listed for
  FCC ID XBPUV-K5 in Anatel's imported-radio list. It is the default on a
  first install (coming from the stock or any other firmware) and after
  Reset ALL. It is stored as code 11, and any unknown stored value loads as
  STOCK. The menu order is now STOCK, GMRS/FRS, DISABLE ALL, UNLOCK ALL.
  Firmware 0.3.3 or older and the older CHIRP modules read code 11 as BRASIL,
  so a downgrade or an upload with an old module turns STOCK into GMRS/FRS.

### Changed

- New defaults on a first install (coming from the stock or any other
  firmware) and after Reset ALL: RxMode **MAIN TX FULL RX**, ScPri **ON**,
  and PriCh1 on **CH-1024**, created with 146.520 MHz (FM, Wide, power HIGH,
  step 5 kHz, no name). If CH-1024 is already in use it is kept and PriCh1
  is left as it was. Radios updated from KLEANFW keep their settings. No
  flash erase on Reset ALL; at most one, once, on a first install over a
  deleted CH-1024.
- CHIRP module: RX Mode lists the six modes, including FULL RX RESPOND and
  MAIN TX FULL RX. Before, a settings upload turned a Full Watch mode into
  MAIN TX DUAL RX.
- F Lock **BRASIL** is now named **GMRS/FRS**. The allowed frequencies are
  unchanged: Anatel's general-use channels, 462.5625–462.7125 and
  467.5625–467.7125 MHz. Radios updated from KLEANFW keep their plan: BRASIL (stored code 0) loads as GMRS/FRS, and DISABLE ALL
  and UNLOCK ALL are kept.
- The version stamp at `0xA160` now stores `KLEANFW vX.Y.Z` instead of the
  bare `vX.Y.Z`, so later updates can tell KLEANFW from other firmware. The
  first boot of this version still recognises the `v0.x` stamp of older
  KLEANFW releases.
- CHIRP module: F Lock lists the four plans.
- Simplified EEPROM loading, F Lock checks, COMPAND RX and Spectrum startup.
  The Fusion image shrank by 212 bytes to 120,600 bytes, leaving 232 bytes
  free. The EEPROM layout and static RAM usage are unchanged. Radio-tested.

### Fixed

- COMPAND RX now toggles temporary RX expansion on FM priority channels C/D selected with F+2 in Full Watch.
- The Compnd menu now shows the compander in use: with the COMPAND RX
  shortcut on, its RX part is shown flipped (for example OFF shows as RX).
  Before, it showed only the stored value. Confirming the menu still saves
  the value shown and ends the shortcut. +20 bytes (120,620 bytes, 212
  free). Radio-tested.
- `tools/stockpatch`: the stock in a slot refused TX with `VOL HIGH` on a
  charged battery after BatCal was corrected in KLEANFW (reported with BatCal
  2232 at 8.07 V). The stock compares the raw battery ADC with the six shared
  calibration words at `0x10140`. Above `cal[5]` it shows VOL HIGH, and below
  `cal[0]` it shows BAT LOW, and either one refuses TX. KLEANFW's BatCal moves
  only `cal[3]` and always stores `cal[5] = 2300`, so the stock's limit fell to
  `2300 × 7.6 / cal[3]` V (7.83 V here). The bl that loads the calibration now
  goes through the stub, which rebuilds `cal[0,1,2,4,5]` from `cal[3]` in RAM
  only (5.20 / 6.89 / 7.24 / 7.71 / 8.90 V, the last one KLEANFW's own limit).
  The SPI flash and KLEANFW are unchanged, no BatCal has to be redone, and an
  out-of-range `cal[3]` keeps the stock's own handling. One more 4-byte site
  in the stock; image 82,168 B. Radio-tested on the K1: BatCal 2232, 8.05 V
  on the multimeter, the stock shows 8.09 V and transmits.

## KLEANFW 0.3.3 — 2026-12-12

Spectrum switches between VFO and memory channels with short MENU, Full Watch
keeps the C/D selection, tuning and receive indicators in sync, and an app
opened by another app no longer takes the held key as a press. Same EEPROM
layout as 0.3.2 (the CHIRP module only gets the new version); apps
byte-identical to 0.3.2. Image 120,632 / 120,832 bytes (200 bytes free); RAM
15,616 / 16,384 bytes at link time. All changes are radio-tested.

### Added

- Spectrum: short MENU on the graph switches between the VFO window and the
  memory channels without leaving. MR to VFO centers the window on the
  frequency shown, with its modulation and bandwidth; VFO to MR sweeps the
  last list used in the session (`ALL` when opened in VFO). Inactive with a
  scan range or without stored channels. EXIT still returns to where Spectrum
  was opened; the second PTT now lands in the mode in use. Nothing is written
  to flash by the switch. +220 B. Radio-tested.

### Fixed

- Apps that open another app: the second one now starts only after every key
  and PTT are released, as in F4HWN. Before, the key still held reached it as
  a press: with the official CW Keyer, key **7** opens CW Mem, which could
  then transmit its message 7, and a held EXIT on the way back could also
  close the keyer (found in the code). The fix is in the firmware, so installed apps do not change. +4 B;
  RAM unchanged. Radio-tested.
- Full Watch follows the displayed C/D selection for MONITOR, channel
  navigation, keypad entry and memory menus. C/D tuning stays in RAM and
  leaves A/B and the configured priority channels intact.
- EXIT retunes to the remaining frequency digits. Clearing the last digit
  restores the previous VFO. Step changes update tuning and the display
  together. The TX lock icon and menu check the selected TX frequency.
- An active receiver takes precedence over scan limits. The scan graph
  leaves the selection arrow clear, RX updates follow the displayed
  receiver, and the S-meter leaves the detected tone label intact.
- SetTmr refreshes on state changes and timer ticks. The manual now
  describes elapsed RX time and remaining TX time.

The Full Watch, tuning, RX indicator and SetTmr fixes were tested on the host
and on the radio with the Fusion build.

## KLEANFW 0.3.2 — 2026-12-06

Main screen and defaults: the active VFO box is a dark block (solid border,
inverse video inside), the S-meter bars and values no longer touch it in MAIN
ONLY, and a radio with erased settings starts with new defaults. Same EEPROM
layout as 0.3.1 (the CHIRP module only gets the new version); apps
byte-identical to 0.3.1. Image 120,544 / 120,832 bytes (288 bytes free); RAM
15,616 / 16,384 bytes at link time. All changes are radio-tested.

### Changed

- Main screen: the box around the receiving or transmitting VFO's name or
  frequency is a solid line again (no longer dotted) and its inside is now in
  inverse video (light text on a dark background), so the border and the fill
  read as one dark block with rounded corners. The step around the 2 small
  digits below 1 GHz stays, and the scan-list tag keeps its own look. Drawn as
  one XOR fill (-64 B). Radio-tested.

- Main screen, SetMet CLASSIC: the S-meter (RX) and microphone (TX) bars
  are at most 6 px high instead of 7, leaving the top pixel row free as TINY
  does, so in MAIN ONLY they no longer touch the active VFO box right above
  them (ChDisp NAME + FREQ). With SetGUI TINY in MAIN ONLY, the `S9`/`+20`
  label next to the bar is also 1 px lower for the same reason (with SetGUI
  CLASSIC it stays, since the tone and step sit right below it). +48 B.
  Radio-tested.

- New defaults: ChDisp NAME + FREQ, SetMet TINY, F2Shrt COMPAND RX, F2Long
  WIDE NARROW, M Long MODE and SetScn FAST (F1Shrt MONITOR and ScPri ON were
  already the defaults). They apply to a radio whose settings are erased (new
  radio, or after RESET ALL); flashing a new firmware keeps the user's
  settings. Only the fallbacks used when reading the settings changed: no new
  flash writes, 0 B. Radio-tested.

### Fixed

- Main screen, MAIN ONLY: the S-meter values next to the bar (`-72` and
  `+22`/`S9` with SetGUI CLASSIC) no longer touch the active VFO box right
  above them (ChDisp NAME + FREQ): they are 1 px lower with both SetGUI
  options. The bottom line (tone, step, scan-range tone and the `VFO A/B`
  tag) is also 1 px lower, down to the bottom of the screen, so the values
  have a free pixel row above and below. +40 B. Radio-tested.

- Main screen: the step on the right of the active VFO box (big frequency
  below 1 GHz, in VFO, MR FREQ and MAIN ONLY NAME + FREQ), where the box goes
  down around the 2 small digits, now has rounded corners like the rest of
  the box, and the stray pixel in its top right corner (where a square box
  without the step would end) is gone. In MR FREQ that pixel also changed the
  scan-list tag there. +24 B. Radio-tested.

## KLEANFW 0.3.1 — 2026-11-29

Main screen and UV Studio: the active VFO box is dotted, and UV Studio can
move apps between slots again. Same EEPROM layout as 0.3.0 (the CHIRP module
only gets the new version); apps byte-identical to 0.3.0. Image 120,496 /
120,832 bytes (336 bytes free); RAM 15,616 / 16,384 bytes at link time. All
changes are radio-tested.

### Changed

- Main screen: the box around the receiving or transmitting VFO's name or
  frequency is now dotted (1 px on, 1 px off) instead of a solid line. It
  draws half the pixels, so it stands out less than the digits and no longer
  merges with the 1 px font strokes. The shape (rounded corners, the step
  around the 2 small digits below 1 GHz) does not change. Image 120,496 /
  120,832 bytes (+20 B); RAM unchanged. Radio-tested.

### Fixed

- UV Studio: moving an app to another slot failed with "Full external-flash
  access is unavailable for the connected firmware edition". Ported the
  F4HWN app slot read (UART 0x0760, reply 0x0761, bounded to one 8 KiB slot,
  timestamp-authenticated), which UV Studio uses to read the source slot;
  without it UV Studio falls back to the raw flash dump that only the
  Service edition has. Read-only, no extra erases. Image 120,476 / 120,832
  bytes (+152 B). Radio-tested.

## KLEANFW 0.3.0 — 2026-11-29

Apps and main screen: 64 app slots as in F4HWN v7, UV Studio host identity
`KLEANFW v7.0.0` (64-slot layout and F4HWN v7 catalog), the app slot erase
flag, and the GOGU app extension at major 2. The 9 apps that use the
extension (FM VFO, FM Memory, Search, APRS RX/TX/Digi, ACARS RX, EPIRB 406,
Sonde MTS01) must be reinstalled from this release; the other 19 apps are
byte-identical to 0.2.5. The RX blink uses the hollow arrow. The EEPROM
layout is the same as 0.2.5 (the CHIRP module only gets the new version).
Image 120,324 / 120,832 bytes (508 bytes free); RAM 15,616 / 16,384 bytes at
link time. All changes are radio-tested.

### Changed

- Main screen: the RX blink now uses the hollow arrow, so it is no longer
  mistaken for the selected-VFO marker. On the selected VFO it alternates
  filled/hollow arrow (the marker never disappears); on the other VFO it
  alternates hollow arrow/nothing. The hollow arrow is now a closed
  triangle (before it was a `>` without the left side); the TX marker of the
  non-selected VFO uses the same drawing. Radio-tested. +16 B.
- Apps: 64 slots (was 48), as in F4HWN v7. The 16 new slots take
  0x162000–0x182000 from the free expansion reserve.
- UV Studio host identity: `KLEANFW v7.0.0` (was `v7 GGFW v6.3.0`). UV Studio
  now picks the 64-slot layout and the F4HWN v7 (API 4) app catalog. The
  radio, SystemInfo and multiboot show `KLEANFW v0.3.0`, and the CHIRP
  module only gets the new version.
- App slot erase (UART 0x0732) honors the `Data[1]` flag as F4HWN does: 0
  keeps the app's config across an update, 1 erases the exact slot for a
  reorder. Any other value is refused.
- GOGU app extension, major 2: removed the services the official F4HWN API
  already covers. `chain_app` is replaced by the official `handoff` (FM VFO ↔
  FM Memory), `radio_tune_power` by `radio_tune` plus the official `tx_power`
  (APRS TX, same PA setting), and the unused `voice_tx` is gone, together with
  the dead APRS chain targets in the loader. The apps that use the extension
  are gated by a new capability bit: FM VFO, FM Memory, Search, APRS RX/TX/Digi,
  ACARS RX, EPIRB 406 and Sonde MTS01 must be reinstalled from this build.
  Older builds of them open with `CHECK APP/FIRMWARE` instead of crashing, and
  the new builds are refused by older firmware. Their versions go up one
  step (`-klean` kept) so the new builds can be told apart: FM VFO/Memory
  3.6.3, Search 1.5.1, APRS RX 1.1.1, APRS TX 1.9.1 (now API level 4),
  APRS Digi 0.2.1, ACARS RX 0.2.1, EPIRB 406 3.6.1 and Sonde MTS01 1.2.1.
  Firmware -224 B; FM VFO
  4088 → 4076 B, FM Memory 3824 → 3832 B, APRS TX 3464 → 3476 B.
  Radio-tested (64 slots, identity, erase flag and the 9 rebuilt apps).

## KLEANFW 0.2.5 — 2026-11-29

Firmware only: the VFO marker arrow sits next to the channel name or frequency
and both channel names are bold in NAME+FREQ, the active VFO box also shows in
MAIN ONLY and fits the frequency more tightly, frequencies like 125.300 can now
be typed from 1 GHz and above, and the Spectrum key 5 entry recalibrates
the graph. The EEPROM layout and the apps are the same as 0.2.4 (the CHIRP
module only gets the new version). Image 120,532 / 120,832 bytes (300 bytes
free); RAM 15,616 / 16,384 bytes at link time. All changes are radio-tested.
Each item gives its own size change.

### Changed

- Main screen: the VFO marker arrow now sits right before the channel name
  (NAME, NAME+FREQ), the `CH-xxxx` number (CHANNEL NUMBER) or the frequency
  (FREQ and VFO), so the selected VFO is easier to spot. The TX lock icon and
  the RX/TX/CALLTX label moved to the left edge to make room (they never show
  at the same time); `>>` stays where it was. In NAME+FREQ with two VFOs on
  screen (RxMode other than MAIN ONLY) both channel names are now bold, not
  only the active one. Radio-tested. +80 B.
- Main screen: the hollow box around the receiving/transmitting VFO now also
  shows in RxMode MAIN ONLY (so in every RxMode). Same box as with two VFOs;
  in NAME+FREQ it surrounds the big frequency below the name and steps down
  over the 2 small digits, as in FREQ. Radio-tested. +8 B.

### Fixed

- VFO frequency entry (main screen and Spectrum key `5`) at 1 GHz and above:
  125.300 can now be typed as `0125300`. The 6/7-digit width followed the
  live frequency, so the leading `0` dropped the radio below 1 GHz and the
  editor switched to `0__.___`. The width now comes from the frequency before
  the entry and stays while typing; in the 1 GHz format the 1st digit picks
  `0` = below 1 GHz (4 MHz digits), `1` = 1xxx MHz, `2`-`9` = 6 digits
  (`462300` = 462.300, the top is 1300 MHz). Below 1 GHz nothing changes.
  Radio-tested. +48 B.
- Main screen: at 1 GHz and above (frequency all in the big font, no small
  digits) the active VFO box now ends right after the last digit, as tight as
  its left side, instead of running to the screen edge with 16 empty pixels.
  In MR FREQ it now also ends before the scan-list tag, without the step.
  Radio-tested. +12 B.
- Main screen: in VFO below 1 GHz (two VFOs and MAIN ONLY) the active VFO box
  now steps down over the 2 small frequency digits, as it already did on a
  channel in FREQ, instead of leaving the empty half row above them.
  Radio-tested. −24 B.
- VFO Spectrum: key `5` (typed frequency) now recalibrates the graph scale and
  the trigger level from the first sweep at the new frequency, as on entry
  (F+5) and on an MR list change (key `4`). Before, the new frequency kept the
  previous scale and trigger, so a jump to another band could draw the trace
  on the bottom axis or above the top, and the trigger could sit under the
  noise (RX opening all the time) or over the signal (never opening).
  Radio-tested. +8 B.

## KLEANFW 0.2.4 — 2026-11-28

Firmware only: the main screen boxes the active VFO, the Spectrum key 5
frequency editor works like the main VFO screen, is typed in place in the
frequency field and lands at the graph center, held keys no longer act twice
in the Spectrum, the main screen shows the modulation while transmitting, the
Full Watch arrows no longer scroll, ScPri hops stay hidden while scanning and
BusyCL in MAIN TX DUAL/FULL RX only reacts to a signal on the TX channel.
The EEPROM layout and the apps are the same as 0.2.3 (the CHIRP module only
gets the new version). Image 120,400 / 120,832 bytes (432 bytes free); RAM
15,616 / 16,384 bytes at link time. The active VFO box, the in-place key 5
field, the fixed Full Watch arrows and the BusyCL fix are radio-tested; the
other changes (including the symmetric NAME+FREQ box margin) are not
radio-tested yet. Each item gives its own size change. Re-published on the
same day, first with the active VFO box and the in-place key 5 field, then
with the BusyCL fix, then with the symmetric NAME+FREQ box margin.

### Added

- Main screen with two VFOs (every RxMode except MAIN ONLY): the VFO that is
  receiving (squelch open, MONITOR included) or transmitting gets a 1 px
  hollow box (rounded corners) around its name, so the active one is easy to
  spot. Without a name on screen (VFO in frequency, ChDisp FREQ or CHANNEL
  NUMBER) the box goes around the frequency (small digits included) or
  `CH-xxxx`; on a channel in FREQ it steps down around the scan-list tag. With
  NAME+FREQ it goes around the frequency row under the name (the small name
  has no free pixel row above it), one character wider at 1 GHz and up. An
  inverted band and a 1 px underline were tried first and dropped after the
  radio test. +284 B; RAM unchanged. Radio-tested (the 1 GHz width in
  NAME+FREQ was fixed after the test).

### Changed

- Spectrum key 5 (VFO, graph and listening screen): the frequency is typed
  in the frequency field at the top center of the same screen (`---.---`,
  `----.---` from 1 GHz up) instead of a separate screen with big digits.
  The graph (or the S-meter) stays behind it, frozen while typing. The keys
  and rules of the editor are unchanged. +32 B; RAM unchanged.
  Radio-tested.
- Main screen TX: the transmitting VFO shows its modulation (FM/AM/USB) on
  the attribute line, as in RX, instead of the small TX power bars (with
  SetGUI CLASSIC at LOW1 a single bar looked like a "."). The TX power is
  still shown as text (`L1`..`H` / `LOW1`..`HIGH`), and the USER power
  arrow is no longer hidden in TINY while transmitting. -36 B; RAM
  unchanged. Not radio-tested.
- Triple/Quad Watch: the `>>>>` arrows on the center line no longer scroll.
  They are drawn fixed, which removes the partial LCD redraw (and K5Viewer
  update) on every Full Watch step, for less CPU and SPI work and lower
  power use. -272 B; RAM unchanged. Radio-tested.
- Spectrum (F+5) in VFO: a frequency typed with key 5 now lands at the center
  of the graph with every scan step. From 2.5 kHz up it used to land at the
  left edge. Near the band limits the window still stops at the band edge.
  Entering Spectrum from the VFO uses the same helper (same behavior). -4 B;
  RAM unchanged. Not radio-tested.
- Spectrum key 5: the frequency editor now works like the main VFO screen.
  Digits fill `---.---` (MHz.kHz, fixed point, one more MHz digit when the
  window is above 1 GHz; `*` no longer types a point). The last digit applies
  the frequency, MENU applies it earlier with the missing digits as zeros,
  EXIT deletes one digit and cancels when empty, and a frequency outside the
  band goes to the band limit (MENU used to ignore it). Resolution is now
  1 kHz, as on the VFO screen. Uses the main screen input box (`gInputBox`).
  The listening screen's key 5 uses the same editor. -100 B; RAM -32 B. Not radio-tested.
- Spectrum key 5 editor: keys no longer repeat when held, as on the main VFO
  screen (a held digit typed it again, a held EXIT deleted every digit and
  then closed the editor). +8 B; RAM unchanged. Not radio-tested.
- Spectrum key 5 editor: `----.---` (one more MHz digit) now follows the
  frequency shown at the top center of the screen (the listened one on the
  listening screen) instead of the sweep window start. Around 1 GHz, from a
  2.5 kHz step up, the window could start below 1 GHz while the shown
  frequency was above it, or the other way round. +8 B; RAM unchanged. Not
  radio-tested.
- Scan with the scan priority on (`ScPri`, `+`): the screen no longer
  flashes PriCh1/PriCh2 between the list channels. The scanner still checks
  them as before, but the main screen keeps the list channel, the RSSI
  sparkline gets only list-channel samples and the RSSI bar stays quiet
  while it only checks them. A priority channel shows up when the radio
  receives a signal or a Messenger packet on it (a bare carrier with
  another CTCSS/DCS stays hidden). The `+` in the status bar stays.
  The scan state (`gScanStateDir`, `gScanKeepResult`, `gScanPauseMode` and
  the new priority-hop flag) is now one struct, so a function that touches
  several of them loads a single base address (-88 B), which pays for the
  change. +8 B; RAM unchanged. Not radio-tested.

### Fixed

- Main screen with two VFOs, ChDisp NAME+FREQ: the active VFO box around the
  frequency row touched the last digit on the right. It now leaves 2 px free
  on both sides of the frequency (below and above 1 GHz). 0 B; RAM
  unchanged. Not radio-tested.
- BusyCL in MAIN TX DUAL RX and MAIN TX FULL RX: a signal on the other VFO
  no longer blocks the PTT when only the TX channel has BusyCL ON. The PTT is
  now blocked only while the VFO that is receiving listens on the TX
  channel's RX frequency (the TX channel itself, or another one on the same
  frequency). A signal on a non-TX channel with BusyCL ON still does not
  block the TX channel. MAIN ONLY, CROSS BAND and the RESPOND modes keep
  their behavior. Same rule in `RADIO_PrepareTX()` (VOX and builds without
  Messenger). +40 B; RAM unchanged. Radio-tested.
- Spectrum key 5: the frequency editor opens empty (`---.---`) again. It
  showed the digits of the previous entry (or of a frequency typed on the
  main screen) until the first new digit was pressed. +8 B; RAM unchanged.
  Not radio-tested.
- Spectrum: a key that changes the screen now acts once even when held. The
  repeat of the held key used to act again on the new screen: EXIT held in
  the listening screen (or to cancel the key 5 editor) also closed the
  Spectrum, MENU held to apply a typed frequency reset the Spectrum to its
  defaults, the last digit held acted as a Spectrum key (5 reopened the
  editor) and 5 held typed a 5 in the editor. The key works again once
  released. Repeats on the same screen (UP/DOWN) are unchanged. +12 B; RAM
  unchanged. Not radio-tested.

## KLEANFW 0.2.3 — 2026-11-26

Adds the COMPANDER RX side-key action and three sonde apps, opens QR Map with
key 7 in every app that sends positions, fixes the FM VFO/Memory apps and
updates KISS TNC to 1.1. The EEPROM layout is the same as 0.2.2 (the CHIRP
module only gains the new key action). Image 120,408 / 120,832 bytes (424 bytes
free); RAM 15,648 / 16,384 bytes at link time. COMPANDER RX and the FM changes
are radio-tested; the app imports and the other app changes are host-tested
where tests exist, not radio-tested.

### Added

- Side-key/picker action **COMPANDER RX** (ID 29): turns the RX compander
  (expander) of the current channel/VFO on or off in RAM only. The channel's
  `Compnd` setting is never written (no flash erase): another channel or VFO
  band, the `Compnd` menu or power-off bring the stored value back. TX is
  unchanged. FM only; on AM/USB, or with a Full Watch priority channel
  selected for TX, it refuses with the double beep. No screen icon. Added to
  the CHIRP key-action list. The unused REGA IDs move to 30/31. Image
  120,408 / 120,832 bytes (+200 B, 424 bytes free); RAM 15,648 bytes (+8 B).
  Radio-tested.
- Apps **Sonde M10**, **Sonde MRZ** and **Sonde RS41** imported from F4HWN
  73fc66c7. KLEANFW has no GeoNav, so key 7 shows the decoded position as a
  QR code with QR Map instead (MENU no longer opens GeoNav). M10 4,064, MRZ
  4,064, RS41 3,996 of 4,096 bytes. Sonde M20 is left out: with GCC 15.2
  even F4HWN's M20 overflows the 4 KiB overlay. Host-tested decoders, not
  radio-tested.

### Changed

- APRS RX and EPIRB 406: key 7 opens QR Map at once, with no MENU
  confirmation, as in the sonde apps. Leaving still clears the received
  frames. Host-tested, not radio-tested.
- KISS TNC 1.1 (F4HWN): passes 17-byte AX.25 U/S frames (no PID), so
  connected mode works. Host-tested, not radio-tested.
- FM VFO 3.6.2: MENU opens on **SAVE**, so MENU, MENU opens Ch Save and a
  third MENU stores (it took MENU, DOWN, MENU, MENU); LIVE RSSI is one
  UP/DOWN away. Ch Save offers the memory that already
  holds this frequency, else the first empty one, else CH-01, and shows what
  an occupied memory holds (`05 - NAME` or `05 - 101.5`). The header reads
  `VFO CH05` when the tuned frequency is stored. F+3 stays in the VFO when
  the band has no memory instead of loading FM Memory, which jumped straight
  back. Radio-tested.

### Fixed

- FM VFO / FM Memory 3.6.2:
  - Auto scan stopped at 108.0 MHz in every band: on 76-90 and 64-76 it
    wrapped and filled the 48 memories with repeated stations (or never
    ended with no station). It now stops at the band's top.
  - Ch Save no longer writes the name `CH-nn`: storing the same frequency
    again keeps the memory's name, and a new station gets a blank name
    (still shown as CH-nn), which never erases the names flash sector.
  - F+\* (or a long \*) during a scan stops it, instead of asking "saved
    channels will be erased" and then only stopping the scan.
  - The RSSI meter shows no bars while it has no reading (after a tune and
    during a scan) instead of full bars.
  - The open menu is modal: digits, \*, F and long presses no longer act
    behind it (in FM Memory, digits behind CH-DEL changed the channel to be
    deleted). Long 1, 3 and \* do nothing behind Ch Save, LIVE RSSI, the
    auto-scan question or the name editor; long 0 still quits.
  - A half-typed frequency/channel is dropped by any other key, F+key or
    long press, so a scan no longer shows `88-.-` and EXIT stops the scan at
    once.
  - The key-release wait after a mode switch is 100 ms as documented
    (it was ~20 ms).
  - A memory at the very top of the band (108.0, 90.0, 76.0) is no longer
    hidden.
  - FM VFO 4,088 / 4,096 bytes (was 4,096), FM Memory 3,824 / 4,096 bytes
    (was 3,856). Radio-tested.
- Firmware: at power-on, a saved FM Memory channel at the very top of the band
  (108.0, 90.0, 76.0) is kept, like the FM Memory app now does. Before, the
  boot moved to the next memory, or left memory mode if it was the only one.
  Same image size (120,408 bytes, one instruction changes). The unused built-in
  FM scan now also stops at the band's top (not compiled). Radio-tested.
- APRS RX saves the view (*) and the speaker (1) again: the v0.2.2 app
  update had dropped the save, so both reset at every launch. Not
  radio-tested.
- APRS Edit: key 1 in the comment editor now also gives `-` (`. , ? ! -`).
  Host-tested, not radio-tested. The firmware image is unchanged.

## KLEANFW 0.2.2 — 2026-11-22

Adds QR Map, updates the apps to the latest F4HWN source, keeps one call tone
and stops VOX from transmitting inside the menu. This release replaces the
v0.2.2 withdrawn on 2026-11-21 and does not contain its TX power changes. The
EEPROM layout is the same as 0.2.1. Image 120,208 / 120,832 bytes (624 bytes
free); RAM 15,640 / 16,384 bytes at link time. The VOX fix is radio-tested; the
app update and QR Map are host-tested where tests exist, not radio-tested.

### Added

- QR Map app, imported from F4HWN's firmware and adapted: it shows a received
  position as a QR code that a phone opens on a map (Google, Apple, geo:, OSM
  or plain text).
- APRS RX opens it for the frame on screen: key 7, then MENU to confirm. Works
  with Mic-E and uncompressed positions. Opening the code ends APRS RX, so its
  received frames are lost and nothing is received until EXIT brings it back.
  Host-tested, not radio-tested. The firmware image is unchanged.

### Changed

- CALLTX keeps TONE1 as its only call melody: the `CllTon` menu, its preview
  and the CHIRP setting are gone. `CllVol` and the stored byte stay, so the
  EEPROM layout does not change.
- Updated the 22 apps shared with F4HWN to its latest source (main 11035b83,
  after v7.0.0), keeping the KLEANFW/GOGUFW changes: the shared APRS profile
  with frequency and power, private tuning, FM VFO/Memory. Host-tested where
  the app has tests, not radio-tested.
- Apps whose code differs from the official F4HWN build carry a `-klean`
  version suffix in their metadata, replacing the former `-gogu`. The radio's
  app list shows only the first four characters of a version.
- The default APRS comment (`Comm.` in APRS Edit) is now empty. It applies to a
  fresh APRS TX install; a comment already saved on the radio is kept.
- Beacon now opens in READY and only transmits after MENU. It also gains its
  own TX power and an A1A mode.
- Left out because this firmware cannot support them: EPIRB 406 homing keys 8
  and 9 (no `vfo_stage`, no Sig Finder), the SSTV picture saved across launches
  (the loader has no saved-screen support, which would also cost a flash erase
  per exit) and the live GPS position in APRS TX (no K5Viewer GPS source).

### Fixed

- VOX no longer transmits while the menu is open. At sensitive levels, room
  noise could key TX inside the menu; in TX every key is sent as a DTMF tone,
  so the menu stopped responding. VOX resumes about 0.8 s after leaving the
  menu, and PTT still works inside it. Radio-tested.

## KLEANFW 0.2.1 — 2026-11-19

HOP sets up its receiver by itself: MsgRx ON and VOX OFF while HOP is
active. The EEPROM layout is the same as 0.2.0, the apps are byte-identical
to those of 0.2.0, and HOP works between 0.2.0 and 0.2.1 radios (a 0.2.0
receiver still needs MsgRx ON and VOX OFF set by hand). Image 120,816 /
120,832 bytes (16 bytes free); RAM 15,640 / 16,384 bytes at link time.
Checked by code review and builds only, not radio-tested yet.

### Changed

- HOP turns MsgRx ON and VOX OFF by itself. The receiver reads the seed
  and resync bursts through the Messenger FSK receiver, which MsgRx OFF or
  VOX ON keep off (a two-radio test once failed only because MsgRx was
  OFF). While HOP is active (the channel being received or transmitted on
  is HOP, or VFO A or B with Dual/Full Watch, outside a scan), the radio
  sets MsgRx = ON and VOX = OFF and saves them as soon as it is idle (no
  RX or TX). Meanwhile the MsgRx and VOX menus and the VOX action (side
  key, hold 7) refuse with the double beep (silent with Beep OFF). Both
  stay so after HOP is off. Battery save now also stays awake in Cross
  Band when only the TX channel is HOP. Flash wear: a forced MsgRx costs
  one deferred sector erase, a forced VOX OFF none (+100 B).
- Image size, no behaviour change: entering VOX reuses the Messenger hard
  restore, the same sequence with the same final state (-32 B).

## KLEANFW 0.2.0 — 2026-11-19

This 0.2.0 has no relation to the 0.2.0 withdrawn on 2026-11-14; it is
built on 0.1.4. The EEPROM layout is the same as 0.1.4, and the apps are
byte-identical to those of 0.1.4.

HOP, tested between two radios: the receiver syncs on every over and
decodes the voice, and a resync is a short silence at 8 s and then every
16 s. A HOP channel always runs Wide and its carriers hop far apart across
2600-3500 Hz. Not compatible with the HOP of 0.1.4 and earlier: every
radio of a group needs this version. Image 120,748 / 120,832 bytes
(84 bytes free); RAM 15,640 / 16,384 bytes at link time.

### Added

- HOP: the scrambler icon on the VFO line is drawn inverted while a HOP
  session runs on that VFO (seed burst received on RX, sent on TX). A plain
  icon means HOP is set but not in step (+64 B).

### Changed

- HOP always runs Wide. While a channel's scrambler is HOP (FM), TX and RX
  use the Wide filter whatever its W/N or SetNFM, so both ends of a HOP
  link always match. The screen shows W. The stored W/N is not changed and
  applies again when HOP is turned off. The W/N side key gives the double
  beep on a HOP channel (silent with Beep OFF). Messenger frames and the
  HOP seed burst still go out with the narrow deviation (+4 B). Radio test:
  the W/N key refusal and the W label on a HOP channel checked.
- HOP carriers hop far apart. They were 16 carriers 33 Hz apart in a
  500 Hz window per bandwidth, drawn at random every slot. Now there are 8
  carriers over the whole 2600-3500 Hz the chip allows. Every carrier is
  used once every 4 s, and the next carrier is at least 386 Hz away
  (257 Hz two slots later). A radio with a fixed scrambler near a HOP
  carrier used to hear long stretches nearly clear. Simulation with an
  assumed intelligibility curve (clear up to 50 Hz off, lost from 300 Hz),
  best fixed setting: mean intelligibility about 0.65 → 0.34, time with 1 s
  of clear speech in a row 48 % → about 1 % (-32 B).
- HOP resyncs: the seed burst is sent at 0 s and repeated at 0.5 s, then
  resent at 8 s and every 16 s after that (24 s, 40 s...). Each resync cuts
  the voice for ~0.3 s; the 8 s one measures the clock drift between the
  radios early. A receiver that joins mid-over waits up to 16 s. The
  carrier blocks start at the resyncs. Wait about 1 s after PTT before
  talking (+52 B with the repeat below).

### Fixed

- HOP never decoded between two radios: the seed and resync bursts were
  transmitted with the AF TX mute (REG_50<15>) on, unlike every other FSK
  and tone TX in the firmware (Messenger, AirCopy, MDC, DTMF, roger), which
  go on air with the mute off and keep the mic out through REG_30. The
  receiver never opened a HOP session, although the Messenger and the fixed
  scrambler worked between the same radios. The burst now follows the same
  pattern as the other tones (+28 B).
- HOP: a receiver could miss the single seed burst (randomly, also on the
  first over after power-on) and stay scrambled until the next resync. The
  burst is now repeated at 0.5 s, so it joins before the voice.
- HOP: every resync was heard as a short cut with a whistle: the receiver,
  already in step, played the data burst through its descrambler until the
  Messenger muted it. The receiver now mutes its audio output for the first
  320 ms of each resync slot, while the transmitter sends no voice, so the
  resync is a short clean silence (+68 B).

## KLEANFW 0.1.4 — 2026-11-18

The EEPROM layout is the same as 0.1.3 (only the D Prel range of the CHIRP
module changed), and the apps are built from the same sources.

Menu audit: every entry of the M menu was checked against its limits,
load/save, drawing and run-time consumer. None is orphaned; the fixes below
come from that review, plus the F+3 frequency carry-over, the power key
fix and the Spectrum PTT×2 change below.
Main screen audit: every field of the VFO screen was mapped in SetGUI and
SetMet TINY/CLASSIC across the six RxModes; the four "Main screen" fixes
below come from it. SetMet only changes how the bars look and needed no
fix. Image 120,564 / 120,832 bytes (268 bytes free); RAM 15,640 / 16,384
bytes at link time. All of it was tested on a radio.

### Fixed

- SetCtr/SetInv: leaving the menu with the submenu open (menu timeout, PTT,
  a popup) kept the previewed contrast or inversion on the LCD until the next
  TX. The saved value is restored when the menu screen is left.
- D Prel: the menu, the manual and the CHIRP module offered 30-190 ms, but
  the radio never waits less than 200 ms, so those values all acted as
  200 ms. The range is now 200-990 ms; a stored lower value still acts as
  200 ms.
- Power key (F+6, or a side key set to POWER): every press briefly cut the
  received audio, because the change retuned the whole receiver. The power
  level is now applied to TX only, so the reception goes on. As before, a VFO
  keeps the new level after power-off, while an MR channel goes back to its
  stored level when it is reloaded (power-off, channel change) (+20 B).
- Main screen, CROSS BAND: while transmitting, the power bars showed the
  level of the other (receiving) VFO, next to the right label of the
  transmitting one (A on HIGH and B on LOW1 gave one bar beside `HIGH`). The
  bars now read the VFO drawn there, in both SetGUI styles. In the other
  RxModes that VFO was already the one in `gRxVfo`, so nothing changes there.
  Inherited from upstream (-4 B).
- Main screen, FULL RX RESPOND and MAIN TX FULL RX: during a reception a key
  press on a locked keypad did not show `UNLOCK KEYBOARD`. The middle line
  was cleared before the S-meter, and the S-meter stays off while the notice
  is up, so the line was left blank. The clear was redundant (the frame is
  cleared first and the Triple/Quad Watch line is never drawn during RX) and
  is gone. Inherited from upstream, GOGUFW 3.1.0 (-20 B).
- Main screen, AM/USB: a CTCSS/DCS code stored on the channel was shown in
  place of the step (TINY info line; bottom line of CLASSIC in MAIN ONLY),
  although tones only work in FM and the `CT`/`DC` label was already hidden.
  The step is shown now, as without a code; back in FM the code shows again.
  The tone type is read once for both fields. Inherited from upstream
  (-16 B).
- Main screen, SetGUI TINY: with the power on `USER` set to HIGH, the `USER`
  arrow covered the 7th TX power bar, so the transmitting VFO looked like MID.
  The arrow is left out on the VFO that is transmitting and comes back after
  TX; CLASSIC is unchanged. Inherited from upstream (0 B).
- `App/ui/main.c`: the TINY and CLASSIC x-position constants had each other's
  names (`VFO_CLASSIC_*` was used by TINY). They are renamed; the binary is
  identical apart from the build time.
- MANUAL: the status bar table (3.3) lists `MO`, `XB`, `DWR`/`DW`,
  `FWR`/`FW` and the `><` (HOLD) pause icon, which also shows while Dual/Full
  Watch pauses after RX/TX, and says that the RX/TX timer takes that slot
  during RX/TX with `SetTmr = ON`. `SetMet` also styles the `MicBar`. `SetGUI` says
  what CLASSIC leaves out with two VFOs and what else it styles. `Mode` notes
  that CTCSS/DCS are FM-only. `Compnd` no longer promises a screen icon: it
  went away with the compander in GOGUFW 3.1.0 and did not come back with it
  in 3.2.0.

### Changed

- Spectrum PTT×2 leaves in the mode Spectrum was opened in. From the VFO the
  peak always lands in the VFO like a typed frequency, even when it is stored
  in an MR channel (no channel settings are applied); from MR it still opens
  the peak channel (-104 B).

- F+3 (VFO/MR) carries the frequency across. MR→VFO puts only the active
  channel's exact frequency in that band's VFO: CTCSS/DCS, offset direction
  and value, Reverse and the scrambler (HOP too) are cleared, while
  modulation, bandwidth, power, BusyCL, TX lock and PTT-ID come from the
  band's saved VFO. The step does too, unless the frequency is off its grid:
  then the VFO takes the channel's step (or 0.01 kHz when that does not fit
  either), and that step stays saved. The VFO record is written at once (at
  most one erase of the VFO sector, and only when it changes); this also
  applies during an MR scan. VFO→MR goes to the stored channel with the VFO
  frequency, searching from the last MR channel, and falls back to the last
  MR channel as before. Full Watch C/D is unchanged (+208 B).
- Menu code: the old in-place drawing of the ChName/CllSgn editor (never
  reached since the unified editor) and other dead menu code were removed;
  CryKey is drawn once. 348 bytes of flash freed.

## KLEANFW 0.1.3 — 2026-11-17

Spectrum only: the MR UP/DOWN seek and the listen tic fix below. Image
120,808 / 120,832 bytes (24 bytes free); RAM 15,640 / 16,384 bytes at link
time. The EEPROM layout is the same as 0.1.2, and the apps are built from the
same sources. Tested on a radio: the tic is gone while listening from the
graph. The cause had been confirmed there first: the tic was absent in the
fixed listen (STILL), which reads the RSSI without switching the filter. The
MR seek was checked by code review and builds only.

### Added

- Spectrum MR: UP/DOWN while a channel is heard skips it and tunes the next
  channel with a signal in the key's direction (list order, wrapping around
  the list). Before, the key restarted the sweep, which opened the strongest
  channel again: the one just left. The skip lasts one seek: it starts at the
  channel heard, opens the first channel at or over the open level (the
  dotted line) and, after the far edge, goes on from the other edge to the
  far edge again. With no other signal the cycle ends there and the next
  sweep counts the skipped channel again (it reopens if still active); it
  also counts again once the reception the seek opened ends (SIDE1 on that
  reception excludes it and the seek goes on, skip included). Lists over 128
  channels seek in list order too. VFO and UP/DOWN without a reception are
  unchanged. UP/DOWN while a seek has not found a signal yet is ignored, so a
  held key goes from signal to signal (a press there used to restart a
  normal sweep, which reopened the channel just left). A seek that stops on
  a channel after reading only part of the list leaves the graph scale and
  the automatic trigger as they were: from that part alone (maybe the found
  channel only) the scale floor jumped to the carrier, the trigger rose up to
  2 dB per seek, and that rise, applied before the open test, could stop the
  seek on a channel near the line without opening it (PTT into STILL from
  such a reception then keeps the trigger fixed). Cost +16 bytes over
  the build before the seek (120,792): the seek takes 104 bytes and ignoring
  UP/DOWN during it 20, paid by sharing the interlaced phase end with the
  half-sweep end (-52 B, same behavior), the skip index in the padding of
  `scanInfo` (-32 B, same RAM), keeping `GetDirection()` out of line
  (-16 B), one counter reset for the partial pass (-4 B) and a duplicate
  `rssiMin` reset dropped from `RelaunchScan()` (-4 B).

### Fixed

- Spectrum: a faint tic every ~0.5–1 s while listening to a signal the graph
  found (absent in MR/VFO and in STILL). Every full listen check (320 ticks)
  switched REG_43 to the sweep filter to read the RSSI, with the audio open:
  at 15 kHz+ steps a 4.0 kHz IF against W's 7.0 kHz, and another BW mode with
  N/N+. The check now reads on the listen filter first and decides on that
  read alone only when it shows the carrier: at or over the close level
  (trigger − 2 dB) and less than 10 dB under the sweep read that opened the
  reception. REG_43 then stays put, as in MR/VFO RX, with W, N or N+ at any
  step. Otherwise the sweep filter is switched in for one read, as before,
  and the same rules decide on it, so a reception never closes earlier than
  before and no abrupt drop comes from comparing two filters. The abrupt-drop
  reference of a graph reception stays at its opening read (a W read could
  raise it above the strongest sweep read). Differences, all toward keeping
  the reception: a check cleared by the listen read no longer counts a low
  read or an abrupt drop only the sweep read would show (a strong reception
  that fades 10 dB under its best but stays over the trigger and within
  10 dB of its opening read now continues); with the trigger lowered to under
  ~8 dB over the noise, the end of a weak reception can take up to 4 checks;
  STILL entered with PTT during a graph reception starts from the opening
  read. The status-bar `M` number and the listened column show the listen
  read on checks without the switch, as in STILL (with N/N+ at 15 kHz+ steps,
  a few dB under the old value). The switch, and its tic, remain only on
  checks where the listen read does not show the carrier: the end of a
  transmission (the audio closes in the same check), a signal under the
  trigger in the listen filter, or an N/N+ listen reading much lower than the
  sweep filter. `IsListeningSignalPresent()` now compares in int instead of
  clamping, with the same result (−4 B in all).

## KLEANFW 0.1.2 — 2026-11-16

The HOP, Messenger, USB/serial, menu and radio fixes of the withdrawn 0.2.0,
without its Spectrum and BK4829 driver-comment changes, plus the BusyCL fix,
the Spectrum carrier-end watch, the Spectrum fixes and the stock-firmware
multiboot tooling below. Apart from those, the code is the same as in 0.2.0
for every file it touches. Image 120,796 / 120,832 bytes (36 bytes free); RAM
15,640 / 16,384 bytes at link time. The EEPROM layout is the same as 0.1.1.
Tested on a radio: the stock-firmware slot (boot, backlight, keys, its own
config bank). The firmware changes were checked by code review and builds
only.

### Added

- `tools/stockpatch/`: builds a multiboot slot image from the Quansheng stock
  firmware, keeping the KLEANFW selector (MENU at power-on) embedded in it and
  giving it a config bank of its own — the stock in slot N uses bank N. The
  patched stock gets a boot hook on its `SystemInit` literal and eight 4-byte
  hooks on the SPI address bytes; the stub is appended at `0x08014400`. No
  firmware byte changes: the image stays at 120,784 / 120,832 bytes. The
  proprietary stock binary is never distributed, only the patcher and the stub
  source. See `tools/stockpatch/README.md` and `AUDIT.md`.
- `tools/stockpatch/make_multiboot.sh <firmware.bin> -m k1|k5v3 [-o out.bin]`:
  one command that builds the stub, checks the firmware against the model and
  writes the slot image. The UV-K1 stock (7.03.05, the file named
  `…v7.00.15`) is now supported next to the UV-K5 V3 7.00.15: same boot hook,
  same SPI driver 0x1DC lower, identical config map. A single stub serves both;
  the patcher writes the model's SystemInit address into it. A file of the
  other model is refused with the right `-m`.

### Fixed

- `tools/stockpatch`: the stock restored from a slot froze on the VFO screen
  (no backlight, no keys) when its config bank held another firmware's
  settings. Confirmed on the radio: the same image boots once the bank is
  erased. The stock has no automatic initialisation of a config either. A bank
  without the stock's ownership mark (`0xD000`, unused by both layouts) now
  receives a copy of bank 0, the Main config the unpatched stock is known to
  boot from, and is marked last. The copy runs once and takes a few seconds; it
  erases only sectors that differ, and a power loss resumes it. The old
  contents of that bank are lost. The stub also restores every register it
  touched before returning. The stock's settings sector (`0x4000`) is left
  erased instead of copied: KLEANFW keeps zero-padded channel names there,
  which the stock read as backlight time 0 (backlight never on); erased, every
  field takes the stock's default. The same applies to `0x8000` (stock DTMF
  codes; KLEANFW channel attributes), `0x9000` (stock scan list, priority
  channels unclamped; KLEANFW VFOs) and `0xA000` (stock custom AES key, set by
  any non-erased word; KLEANFW settings): all left erased, so every menu field
  starts at the same default as a singleboot stock. Tested on the radio only
  up to the copy without the erased sectors.
- HOP: a channel with a fixed scrambler (2600–3500 Hz) could receive without
  descrambling. When a HOP reception ended (2 s hang) after a channel change
  or a Dual Watch switch to that channel, the end of the HOP session turned
  the scrambler off (REG_31<1>) over the fixed one, and the first reception
  on it came out inverted. The end of a HOP RX session now reapplies the
  scrambler of the channel being received (+16 B).
- HOP TX: a resync sent after a late tick applied the previous slot's
  carrier for up to 10 ms.
- Messenger: after every HOP seed burst it received, the Messenger stayed
  "busy" for 1.2 s (SEND, ACK and PONG deferred, battery save held, the
  squelch-close fallback off) and then reset the FSK RX FIFO late. The
  accepted burst now clears that timer (+8 B).
- Messenger: ACK and PONG frames were accepted whoever they were addressed
  to, and every radio numbers its messages from 1. An ACK from station C to
  station B could mark our own message with the same number as delivered,
  cancelling its retry. ACK and PONG frames are now accepted only when they
  are addressed to our callsign (+44 B). The legacy text ACK (`ACK:hhhh`)
  has no addressee and is still accepted as before.
- Messenger: RESEND of a Sent message that failed without a TX block (FSK
  still busy) stored an empty text, or the text of the next message (+12 B).
- Messenger: the channel lock could trigger a spurious dual-watch swap (and
  lose an FSK capture) if a timer tick fell between two stores.
- USB/serial: the EEPROM read command copied a host-chosen size (up to 255
  bytes) into a 128-byte reply buffer on the stack, and the write command
  could read past the 256-byte command buffer. Sizes that do not fit are now
  ignored; CHIRP (0x80-byte blocks) and the other working hosts are not
  affected. Inherited from upstream (+12 B).
- USB: when a USB packet ended exactly at the end of the 256-byte receive
  ring, the reader never saw the ring as empty: every main-loop pass rescanned
  it (~65,000 steps, about 0.1 s). CHIRP hits this after its 12th read and
  every 64 reads after. A 256-byte frame starting at the ring start was also
  executed again on every pass. The search guards of the parser never fired
  ("while (n--)" leaves n at 0xFFFF). Checked with a host harness running the
  extracted ISR and parser code (+28 B).
- USB: a 0x051B read with an odd size put the reply footer at an odd
  address, and its 16-bit store hung the radio (HardFault). Inherited from
  upstream.
- USB/serial: the multiboot and app slot-write commands (0x0724/0x0734)
  bounded the chunk length only by a size field sent by the host. A large
  value made them copy past the end of RAM (HardFault) or copy RAM contents
  to external flash. The length is now also bounded by the command buffer
  (valid frames carry at most 232 bytes, so working hosts are not affected)
  (+12 B with the previous item).
- F1Shrt/F1Long/F2Shrt/F2Long/M Long menus: a key action that this build does
  not have (ALARM, 1750Hz, BLMIN, BACKLIGHT, POWER HIGH, REMOVE OFFSET or BEAM,
  all offered by CHIRP) made the menu read its label through a garbage
  pointer, which could hang the radio. It now shows NONE.
- A NOAA channel number stored as the current channel (from a NOAA-enabled
  firmware or an external tool) was accepted although NOAA is not built in.
  It led to a NULL dereference and reads past the band tables. Only memory
  and VFO channels are accepted now.
- Menu keypad entry ignored each menu's minimum: `ScList` accepted 0 (its
  label then read out of range) and `SetCtr` accepted contrast 0. `BatCal`
  (1500–3500) could not be typed at all, because the entry stopped at 3
  digits; it now takes 4.
- `SetCtr`: the preview changed the real setting, so EXIT kept the cancelled
  contrast and the next settings save wrote it. `SetInv` now previews the
  inversion too (+52 B with the previous item).
- PriCh1/PriCh2: browsing jumped to "None" by mistake after visiting the
  other PriCh menu or a high channel.
- The DCS menu's "approved" badge was always `/--` for inverted codes.
- The scan-range tone display kept the wrong tone type when a DCS and a
  CTCSS code had the same index.
- TX compander followed the RX VFO's setting. With cross-band on and Dual
  Watch off, that is the other channel. It now follows the TX VFO.
  Inherited from upstream.
- 108–137 MHz (airband): the check that clears the TX offset direction could
  never be true; a 2023 refactor of the original 108–136 MHz test introduced
  the error. A stored airband channel with an offset now loads with the
  offset off. Inherited from upstream.
- The VFO-save timer flags shared with the timer interrupt were not
  `volatile`.
- BusyCL never blocked the PTT, on simplex and repeater channels alike. The
  Messenger voice-path restore that runs on every PTT press reset the RX
  state to foreground before RADIO_PrepareTX() checked for a reception, so
  the radio transmitted over the busy channel. The busy check now runs before
  that restore, on the VFO that will transmit; a blocked PTT shows BUSY and
  leaves the reception untouched (+40 B). The repeater TX offset plays no
  part: "busy" is a reception on the RX (repeater output) frequency. VOX, the
  alarm/1750 Hz tone and the Messenger-off build were not affected.
- MR Spectrum: key `4` (next list) kept the previous list's graph scale and
  trigger level, so a list on another band could draw its trace on the bottom
  axis or above the top. The new list is now calibrated from its first sweep,
  as on entry (F+5) (+12 B).
- Spectrum, flash wear: EXIT and the second PTT wrote the scale top (dbMax)
  and the trigger level, which change with every entry calibration, so most
  VFO exits erased a flash sector. The saved values were never used either:
  the entry calibration replaces them before RX can open. Only the scan step
  and the point count are saved now, so the sector is erased only when one
  of them changes. The stored bytes are left as they are.
- Spectrum VFO: every reverse half-sweep started at the window's upper edge,
  one step past the last sample, so it measured each point one step too high
  (the peak moved one step between passes and the arrow did not match the
  curve). MR, and a scan range whose span divides by the step, were not
  affected. The reverse pass also stopped at the 2nd point: on every other
  cycle the first step, or the first MR channel of the list, was not
  measured. UP/DOWN with more than 128 steps or channels started the
  interlaced sweep from the right and skipped a fraction of the points for
  that pass (−92 B with the previous item).
- Spectrum: PTT with no peak yet tuned the listen to 0 Hz. That is the case
  right after a reception ends (until the next half-sweep ends, while the
  last peak's frequency is still on screen), just after SIDE1 or a sweep
  restart, and during the calibration with more than 128 steps. It now does
  nothing, like SIDE1.
- Spectrum listen (STILL): a frequency typed with key 5 also moved the sweep
  window, without keeping it inside the band, and pushed a scan range off its
  limits. The second PTT still took the old peak. It now only retunes the
  listen, and the second PTT takes the typed frequency, as after UP/DOWN.
- Spectrum: keys 2/8 could take the move step down to 0 with 50k/100k scan
  steps, after which UP/DOWN no longer moved the window.
- Spectrum MR: key 4 during a reception kept that channel's modulation and
  bandwidth for the sweep of the new list.
- Spectrum: in FM, the listen kept the active VFO's voice scrambler, so every
  signal heard came out scrambled. The Spectrum now listens in clear; leaving
  it reapplies the channel's scrambler.
- Spectrum: typing a frequency (key 5) during a reception left the audio open
  with no carrier check, so noise played once the carrier ended. The audio now
  closes when the entry opens, and the sweep restarts as after a normal
  release, so EXIT does not reopen RX on the old peak (+68 B with the 5
  previous items).
- Spectrum scan range: with a 0.01–1 kHz step the sweep ran in center mode,
  half of it below the range start, and the bottom line showed the center
  layout (+28 B).
- Spectrum: keys 1/7 did not keep the window inside the band, so a larger step
  could sweep past 1300 MHz. Crossing 2.5 kHz (where the window switches
  between center and start mode), and holding MENU, moved the view by half a
  span. The view's center is now kept when that mode changes (+76 B).
- Spectrum graph: the last column stopped short of the last sample (with 64
  points, halfway between the last two, so a peak on the last step was drawn
  at half height), and the curve drifted up to 1 px off the arrow. The sample
  position is now exact at both ends and within 2/256 of a sample elsewhere,
  with a multiply and shift instead of a division. The upper-edge frequency lost its last digit from 1000 MHz; it is
  now right-aligned. The trigger line and the Still meter mark were drawn at
  the trigger, 2 dB below the level that opens RX; they now show the opening
  level, so a peak that crosses the line is one that opens (−16 B for the
  three).

### Changed

- Spectrum (experimental, A/B pending): after a transmission ends, the
  Spectrum sweeps for the next one within ~45 ms instead of up to ~0.5 s,
  with a much shorter noise tail. Between its full listen checks (every
  ~0.4-0.5 s) it reads the RSSI alone every 32 ticks; a 10 dB drop runs the
  full check at once, and that check still decides whether to leave. With
  an FRS list of ~22 channels the next active channel is heard about 0.1 s
  after the previous one ends. Listening only, VFO and MR; the fixed listen
  (STILL) is unchanged. `LISTEN_FAST_CHECK_TICKS 0` turns it off (+44 B,
  +32 B RAM).
- HOP RX follows the transmitter's clock rate. From the first 8 s resync of
  an over (the second if the opening burst was stamped late), the receiver
  compares the resync interval with its own clock and scales the slot clock
  by the ratio, so a clock difference between radios no longer drifts past
  the 8 ms guard before the next resync. Only resyncs stamped in the REG_0C
  spin (~1 ms) are used. Under 12 ms of difference nothing changes, so
  radios without drift behave exactly as before. A host simulation gives at
  most 7–8 ms of slot error for 0.1–3 % of drift (before: 13–238 ms). The
  correction stops growing after ~8.7 min without a resync (a carrier can
  keep the session alive), so it cannot overflow. RX only; TX and the
  over-the-air format are unchanged (+156 B).
- HOP and battery save: while the RX (or either VFO with Dual Watch) listens
  to a HOP channel that can decode the seed burst (MsgRx ON, VOX OFF),
  `BatSav` does not sleep, as with `BatSav` OFF, also while `SetOff` has
  turned the screen off. A sleeping receiver (1:4 is ~400 ms off per 500 ms)
  could miss the ~0.2 s burst and stay scrambled until the 8 s resync
  (+76 B).

## KLEANFW 0.1.1 — 2026-11-14

Firmware identity `KLEANFW v0.1.1` (the USB host identity stays
`v7 GGFW v6.3.0`), multiboot image `f4hwn.kleanfw.v0.1.1.bin`, CHIRP module
`KLEANFW_0.1.1_chirp_module.py` (same EEPROM layout as 0.1.0). Image
120,196 / 120,832 bytes (636 bytes free); RAM 15,608 / 16,384 bytes at link
time. The apps are byte-identical to 0.1.0.

0.1.1 replaces 0.2.0, which was published on 2026-11-14 and withdrawn the same
day: the 0.2.0 changes are not in this release.

### Fixed

- Spectrum (F+5) in MR mode with the scan priority on (`ScPri`, `+`) left the
  2 priority channels out of a `01`–`24` list. A list made of them swept
  nothing and Spectrum fell back to `ALL`, and key 4 only alternated `ALL`
  and `OFF`. Spectrum has no priority watch, so the priority channels are
  now swept with their list. The memory scan is unchanged.

### Changed

- Spectrum (F+5) in MR mode sweeps the scan list of the channel on screen
  (`ChList`) instead of the active memory scan list (`ScList`). `01`–`24`
  sweeps that list and `ALL` sweeps the channels that are in any list, both
  with the memory scan rules (excluded channels skipped; priority channels
  included). `OFF` sweeps every
  saved channel, with or without a list, excluded and priority channels
  included; the label shows `OFF <n>`. A list with nothing to sweep falls
  back to `ALL`, then to every channel.
- Spectrum key 4 (MR) is local to Spectrum and cycles `ALL`, then each list
  that has channels to sweep (`01`, `02`, ...), then `OFF` (every channel),
  then `ALL` again. `ScList` is no longer changed.
- Image size, no behaviour change: the libc start files and the
  static-constructor call are gone (C-only firmware, -260 bytes, -32 bytes of
  RAM) and the embedded printf no longer carries the `+` and `#` flags, the
  length modifiers and the `%i`, `%x`, `%b` and `%p` conversions, which no
  format in the firmware uses (-408 bytes). The Spectrum, BK4829 register
  access and SysTick code and the multiboot RAM stub are byte-identical.

## KLEANFW 0.1.0 — 2026-11-10

First KLEANFW release, based on GOGUFW 3.6.2. Firmware identity
`KLEANFW v0.1.0` (SystemInfo, multiboot; the USB host identity stays
`v7 GGFW v6.3.0`), multiboot image `f4hwn.kleanfw.v0.1.0.bin`, CHIRP module
`KLEANFW_0.1.0_chirp_module.py`. Image 120,772 / 120,832 bytes (60 bytes
free) including the 920-byte multiboot load image; RAM 15,640 / 16,384 bytes
at link time.

### Upgrade notes

- The first boot runs the version-change reset: KEY_LOCK, MENU_LOCK, SET_KEY
  and SET_INV are cleared, `SetRxG` is turned back ON, invalid boot-logo lines
  and erased dBm corrections are repaired (one write to the settings sector).
- Use `KLEANFW_0.1.0_chirp_module.py`. The CHIRP model is now
  **UV-K1 / UV-K5 V3 KLEANFW**; GOGUFW modules are not compatible.
- Reinstall `FMVFO.app`, `FMMemory.app` and `Search.app` from this release if
  they come from a GOGUFW build older than 3.6.0.
- A CryKey set with the `Crypto.app` of a development build is not read:
  enter it again in **MENU → Msg → CryKey**.

### Added

- HOP voice scrambler (scramble type 11): each PTT sends an 8-byte FSK seed
  burst (~0.25 s), then the inversion carrier changes every 500 ms over 16
  carriers following XTEA(CryKey, seed ‖ slot). Carrier windows per bandwidth
  (N/N+ 2600–3100 Hz, Wide 2900–3400 Hz), a resync burst every 8 s, fade
  tolerance (the RX session ends 2 s after the last signal) and a ±8 ms guard
  mute at each hop. A HOP TX without a session uses a fixed key-derived
  carrier, so it is never sent in clear. Not encryption.
- CryKey (**MENU → Msg → CryKey**, up to 10 characters, also in CHIRP): with
  a passphrase, Messenger TEXT packets are sent as type 6, XTEA-CTR encrypted
  with a random salt and a 16-bit key check. No MAC. Stored at 0x012140 per
  multiboot settings bank, written only when it changes.
- SCRAMBLE side-key action: toggles the channel scrambler and restores its
  last type (HOP by default).
- F4HWN menu categories (`ENABLE_FEAT_F4HWN_MENU_CAT`) with an `Msg` category;
  SetRxG under Audio. The status bar shows `MENU` or the open category.
- Spectrum MR mode sweeps the active scan list (key 4 moves to the next list,
  the label shows the list and count, bottom labels show the position inside
  the list) and shows the channel frequency, modulation and listen bandwidth
  like VFO.
- Spectrum key 6 (25k / 12.5k / 6.25k) works in MR as in VFO and persists for
  every channel until EXIT or a long MENU.
- Spectrum backlight follows `BLTime`; SIDE2 runs the F+8 cycle (always on →
  always off → `BLTime`) with the F+8 bulb in the status bar.
- `build-all.sh` builds the firmware, every overlay app and checks the CHIRP
  module, collecting everything in `build/dist/`.
- MANUAL.md: complete user manual in Portuguese, with every menu item.

### Changed

- SPI flash wear: the PY25Q16 driver defers sector erases and commits a
  changed sector once (2 s after the last write while idle, on another sector,
  or before reset, bank switch, overlay app, Spectrum or multiboot work).
  Messenger IDs are reserved in blocks of 64. Mute no longer writes volume 0
  to the calibration sector. Leaving the menu commits pending writes on the
  next idle tick.
- F Lock offers only BRASIL (Anatel Ato 14448 general-use channels,
  462.5625–462.7125 and 467.5625–467.7125 MHz, default), DISABLE ALL and
  UNLOCK ALL. Other stored plans load as BRASIL.
- Fresh channels and VFOs default to Narrow (12.5 kHz); a factory reset turns
  SetNFM off.
- Typing a VFO frequency starts a clean simplex setting (tones, offset and
  reverse cleared); EXIT restores and re-saves the previous VFO.
- Spectrum PTT×2: a peak that matches a saved MR channel opens it in MR mode;
  any other peak lands in the VFO like a typed frequency.
- Spectrum listen bandwidth starts from the VFO/channel mode and uses the VFO
  REG_43 filters. Spectrum UI follows the GOGUFW HOP branch (own battery icon,
  no forced `M---` refresh) with 16..2048 VFO samples and band-edge clamping.
- The fixed and HOP scramblers are FM-only on TX and RX (menu preview, icon
  and the SCRAMBLE key included).
- Boot always behaves as `POnMsg = NONE`; the option was removed.
- CHIRP module renamed to `KLEANFW_0.1.0_chirp_module.py` with the CryKey,
  HOP and three-plan F Lock fields; older modules were removed.
- Name, version and build artifacts: `KLEANFW v0.1.0`, edition `KLFW`,
  `kleanfw.bin`, multiboot `f4hwn.kleanfw.v0.1.0.bin`, the `KLEANFW APPS`
  header and the `KLEANFW MULTIBOOT` banner. `HostVersion` stays
  `v7 GGFW v6.3.0` so UV Studio keeps selecting the matching app catalog.

### Removed from the Fusion build

- K5Viewer, Audio Scope, RF Log Lite, Resume State and the scan progress bar
  (`SCAN_PROGRESS`), to fit the flash. The code stays behind its build flag.
- PMR 446, GMRS/FRS/MURS, CA, FCC/CE/GB HAM and 430/438 F Lock plans and their
  build flags.
- `Crypto.app` (the CryKey is a menu item).

### Fixed

- The radio froze on any USB serial command (UV Studio Apps/handshake, CHIRP
  over USB): the USB reply buffer is now 4-byte aligned and
  `-Wl,--sort-section=alignment` is no longer used.
- Spectrum: the graph froze with more than 128 MR channels/steps; the sparse
  ruler stride could wrap with more than 32768 samples; SIDE1 excluded the
  first channel and its list emptied after 256 entries; the MR and VFO fixed
  listen lost the channel profile or never reopened the squelch; LNA/PGA gains
  leaked into normal RX; the 6.25k listen filter flipped a TX power bit when
  copied to the VFO.
- AM: builds without `ENABLE_FEAT_F4HWN_AUDIO` write the stock REG_2B/2F
  values again.
- Roger = MDC no longer leaves the FSK sync word changed.
- Messenger: the 30 ms squelch-close fallback runs only while the FSK sidecar
  is armed.
- UI overlaps: TX lock icon over `CALLTX`, scan-range tone label on the bottom
  line, FM pointer into the band-edge labels.
- The per-screen key/display tables are sized by `DISPLAY_N_ELEM`, so builds
  without Messenger and RF Log (RDSProbe) compile again.
- HOP: an RX session now ends when ScraEn is turned off (before, the guard
  mute kept cutting the audio every 500 ms and the idle flash commit stayed
  blocked until the squelch closed). The FM + HOP + ScraEn rule is one
  predicate shared by every HOP path (-48 B).
- HOP/CryKey now need `ENABLE_FEAT_F4HWN`, like the HOP menu entry: a
  non-F4HWN build could store a scrambler type it then rejected and transmit
  in clear. No change for Fusion.

<details>
<summary>Development notes before 0.1.0 (chronological, newest first; some
items were superseded by later ones, such as image sizes and build flags)</summary>

- Spectrum: the backlight now follows BLTime instead of staying on. Keys
  restart the timer (EXIT on a dark screen only lights it, as on the main
  screen). Finding a transmission lights the screen and restarts the
  timer; the end of the transmission leaves the light as it is. SIDE2 now runs the F+8 cycle (always on, always off, back to
  BLTime) with the F+8 bulb next to the battery; the fixed light holds
  against keys and transmissions and is cancelled on exit. Before, SIDE2
  toggled BLMax / BLMin outside the timer. +108 B of program flash.
- Fixed: the radio froze on any USB serial command (UV Studio Apps/handshake,
  CHIRP over USB). The `-Wl,--sort-section=alignment` link flag placed the USB
  reply buffer at an odd address, and the 16-bit store of the reply footer
  then HardFaulted (Cortex-M0+ has no unaligned access). The flag is removed
  and the buffer is now explicitly 4-byte aligned. Installed apps are not
  affected (their load address is fixed). +96 B of program flash.
- Spectrum MR: key 6 (25k / 12.5k / 6.25k) now works as in VFO. The chosen
  listen bandwidth stays for every channel, while sweeping and listening,
  until EXIT or the long-MENU reset. Before the first press each channel
  still uses its own bandwidth, and the first press starts from the one on
  screen. Before, key 6 was ignored while sweeping and lasted only until the
  squelch closed. Nothing is saved: a channel opened with the second PTT keeps
  its own bandwidth. +92 B of program flash.
- UI overlaps fixed:
  - The TX lock icon (x=24..30) could be drawn over the `CALLTX` label
    (x=10..33) while transmitting. This happened on split or cross-band
    channels whose RX frequency is outside the F Lock plan. The transmitting
    VFO now runs the lock check with its TX frequency, so the lock is never
    shown there.
  - MAIN ONLY + SetGUI CLASSIC + scan range with a detected subtone: the
    `CTCSS`/`DCS` label was drawn over the VFO tone and step on the bottom
    line, leaving stray characters such as `D023NK`. The line is now cleared
    first.
  - FM radio: the frequency pointer no longer runs into the band-edge
    labels of the scale.
- MANUAL section 6: every menu item now has its own entry with what it does,
  its options, the default after `Reset ALL`, when to change it and caveats.
  The defaults come from the code. Missing defaults are filled in (SetCtr 15,
  SetMet/SetGUI CLASSIC, SetTOT/SetEOT OFF, SetTmr ON), and `SetLck` is
  corrected to KEYS+PTT. The Service items in section 21.2 get the same
  treatment.
- Messenger: the 30 ms squelch-close fallback now runs only while the FSK
  sidecar is armed, the only case where it can hide `SQL_FOUND`. With MsgRx
  OFF, only the stock receive logic ends a reception. +12 B.
- Squelch chopping on a strong repeater signal in VFO/MR (audio and green LED
  dropping at random, Spectrum unaffected): with STE ON, a false CTCSS/DCS
  tail ends the reception while the carrier is still up. Confirmed on a UHF
  repeater at S9: with STE OFF the chopping stops. The behaviour is the same
  in upstream GOGUFW, in armel's uv-k1-k5v3-firmware-custom and before the
  3.6.2 merge, so no code change; MANUAL (STE item and section 28) now says
  to use STE OFF on such channels.
- 120,524 / 120,832 bytes (308 bytes free); the Messenger fix is +12 B, the
  UI fixes -4 B.

- HOP follows the same FM-only rule as the fixed scrambler: an AM channel set
  to Scramb = HOP no longer sends the FSK seed burst or inverts the TX voice,
  and the HOP receiver only starts (and keeps) a session on FM with ScraEn on.
- The voice scrambler is FM-only everywhere, TX and RX: `RADIO_SetModulation()`
  turns it off when leaving FM (fast scan on an AM channel, Spectrum key 0, RX
  mode switch), the Scramb menu preview and the scrambler icon only act on FM,
  and the SCRAMBLE key on an AM/USB channel changes nothing and gives the
  double beep (silent with Beep OFF).
- Leaving the menu commits pending flash writes on the next idle 10 ms tick
  (still never inside RX/TX, a Messenger ACK/PONG window or a HOP session), so
  a power-off right after a menu change keeps it. No extra sector erases.
- Spectrum is back to the HOP/crypto branch behaviour: its own battery icon
  and no forced `M---` refresh. From upstream it keeps only 16..2048 samples
  (sparse ruler), the band-edge clamp and the center-mode window, which
  2048 samples need so the start frequency cannot wrap below 0.
- CHIRP module (`Gogufw_3.6.2_chirp_module.py`, now v3.6.2m) matches the
  current firmware only: F Lock lists BRASIL / DISABLE ALL / UNLOCK ALL
  (stored 0 / 9 / 10), POnMsg is gone, RF LOG is no longer offered as a key
  action, and the new **CryKey** field edits the passphrase at 0x012140.
  The older modules (3.1.1, 3.2.0, 3.3.5, 3.6.0) are removed.
- Build: `-Wl,--sort-section=alignment` in Release (-100 B, also -96 B of
  RAM; the multiboot RAM stub is byte-identical). LTO is also requested at
  link time and the toolchain no longer passes each C flag twice. Measured
  and not used: `-fno-move-loop-invariants` (-348 B, but the bit-banged
  BK4829 SPI gets ~1% slower per Spectrum scan step),
  `-fno-optimize-crc` and `-fno-tree-loop-distribute-patterns` (no change),
  `-fno-jump-tables` and `-fno-tree-loop-optimize` (larger).
- 120,516 / 120,832 bytes (316 bytes free), RAM 15,544 B.

- CryKey is now a firmware menu item (**Msg → CryKey**, up to 10
  characters, case-sensitive) using the shared text editor; `Crypto.app` is
  removed. The passphrase is stored right after the Messenger config in its
  sector (0x012140), written only when it changes, kept by CHIRP uploads and,
  like `CllSgn`, kept per multiboot config bank. **After updating, enter the
  CryKey again in the menu**: the old Crypto.app value is not read. +212 B
  (120,364 / 120,832 bytes, 468 bytes free).
- Menu categories: SetRxG (from upstream 3.6.0) now appears under Audio, not
  only in All.

- Merged GOGUFW 3.6.0/3.6.2 (upstream main) into this branch: per-channel
  scrambler fixes (saved on MR channels, kept off DTMF/CSS tail/Roger/FSK/tone
  TX), overlay API 4 and GOGU API 4 (`key_state`/`voice_tx`, needed by the
  FMVFO/FMMemory 3.6.0 apps), Spectrum 16..2048 samples with band-edge
  clamping, `M---` refresh and the standard battery icon, BK4829 compander
  register fix, SetRxG, AUTO CHECK blocked-TX handling, power save reset on
  app exit, new status icons and 520 B of RAM savings. The branch's
  `RADIO_ApplyScramble()` (with HOP) remains the only scrambler entry point
  and gains upstream's FM-only and range guards; the double-wave scrambler
  icon is kept instead of upstream's `S`.
- Spectrum: the sparse ruler stride is 16-bit, so a scan range with more than
  32768 samples can no longer wrap it to 0 and hang the ruler loop.
- CHIRP: `Gogufw_3.6.2_chirp_module.py` carries the HOP scrambler and the
  SCRAMBLE side-key action.
- `ENABLE_FEAT_F4HWN_SCAN_PROGRESS` is off in Fusion to fit the merge (it
  cost 1,820 B): no `nn/total` counter, progress bar or 1 s `SCAN LIST`
  banner; the status bar still shows the active list. Firmware is now
  `v3.6.2m`, 120,152 / 120,832 bytes (680 bytes free) including the 920-byte
  multiboot load image; RAM 15,640 / 16,384 bytes.

- Spectrum (F+5) in MR mode now sweeps only the active scan list (ScList, or
  the last list chosen during a scan) instead of every valid channel, so the
  channel count and the `M:` first/last labels match the list. Excluded
  channels are skipped like in the memory scan; an empty list falls back to
  every valid channel. The top-left label shows the list and the count
  (`ALL 42`, `RPT 12`, `03 7`) instead of `MR:<n>`. Key 4 moves to the next
  valid list and restarts the sweep; the choice stays in RAM (no flash write)
  and is used by the memory scan afterwards. Net -20 B of program flash: the
  scan-list label code in the status bar and the scan-list banner now share
  one formatter. The status-bar highlight box fits 1-2 letter list names.
  In MR mode the trigger line leaves a fixed gap for the list label.
  The bottom labels show the first and last position inside the list
  (`M:1` … `M:<n>`) instead of MR channel numbers; the right one is
  right-aligned so `M:1024` fits.
- Spectrum SIDE1 (ignore the current peak for this Spectrum session): a
  press with no peak yet (right after another exclusion or a sweep restart)
  no longer silently excludes the first step/channel, and the MR key-4 list
  change clears the exclusions, which are stored by list position and would
  otherwise hit other channels of the new list.
- Spectrum MR fixed listen (PTT on a channel): when the squelch closed, the
  radio went back to the sweep profile (the VFO's modulation and bandwidth at
  F+5), so the next opening of an AM channel, or of an N channel with the VFO
  on W, was heard with the wrong demodulation/filter, and a key-6 change was
  lost. The fixed listen now keeps the channel's profile until EXIT.
- Spectrum MR now looks like VFO: the frequency uses the same font, and the
  listen bandwidth (`25k`/`12.5k`/`6.25k`) is shown next to the modulation.
  While sweeping both are the peak channel's own; while listening they are the
  live ones (key 6 in MR: see the first entry). TuneToPeak() reuses the peak
  channel profile already cached for the display instead of reading the
  channel again. +28 B of program flash in total.
- Spectrum VFO fixed listen: key 0 set the trigger to "none" (65535), so the
  squelch never reopened and the audio stayed off until EXIT (or monitor).
  The fixed listen now keeps the trigger level; the sweep after EXIT still
  recalibrates scale and trigger for the new modulation. +4 B; the .bin is
  120828 B (4 B free).
- Flash wear: the SPI flash driver now defers sector erases (write-back). A
  change that needs an erase stays in the 4 KiB sector cache and is committed
  once, 2 s after the last write while the radio is idle (foreground or power
  save, no Messenger transaction, no HOP session), when another sector is
  touched, or before a reset, bank switch, overlay app, Spectrum or multiboot
  operation; reads of the pending sector are served from the cache. `SaveSettings` (5 blocks),
  `SaveFM`, `WriteCurrentState`, Messenger config, `ResetTxLock`, UP/DOWN
  tuning, typed frequencies and CHIRP uploads (8-byte chunks) now cost about
  one erase per sector instead of one per write. A power-off within 2 s of a
  change loses that change but no longer risks a half-erased sector.
- Messenger IDs are reserved in blocks of 64: the flash keeps a ceiling and
  is written once per 64 TEXT/PING packets instead of on every one (an AUTO
  CHECK every 30 s used to erase the Messenger sector 120 times an hour). The
  repeated `MSG_STORE_Init` reloads can no longer move the ID backwards. The
  block reservation is committed immediately, before the TX and its ACK/PONG
  window.
- Mute no longer saves volume 0 into the shared calibration sector: the saved
  volume is always the unmuted level, so mute does not survive a reboot and
  unmuting cannot erase the calibration sector.
- Typing a frequency in VFO starts a clean simplex setting: RX/TX CTCSS/DCS,
  offset direction/value and reverse are cleared (power, bandwidth, step,
  modulation and scrambler are kept). EXIT restores and re-saves the previous
  VFO, so the flash no longer keeps the partial frequency after a cancel.
- Spectrum (F+5) PTT×2: a peak that matches a saved MR channel (closest
  within half a scan step, max 6.25 kHz) now opens that channel in MR mode
  with its own settings. Any other peak lands in the VFO like a typed
  frequency: bandwidth, modulation, step and power come from the band's VFO
  (Narrow by default) instead of the Spectrum listen filter (which made it
  Wide), and tones/offset/reverse are cleared. Fixes the 6.25k listen filter
  writing bandwidth 2 into the VFO, which flipped a TX power bit, and 8.33k
  peaks being applied unrounded.
- Spectrum listen bandwidth follows the radio: on F+5 (and on the MENU-hold
  reset) it starts from the VFO/channel mode (W = 25k, N = 12.5k, N with
  SetNFM = 6.25k), MR channels in a channel sweep use N+ when SetNFM is on,
  and key 6 now changes the filter at once while listening. The listen
  filters are the same REG_43 values the VFO uses. PTT×2 to a VFO applies
  the Spectrum mode: 25k = Wide, 12.5k = Narrow with SetNFM off, 6.25k =
  Narrow with SetNFM on (SetNFM is global and is saved only when it
  changes). The stored listen bandwidth bits are no longer used, so the
  Spectrum settings block is not rewritten when the VFO mode differs.
- AM: builds without `ENABLE_FEAT_F4HWN_AUDIO` write the stock AM REG_2B/2F
  values again (0x0400/0x9990) instead of keeping the FM ones. The AM audio
  profile comments now describe what the values do: SHARP and STOCK differ
  only in REG_2B (3 kHz LPF off vs. 300 Hz HPF off). No change for Fusion.
- Spectrum: LNA/PGA gain changed in the Still register menu is restored on
  exit (REG_13 was not saved), so it no longer leaks into normal RX until a
  FM/AM change or reboot.
- Fusion: `ENABLE_FEAT_F4HWN_RESUME_STATE` off to make room (-372 B). The
  radio no longer resumes scan/Spectrum/FM after a power cycle, and starting
  a scan or Spectrum no longer writes the state byte to flash. A scan list
  chosen during a scan (two digits or the SCAN action) is still kept across
  reboots through a normal settings save. Byte 0xA00F now holds `VFO_OPEN`
  as in upstream builds without RESUME_STATE; existing values (state | list
  << 3, always >= 8) still load as VFO open.
- Image: 120,784 / 120,832 bytes (48 bytes free), including the 920-byte
  multiboot load image; RAM 16,240 / 16,384 bytes; multiboot RAM-stub
  isolation checks pass.
- Scan interface aligned with F4HWN: the Fusion build now enables the scan
  progress bar (`nn/total`, `P1`/`P2`, excluded columns), the scan-list name
  and the RSSI sparkline (`ENABLE_FEAT_F4HWN_SCAN_PROGRESS` and
  `ENABLE_FEAT_F4HWN_SCAN_RSSI`).
- The scan-list name is now counted on the 10 ms tick and stays on screen for
  one second, as in F4HWN.
- Holding MENU to exclude a memory channel during a scan no longer shows the
  list name or pauses the scan; the bar is rebuilt and scanning continues.
- Added F4HWN menu categories (`ENABLE_FEAT_F4HWN_MENU_CAT`) with a GOGUFW
  `Msg` category for the Messenger settings, CALLTX settings under Audio and
  Scramb under Channels. The status bar shows `MENU` or the open category.
- Removed `POnMsg`. The radio always boots as with `NONE`: no welcome screen,
  no boot beeps and no boot delay. The settings byte is written as `NONE`; the
  boot message text is kept for CHIRP and for the APRS apps' callsign fallback.
- Removed K5Viewer and RF Log Lite from the Fusion build to free RAM and Flash
  for the scan interface. A side key still set to RF LOG does nothing.
- Spectrum (F+5): ported the F4HWN fix that keeps the trigger line off the
  `12.5k`/`6.25k` bandwidth text. SIDE1 no longer also excludes the first
  step/memory, the exclusion list no longer empties itself after 256
  exclusions, and with more than 128 steps (large MR lists or long scan
  ranges) excluding a peak no longer stops its neighbouring steps from being
  measured, and its column keeps showing their signal. MR sweeps no
  longer rescan the channel list from the start on every step.
- F Lock now offers only **BRASIL** (Anatel Ato 14448 general-use channels,
  462.5625–462.7125 and 467.5625–467.7125 MHz), **DISABLE ALL** and
  **UNLOCK ALL**. The DEFAULT+, FCC/CA/CE/GB HAM, 430/438, PMR 446 and
  GMRS/FRS/MURS plans were removed, along with their build flags. The stored
  byte keeps the legacy codes: radios set to DISABLE ALL or UNLOCK ALL keep
  them, and any other stored plan (including the former DEFAULT+) loads as
  BRASIL, so 2 m/70 cm TX now needs UNLOCK ALL. The CHIRP module is unchanged
  and still shows the old labels; any choice other than DISABLE/UNLOCK ALL
  becomes BRASIL on the radio.
- The per-screen key and display tables are now sized by `DISPLAY_N_ELEM`, so
  builds without both Messenger and RF Log (e.g. `RDSProbe`) compile again.
- The SCRAMBLE side-key action now enables 3200 Hz by default (was 2600 Hz)
  when no scrambler tone has been used since power-on.
- Version string is now `v3.3.5m` (radio identity `GOGUFW v3.3.5m`; multiboot
  image `f4hwn.gogufw.v3.3.5m.bin`). The first boot after updating runs the
  usual version-change reset of KEY_LOCK, MENU_LOCK, SET_KEY and SET_INV.
- Release C flags add `-fno-tree-ch -fno-ssa-phiopt` (measured -276 bytes).
  `mb_flash.c` restores both passes, so the multiboot RAM stub stays
  byte-identical (920 bytes, 85 checked branches).
- Final image: 118,932 / 120,832 bytes (1,900 bytes free), including the
  920-byte multiboot load image. Linked firmware uses 118,012 bytes; RAM usage
  is 16,328 / 16,384 bytes, and multiboot RAM-stub isolation checks pass.

</details>

---

# GOGUFW history (upstream, by Gogu-Qs)

The entries below are the GOGUFW changelog as published by Gogu-Qs up to
GOGUFW 3.6.2, the base of KLEANFW 0.1.0.

## GOGUFW 3.6.2 — 2026-11-07

### Scrambler

- Restored the per-channel scrambler setting in the GOGUFW Fusion build and
  made channel changes retain it correctly. Returning to a channel now restores
  that channel's saved scrambler state instead of silently switching it off.
- Applied the selected scrambler consistently to normal FM receive and voice
  transmit paths. DTMF, FSK, alarm/tone, CSS-tail and Roger/MDC signalling are
  explicitly sent without voice inversion, then normal voice operation restores
  the channel setting.
- Added a compact uppercase `S` in the smallest status font between the No FSK
  and No Roger indicators. The FSK indicator now starts at x=111 so the three
  indicators remain tightly spaced without overlapping.

### Overlay power save

- Confirmed that overlay applications do not enter power save while they own
  the main loop. The idle timer can still expire in the background, however,
  leaving a pending power-save request behind.
- Reset the idle countdown and clear pending/expired power-save requests when
  an overlay closes. Returning from an app is now treated as user activity, so
  the radio no longer enters power save immediately or flashes the `Zz` status
  icon as soon as the normal screen returns.

### Compatibility and release files

- Existing overlay applications remain compatible and were not updated for
  this firmware-only release. The previous application versions may continue
  to be used.
- `Apps.zip` is supplied for convenience and contains the unchanged
  `FMVFO.app`, `FMMemory.app` and `Search.app` files.
- Updated the CHIRP module's driver, variant and firmware-comparison identifiers
  to 3.6.2. Its channel/settings schema is unchanged from the 3.6.0 module.
- Firmware: `GOGUFW-v3.6.2.bin` (single image for direct flashing and the
  supported multiboot workflow).
- CHIRP module: `Gogufw_3.6.2_chirp_module.py`.
- Final published image: **120,220 / 120,832 bytes** (612 bytes free), including
  the 920-byte multiboot load image. Linked code/data uses 119,300 bytes.
- RAM with the enforced stack reservation: **15,832 / 16,384 bytes** (552 bytes
  free); the 4,096-byte runtime stack and multiboot RAM-stub isolation checks pass.

## GOGUFW 3.6.0 — 2026-11-04

### Spectrum

- Expanded VFO Spectrum from the original 16/32/64/128 sample choices to
  **16/32/64/128/256/512/1024/2048 samples**. Higher values cover a much wider
  frequency span without requiring one LCD column for every RF sample; multiple
  samples are combined into the 128-column graph.
- Corrected centred VFO-window arithmetic and band-edge clamping for the new
  spans. Changing the sample count, entering a frequency or launching Spectrum
  near a band edge no longer shifts, wraps or truncates the requested range.
- Kept the established pre-expansion graph/ruler height in both VFO and Memory
  Spectrum. Memory channel labels fit around the unchanged ruler instead of
  pushing the graph upward.
- Reduced ruler density at 512/1024/2048 samples and clears only the small
  marker field before drawing the selected-peak triangle. Wide-span rulers no
  longer turn into a solid comb or obscure the marker.
- Fixed the temporary `M---` value that could remain after listening to a
  signal. The first valid RSSI measurement now refreshes the status line
  immediately.
- Replaced Spectrum's private battery drawing with the exact normal-radio
  battery icon and low-battery blink behaviour. VFO channel-name refreshes no
  longer erase the battery's left edge and make it flash.

### Overlay API and F4HWN 7.0 compatibility

- Advanced the public overlay contract from official **ABI 1 / API 3** to the
  append-only **F4HWN API 4** layout. It adds memory-channel/list access and
  staging, per-app TX-power control and the GPS-position service slot. The
  existing API-3 prefix is byte-for-byte unchanged, so applications built for
  GOGUFW 3.3.1–3.3.5 remain compatible.
- Added API-4 memory staging: a compatible overlay can select a stored channel,
  return to the main radio and have the new VFO/MR state committed safely after
  the overlay has closed.
- Added the official GPS entry point without inventing a stale fix. Until a live
  K5Viewer GPS position is retained by the firmware, it returns unavailable so
  applications can use their saved-coordinate fallback.
- Extended the separately versioned GOGU capability table with resident analog
  voice PTT and shared F/key-lock state. This does not consume unofficial public
  API numbers and leaves future F4HWN levels free to append normally.
- Corrected overlay analog voice TX to enter the same resident transmit/audio
  path as physical PTT, including decoder reset, audio filtering, PTT-ID policy
  and TX ownership. Overlay exit also restores the selected VFO's squelch and
  output-power state.
- Added the F4HWN 7.0 `SetRxG` option for the BK4829 receive audio gate. RX
  Compander forces the required gate automatically; otherwise the user may
  disable it to pass weaker modulation at the cost of more inter-word hiss.
- Corrected BK4829 Compander handling. BK4819 ratio-table writes are no longer
  sent to BK4829 noise-gate/HPF registers, preventing muted or damaged ordinary
  analogue RX audio.

### FM VFO and FM Memory overlays

- Updated both paired Broadcast FM applications to **3.6.0-gogu**. The resident
  status bar is now continuous from launch and remains visible while tuning,
  changing channels or using menus; its non-battery icons no longer disappear
  for about one second and reappear.
- Added normal keypad-lock behaviour to both FM overlays. Holding F toggles the
  resident lock, locked keys are ignored, and the resident F/lock indicators
  remain synchronized rather than being redrawn privately by the app.
- Reduced FM VFO's overlay-RAM state by compiling Memory-only name-editor data
  only into FM Memory. Both applications still preserve all existing FM
  settings, names and 48 saved stations.
- **Reinstall both `FMVFO.app` and `FMMemory.app`** to receive these changes.
  Installing only one leaves the paired FM interface at mixed versions.

### Messenger, HEARD and status/audio feedback

- When AUTO CHECK cannot transmit because of No FSK, frequency lock, modulation,
  configuration or battery policy, it now behaves like manual SEND PING: AUTO
  CHECK is cancelled and the same visible TX-blocked notice is shown. A blocked
  background attempt brings HEARD forward so the reason cannot expire unseen.
- The TX-blocked warning now plays immediately rather than being queued until a
  later key press. Its new restrained negative alert is a 650 Hz short/long
  `dit, diit`, clearly different from PONG/ACK and new-message sounds.
- Replaced the Power Save text with the requested compact 9x7 `Zz` symbol and
  refreshed the 11x7 unread-message envelope, 10x7 AUTO CHECK chain link, No
  FSK and No Roger marks from the supplied pixel references. Status-bar symbols
  are top-aligned with the existing resident icons.
- Kept AUTO CHECK and unread-message state independent: the chain link still
  reports the most recent automatic PING result while the envelope is driven
  only by unread Inbox messages.

### Applications and reliability

- Updated the APRS DIGI source to **0.2-gogu**. It now reads the shared APRS
  profile/callsign configured by APRS Edit through the bounded config proxy and
  no longer stores a conflicting private one-byte mode. APRS DIGI is not one of
  the three overlay binaries bundled with this release.
- Updated the CHIRP module's driver, variant and firmware-comparison identifiers
  to 3.6.0. Its channel/settings schema is unchanged from the 3.3.5 module.
- Saved 520 bytes of resident RAM without reducing the 4 KiB runtime stack or
  4 KiB overlay workspace: UART and USB share one synchronous decoded-command
  staging buffer (256 bytes), the full-speed USB endpoint buffer is one packet
  instead of two (64 bytes saved), and RF Log Lite's guarded 200-byte entry
  array occupies the otherwise unused gap before the fixed overlay anchor.
  UART and USB RX rings remain independent.
- Preserved RF Log Lite's 20-entry behaviour, CHIRP/K5Viewer USB operation,
  multiboot workspace isolation and all normal radio functions. Host regression
  tests pass under AddressSanitizer and UndefinedBehaviorSanitizer for the font
  dictionary/framebuffer, USB, Messenger protocol/store and HEARD layout.

### Compatibility, release files and build information

- `Search.app` remains **1.5-gogu** and is byte-for-byte identical to the 3.3.5
  release (`SHA-256 acda9da...5753`). It is supplied as the requested Scan/Search
  package for convenience and does not need to be reinstalled if already present.
- `FMVFO.app` and `FMMemory.app` changed and should be reinstalled together.
- Old custom GOGUFW binaries made for the pre-3.3.1 experimental API 4–9 layout
  remain incompatible. Official API-3 apps made for GOGUFW 3.3.1 and later are
  still compatible because official API 4 only appends services.
- Firmware: `GOGUFW-v3.6.0.bin`
- Multiboot firmware: `GOGUFW-v3.6.0-multiboot.bin`
- CHIRP module: `Gogufw_3.6.0_chirp_module.py`
- Overlay packages: `Search.zip`, `FMVFO.zip`, `FMMemory.zip` and the combined
  `Apps.zip` containing those three applications.
- Final published image: **120,028 / 120,832 bytes** (804 bytes free), including
  the 920-byte multiboot load image. Linked code/data uses 119,108 bytes.
- RAM with the enforced stack reservation: **15,840 / 16,384 bytes** (544 bytes
  free); the 4,096-byte runtime stack and multiboot RAM-stub isolation checks pass.

## GOGUFW 3.3.5 — 2026-11-01

- Replaced the generic new-message double beep with the measured timing of the
  requested classic Nokia alert: four equal 932 Hz, 200 ms notes in two close
  pairs, with an approximately 735 ms pause between the pairs. ACK packets no
  longer enter the new-message alert path and now use the same short 500 Hz
  confirmation chirp as a manual PONG. Both remain controlled by `MsgBeep`.
- Extended HEARD with a MENU containing manual **SEND PING** and background
  **AUTO CHECK** choices for OFF, 30 seconds, 1 minute, 5 minutes and 10 minutes.
  Automatic replies update HEARD silently; each unanswered check produces one
  restrained 450-to-320 Hz descending alert directly from the background tick
  instead of accumulating until a key is pressed. This is distinct from the
  positive manual-PONG chirp and the new-message alert. Checks continue
  on every normal firmware screen and defer only while voice TX/RX or scanning
  owns the RF path.
- Added a chain-link AUTO CHECK result indicator using the otherwise
  empty VOX slot. Selecting an interval sends the first PING immediately and
  leaves the result slot blank until it completes: the link stays fixed after
  a PONG and blinks at one-second intervals after an unanswered 12-second
  window. Later checks retain the previous completed result until the new
  result is known. The real VOX icon has priority whenever VOX is enabled, and
  the Messenger envelope, F/key-lock, mute/backlight and battery areas remain
  unchanged.
- Decoupled the Messenger envelope from AUTO CHECK. It now follows only the
  Inbox unread flags and refreshes immediately when the final unread message is
  opened or deleted.
- Made private overlay tuning explicitly end resident RX state and pending
  dual-watch activity before taking ownership of the radio, preventing a late
  resident squelch event from pulling an active overlay back to the main screen.
- Recalibrate the VFO Spectrum scale and trigger after `1`/`7` scan-step
  changes. This prevents ordinary traces from falling below the graph when the
  BK4819 scan filter switches between the 15 kHz-and-up and sub-15 kHz paths.
- Apply the same recalibration after `0` switches between FM, AM and USB, so a
  previous modulation's noise floor cannot hide the new trace.
- There is no overlay ABI/API change in 3.3.5. Applications built for the
  official F4HWN 6.3.0 ABI 1 / API 3 contract used by GOGUFW 3.3.1 and 3.3.2
  remain compatible; a firmware-only update is supported.
- `FMVFO.app`, `FMMemory.app` and `Search.app` are included again for
  convenience but are unchanged from 3.3.2. If they are already installed,
  they do not need to be reinstalled; updating only the firmware is sufficient.
- Firmware: `GOGUFW-v3.3.5.bin`
- Multiboot firmware: `GOGUFW-v3.3.5-multiboot.bin`
- CHIRP module: `Gogufw_3.3.5_chirp_module.py`
- Final published image: 118,992 / 120,832 bytes (1,840 bytes free), including
  the 920-byte multiboot load image. Linked firmware code/data uses 118,072
  bytes; RAM usage is 16,360 / 16,384 bytes, and multiboot RAM-stub isolation
  checks pass.

## GOGUFW 3.3.2 — 2026-10-26

- Ported the insertion-style text editor from Messenger PR #14 to every
  resident text-entry screen: Messenger Compose, channel name, Messenger
  callsign and FM channel name. UP/DOWN (LEFT/RIGHT on UV-K1) moves a visible
  caret, insertion and backspace work in the middle of text, and `0` inserts a
  space immediately. Input modes now display as `ABC`, `abc` and `123`. The
  caret stays under a multi-tap character until it is committed. Thanks to
  [@booqoffsky](https://github.com/booqoffsky) for proposing and implementing
  the original interaction improvements in
  [PR #14](https://github.com/Gogu-Qs/GOGUFW-UV-K1-Messenger/pull/14).
- Applied immediate space insertion to APRS Edit and moved FM Memory name entry
  onto the same resident editor through the append-only GOGU extension level 2.
  The new FM Memory declares its capability so older firmware rejects it
  cleanly instead of attempting to call an unavailable service.
- Preserved the navigation-layout setting across power cycles in non-RescueOps
  builds and made Reset All clear both the navigation and key-lock bits.
- Fixed the Spectrum graph in both VFO and Memory modes so weak traces remain
  visible above the bottom axis. Initial scaling now also considers the weakest
  sample in the completed sweep, making the scale easier to recover on mixed
  or quiet channel ranges.
- Renamed the assignable side-key action from `PTT` to `PTT MODE` in the
  firmware and CHIRP module. Its behavior is unchanged: it switches the SetPTT
  setting between Classic and OnePush; it is not a transmit command.
- There is no breaking overlay ABI/API compatibility change in this release. Existing
  GOGUFW 3.3.1 applications remain compatible and do not need to be reinstalled;
  users may update only the firmware. Refreshed FM Memory/APRS Edit builds are
  optional and only carry the new text-entry behavior.
- Firmware: `GOGUFW-v3.3.2.bin`
- Multiboot firmware: `GOGUFW-v3.3.2-multiboot.bin`
- Optional refreshed overlays: `FMMemory.app`, `APRSEdit.app`
- CHIRP module: `Gogufw_3.3.2_chirp_module.py`
- Final Flash image: 117,864 / 120,832 bytes (2,968 bytes free), including the
  920-byte multiboot RAM-stub load image; isolation checks pass.

## GOGUFW 3.3.1 — 2026-10-25

### Breaking overlay API change

- Replaced GOGUFW's experimental public API levels 4–9 with the exact F4HWN
  6.3.0 ABI 1 / API 3 prefix. The official layout now includes number helpers,
  direct RX-audio capture, 48 MHz timing, app hand-off, quiet TX preparation,
  USB serial, paced LCD output and deferred VFO staging.
- Moved GOGU-only services into the separately versioned `APP_CAP_GOGU_EXT`
  table discovered through the official API-2 asset service. This leaves room
  for future F4HWN API levels without forcing another rewrite of every GOGU app.
- **Old GOGUFW overlay binaries built for experimental API levels 4–9 do not
  work with 3.3.1.** The loader deliberately reports them as incompatible.
  Reinstall `Search.app`, `FMVFO.app` and `FMMemory.app` from this release after
  flashing the firmware. Other custom GOGU apps also require their API-3 builds.

### Firmware and radio fixes

- Ported F4HWN 6.3.0 application services and added the serial capability used
  by the official KISS TNC app. KISS temporarily owns USB while running, then
  cleanly resynchronizes K5Viewer; CHIRP and Live Viewer remain available after
  exit. KISS starts on the frequency saved by APRS Edit/APRS TX and falls back
  to 144.800 MHz when the shared profile is absent or invalid.
- Fixed range scanning stopping on a detected carrier without opening audio
  when Messenger was enabled. The normal scan state machine now continues
  independently while Messenger still receives its radio interrupts.
- Compared the normal analog receive path with F4HWN 6.3.0. Restored the
  missing RX expander/TX compressor setup and limited the AM weak-signal filter
  behavior to AM instead of forcing it on normal FM channels. The upstream
  CTCSS/DCS found/lost and squelch state machine is retained.
- Restored GOGUFW's compact 20-entry RAM-only RF Log Lite. Removed the larger
  F4HWN RX/TX log, its external-Flash history and its UV Studio export protocol;
  generic K5Viewer/Live Viewer screen capture and CHIRP USB handling stay.
- Removed the resident SysInfo menu screen because diagnostics are supplied by
  `SystemInfo.app`. Its current stack value now follows the real stack pointer,
  and its minimum value uses a boot-time high-water pattern rather than the old
  fixed `_estack - _ebss` calculation.
- Preserved the 48-slot F4HWN 6.3.0 Labs identity used by UV Studio. APRS Edit
  and APRS RX use catalog-matching version metadata to avoid false warnings.
- Added ACARS RX fixed at 131.725 MHz and APRS-profile tuning for KISS TNC in
  source; the public release assets below remain limited to the requested core
  firmware, Search and paired Broadcast FM apps.

### Release files and build information

- Firmware: `GOGUFW-v3.3.1.bin`
- Multiboot firmware: `GOGUFW-v3.3.1-multiboot.bin`
- Required overlay updates: `Search.app`, `FMVFO.app`, `FMMemory.app`
- CHIRP module: `Gogufw_3.3.1_chirp_module.py`
- Final Flash image: 117,236 / 120,832 bytes (3,596 bytes free), including
  the 920-byte multiboot RAM-stub load image omitted by the linker region total
- RAM/linker reservation: 16,360 / 16,384 bytes; 4,096-byte runtime stack
  reservation retained and multiboot RAM-stub isolation verified

## GOGUFW 3.2.0 — 2026-10-21

- Rebuilt Broadcast FM as two paired overlays, `FMVFO.app` and
  `FMMemory.app`. Both are required. F+0 still opens the last-used FM mode and
  EXIT/F+0 returns to the exact radio screen and VFO/MR state that launched it.
- Preserved all GOGUFW FM features and visuals: four bands, manual and automatic
  scan, 48 named memories, save/delete, name editor and Live RSSI. Existing FM
  storage addresses and formats are unchanged.
- Fixed the held-3 hand-off leak between FM Memory and VFO, RSSI initialization
  after launch/mode change/RX resume, scan continuation, menu and Ch Save key
  routing, empty-band selection and the name editor's `*:B`/`*:b`/`*:2` label.
- During selected-channel RX, FM yields to the main screen and radio audio, then
  restores the same FM mode and tuning five seconds after RX ends. EXIT remains
  usable during continuous RX.
- Fixed missed squelch-close recovery on modal screens, preventing RX and audio
  from remaining latched while browsing Apps or editing FM data.
- Removed the resident FM UI/state machine and replaced the 768-byte FM-name
  staging table with a safe single deferred record. Firmware Flash use is
  114,020 / 120,832 bytes, saving 5,888 bytes versus 3.1.1.
- Enforced a 4 KiB minimum runtime stack at link time. The final image has a
  4,148-byte stack gap, restoring APRS RX operation and preventing silent stack
  overlap from future resident-RAM growth.
- Restored the per-channel Scrambler and Compander firmware controls.
- Added the matching `Gogufw_3.2.0_chirp_module.py`. It retains the 3.1.1
  FrozenMemory/invalid-value regression fix and exposes Scrambler, Compander,
  No FSK TX and No Roger using the unchanged EEPROM fields.
- Published Search v1.5 with the release. Its Frequency and Tone status/result
  rows are vertically centred between the dotted separators; install it to
  enable the F+4 and F+STAR shortcuts.

### Build information

- Firmware: `f4hwn.gogufw.v3.2.0.bin`
- Multiboot image: 114,940 bytes (5,892 bytes free)
- Firmware Flash before multiboot stub: 114,020 / 120,832 bytes (6,812 bytes free)
- Runtime stack gap: 4,148 bytes (4,096-byte minimum enforced)
- FM VFO overlay: 4,092 / 4,096 bytes
- FM Memory overlay: 4,072 / 4,096 bytes
- Search overlay: 3,060 / 4,096 bytes

## GOGUFW 3.1.1 — 2026-10-17

- Removed Rescue Ops and the 1750 Hz call tone from the Fusion build, retained Screenshot support, and switched LTO to a single optimization partition for lower Flash usage without changing runtime features.
- Fixed Full Watch VFO/MR switching while priority channel C or D is selected. V/M now changes the selected C/D object's temporary mode in place without jumping to or modifying its physical A/B host; A/B/C/D navigation preserves that mode until the priority channel is reloaded.
- Reclaimed 576 bytes of overlay-app runtime stack without removing firmware features by allocating Spectrum's channel bitmap, RSSI history and peak-hold arrays only while Spectrum owns the foreground. This fixes APRS RX launch failure in both the bundled and original Armel packages while leaving Spectrum's own effective memory budget unchanged.
- Fixed overlay launch preparation and cleanup retaining an oversized live stack frame while an app was running. The safe split-phase launcher leaves only a 40-byte dispatcher frame alive and never moves the stack over suspended caller data.
- Apps re-arm the backlight when closing, and settings loading repairs a persisted invalid `BLMax=0` to 10.
- Restricted the middle-row pre-RSSI cleanup to Full Watch. Triple/Quad Watch still clears its center indicator before drawing the RSSI meter, while Main Only RX no longer erases unrelated middle-screen content when its RSSI meter is drawn on the lower row.
- Verified the late F4HWN erased packed-settings-byte correction is already present in GOGUFW. Erased FM/AM audio-profile data is stored separately and already falls back safely to profile 0, so no audio profile is removed or loaded from an erased value.
- Renamed the Messenger `MsgCsg` menu item to `CllSgn` and moved it to the end of the Messenger settings immediately before `RngRsp`. Compatible APRS TX and Beacon apps now use this shared station callsign, falling back to the unchanged Power On Message only when `CllSgn` is empty or invalid.
- Updated firmware and CHIRP version identifiers to 3.1.1.
- Restored the complete deferred Broadcast FM overlay bridge when the resident FM radio is enabled. Armel's original Broadcast FM app now receives real BK1080/state/save callbacks; GOGUFW's resident FM names, live-RSSI interface and Messenger return flow remain unchanged.
- Added the bounded configuration-proxy capability used by current Armel APRS Edit/TX packages, extended it for GOGUFW's 122-byte APRS profile, and added saved-screen persistence for current SSTV packages.
- Corrected overlay shortcut parsing for current single-ID headers. GOGUFW Search's combined ID still owns F+4/F+STAR regardless of slot order, while unrelated IDs can no longer be mistaken for multiple bit-mask shortcuts.
- Verified the archived Armel v6.1.0 and v6.2.0 app sets against the final loader headers, VMA, CRCs and capability mask. Beam remains intentionally unsupported because its dedicated resident FSK bridge is disabled; all other archived apps validate with their required services.
- Ported the applicable F4HWN 6.2.0 reliability fixes: the automatic keypad-lock countdown is now wide enough for every menu duration, S-meter band 1/2 corrections are preserved on settings saves and repaired after the historical zeroing bug, and the K1 battery entry is correctly labelled 1400 mAh.
- Expanded the external-Flash app region from 16 to 48 slots. Empty slots remain hidden; held UP/DOWN repeats through long lists, and `*` toggles the right column between code size and app version. The loader, UART/USB management and config-proxy lookup all use the same 48-slot limit.
- Fixed UV Studio still reporting `16 of 16 slots used`: the host-only UART identity now advertises the compatible F4HWN 6.2 baseline first, allowing UV Studio to select its 48-slot layout. The radio UI and SysInfo continue to show GOGUFW 3.1.1.
- Suppressed the false main-channel RX indication caused by a manual Broadcast FM retune on frequency-sensitive VFO combinations such as 439.400 MHz. The guard follows the BK4829 squelch latch instead of expiring while its stale open event is still active, with a bounded timeout for a real carrier.

Only the firmware image and matching CHIRP module are published as 3.1.1 release assets. Personal GOGUFW-modified overlay-app packages are not included.

### Build information

- Firmware: `f4hwn.gogufw.v3.1.1.bin`
- Multiboot image: 120,828 bytes
- Firmware Flash: 119,908 / 120,832 bytes (924 bytes free before the 920-byte multiboot stub; 4 bytes free in the final image)
- RAM: 13,288 / 16,384 bytes (3,096 bytes free after the linker reservation; the overlay launcher's live frame while app code runs is reduced from 224 to 40 bytes without moving the stack)

## GOGUFW 3.1.0 — 2026-10-10

- Ported Full Watch from F4HWN 6.1.0, including Full RX/Main TX modes, priority-channel rotation and Triple/Quad Watch display.
- Prevented the Full Watch middle-line indicator from overlapping the `UNLOCK KEYBOARD` notice; it is hidden for the notice duration and restored automatically.
- Removed Survival Mode and disabled Action Picker in the Fusion firmware profile.
- Merged Range Check into the HEARD screen. `WAIT` is drawn at the one-pixel left inset before PING transmission starts; existing MSG/ACK/PNG/PON rows remain visible, and PONG responders move to the top with evenly grouped voltage and RSSI details.
- Restored F4HWN 6.1.0's original Full Watch foreground/background pointer swap. A promoted RX channel remains visible, the displaced foreground stays in the rotation, and the normal cycle resumes after RX.
- Full Watch background-channel Messenger TEXT/PING RX now promotes only after a valid packet is decoded; ACK/PONG uses the promoted channel's actual RX/TX configuration and the normal Full Watch cycle resumes afterward.
- Fixed automatic ACK transmission from a promoted Full Watch priority channel: the ACK path now selects the actual promoted `VFO_Info` target rather than treating its shared A/B index as the physical foreground VFO, and restores the locked RX target after TX.
- Fixed manual PTT after a background message promotion in Full RX/Respond: Messenger voice-path cleanup now preserves the active received channel, while Full RX/Main TX continues to use the configured main TX VFO.
- Extended the A/B action in Full RX/Respond to cycle through every transmit-capable watched target (`A`, `B`, priority 1 and priority 2). Invalid or duplicate priority entries are skipped; Main TX/Full RX keeps its fixed-main-TX behavior.
- Extended the same watched-target selection to Main TX/Full RX; after a manual A/B action the displayed watched target becomes the PTT target, while automatic Full Watch reception keeps the configured main-TX behavior. Menu edits follow the displayed virtual priority VFO instead of silently editing physical B.
- Restored the overlay system-information capability and fixed the append-only app API layout. SystemInfo now receives the v6.1-compatible resident metadata, battery, storage and stack services.
- Cleared the middle display line immediately before drawing the RX RSSI meter, eliminating the first-frame overlap with the Triple/Quad Watch indicator.
- Updated the armed F-key status icon to the F4HWN 6.1.0 bitmap.
- Quad Watch battery saving now completes the full four-channel receive cycle before sleeping. Range Check explicitly releases its RF lock on EXIT/timeout, Full Watch restarts with a fresh 100 ms dwell after any Messenger lock, and an idle channel change can re-arm the Messenger sidecar in the same 10 ms pass. Long ACK/PONG waits intentionally continue to hold scanning.
- Integrated the applicable late F4HWN fixes: erased battery-calibration protection, the BK4829 134.4 Hz DCS tail-enable bit, Full Watch navigation after a priority swap, compact Cortex-M0+ signed division, packed small fonts, and centralized byte-setting menu descriptors.
- Confirmed that the scan-start priority-swap reset, selected-TX/current-VFO synchronization, packed large font, and overlay external-Flash asset API v2 were already present in GOGUFW and retained them unchanged.
- FM Radio now releases its audio path while Messenger handles an incoming or outgoing FSK frame, then restores the FM tuner, audio route and FM screen after ACK/PONG processing completes.
- Removed the analog voice Scrambler from the firmware configuration, radio UI and matching CHIRP controls; the legacy EEPROM byte is cleared and retained only for layout compatibility.
- Removed Compander from the Fusion UI and runtime. The legacy EEPROM field remains only to preserve storage compatibility.
- Removed Spectrum's VFO `AUTO` mode; VFO Spectrum now starts with one calibration pass and continues in manual mode.
- Centralized Full Watch target resolution in `RADIO_SelectVfos()`. Messenger, Search Tone, Spectrum, normal PTT, CALLTX and channel-menu edits now follow the actually displayed A/B/C/D target instead of a stale physical A/B slot.
- Added an exact physical-channel RF lock for Messenger. Background TEXT/PING replies remain on the channel that received the packet through the complete ACK/PONG exchange, then release the lock and resume Full Watch with a fresh 100 ms dwell.
- Added a 250 ms post-carrier Messenger receive hold so Triple/Quad Watch does not rotate away during the intentional gap between a WAKE frame and its TEXT/PING frame. ACK/PONG reception uses the same stable target.
- Messenger Compose, Inbox Read, Sent Read and HEARD now show `TO:` plus the selected memory name or VFO frequency, so send, reply, resend and Range Check destinations are visible.
- Fixed Search under Full Watch: opening the overlay no longer stalls the radio, and Frequency/Tone Search starts from the displayed A/B/C/D channel even after repeated watch rotations. The corrected app is released as `Search-v1.2-gogu.zip` and requires this firmware's corrected append-only API layout.
- Fixed the overlay API layout so optional resident SysInfo fields no longer shift later API entries between builds. This restores APRS Edit launch/config access and preserves compatibility for API-level 2/3 apps. The corrected APRS editor is released as `APRSEdit-message-only-v1.1-gogu.zip`.
- Added API level 4's temporary private-frequency service. The bundled custom APRS RX/TX app sources use it to start on 144.800 MHz and restore the user's A/B/C/D target on exit; unchanged upstream Armel APRS apps continue to use the selected radio channel.
- Updated firmware and CHIRP version identifiers to 3.1.0.

### Build information

- Firmware: `f4hwn.gogufw.v3.1.0.bin`
- Multiboot image: 120,636 bytes
- Firmware Flash: 119,712 / 120,832 bytes (1,120 bytes free before the 924-byte multiboot stub; 196 bytes free in the final image)
- RAM: 13,744 / 16,384 bytes (2,640 bytes free)

## GOGUFW 2.3.3 — 2026-09-30

This release contains the changes made since GOGUFW 2.3.1. Version 2.3.2 was an internal development version and was not published as a stable release.

### FM radio and CHIRP

- Fixed FM memories created with CHIRP not appearing in FM memory mode after **Reset All** or on a fresh installation. The matching 2.3.3 CHIRP module now initializes an erased or inconsistent FM selected-frequency, selected-channel and band state from the uploaded FM memories while preserving a valid existing state.
- Fixed empty FM station-name fields being difficult or impossible to edit in CHIRP by disabling automatic space padding in the editor and applying the required flash padding only when saving.
- Preserved an already-valid FM-name header instead of reinitializing it for every edited name.
- During FM VFO scanning, the RSSI area continues to show five dashes while the tuner is stepping, then samples the found station at least once. With **LIVE RSSI** enabled, the meter continues to update while stopped on that station.
- Aligned the FM RSSI meter and `LIVE` label at the same one-pixel left inset.
- Corrected the right alignment of the `108.0` FM scale label.

### Keys and audio feedback

- Fixed locked **MENU** handling: the `UNLOCK KEYBOARD` notice now appears on the initial press, and holding MENU can no longer execute its assigned long-press action while the keypad is locked.
- Removed the duplicate optional beep that occurred when opening Messenger with **F + MENU**.
- On FM Radio, Messenger Home and HEARD/idle Range Check, **EXIT** now clears an active **F** state first; a second EXIT leaves the screen.

### Interface

- Matched the `TX BLOCKED` title typography and popup alignment to the `UNLOCK KEYBOARD` notice while retaining the smaller reason text.
- Vertically centred empty-state text in HEARD, Range Check, Inbox, Sent and Drafts.
- Moved the FSK icon one pixel left and the Roger icon one pixel right to improve spacing on the main radio screen.
- Inset custom-screen header counters, channel numbers, editor mode indicators and delivery markers by one pixel and aligned their baseline with the centred title.

### Radio compatibility

- Corrected BK4829 Scrambler enable/disable handling to match the known-good Sonic implementation and avoid modifying register `0x2B` unnecessarily.
- Messenger framing, message IDs, wake-preamble policy, ACK/retry behavior, ping/pong format and persistent Messenger data layout are unchanged from 2.3.1.

### Release files

- Firmware: `f4hwn.gogufw.v2.3.3.bin`
- CHIRP module: `Gogufw_2.3.3_chirp_module.py`
- Multiboot image size: 119,996 / 120,832 bytes (836 bytes free)
- Firmware FLASH usage: 119,076 / 120,832 bytes
- RAM usage: 13,520 / 16,384 bytes
