# GOGUFW Broadcast FM overlays

Broadcast FM is split into two paired overlay apps because the complete GOGUFW
VFO, memory, channel-name editor and matching UI cannot fit safely in one 4 KiB
overlay. Install both `FMVFO.app` and `FMMemory.app`.

- `FM VFO`: frequency entry, tuning, manual/automatic scan and saving to any of
  48 FM memories.
- `FM Memory`: 48-memory navigation, channel names, deletion and scanning.
- `F+3` switches between the two apps through a deferred overlay hand-off. The
  last mode and frequency/channel are retained. Without FM Memory in the radio,
  FM VFO stays open on `F+3` and at the end of an auto scan.
- `MENU` opens the GOGUFW menu (FM VFO: SAVE first, then Live RSSI; FM
  Memory: Live RSSI, CH-NAME, CH-DEL). The open menu is modal: only UP/DOWN,
  MENU and EXIT act. `F+1` changes band, `STAR` scans, `F+STAR` starts auto
  scan after confirmation (during a scan it stops the scan), and `EXIT`
  closes. Behind the menu, Ch Save, Live RSSI or the auto-scan question a long
  press does nothing except long `0` (quit).
- The normal main-screen `F+0` shortcut opens FM. Inside FM, `F+0` or `EXIT`
  returns to the screen and VFO/MR state that launched it.
- Selected-channel RX temporarily suspends FM and shows the normal radio screen. On a
  channel with CTCSS/DCS, only a signal with the right tone does. In CROSS BAND, it is
  the channel of the VFO that receives.
  Five seconds after RX ends, the same FM mode, band and frequency resume. Only a
  scan that is stepping keeps the radio out: one that has stopped on a station
  gives way like normal listening.
- During that RX and those five seconds, PTT closes FM like EXIT. That press never
  transmits, the next one does. With the keypad locked (hold `F`) PTT does nothing,
  whatever `SetLck` says, and only EXIT closes.
- A held shortcut key is released before a chained FM mode accepts input, so
  `F+3` cannot enter digit 3 or jump to channel 3 in the destination mode.
- Manual VFO scan remains in scan mode when a station is found: UP/DOWN resumes
  scanning in either direction and EXIT returns to normal VFO operation.
- At a found station, MENU opens the FM menu and UP/DOWN changes its selection;
  scan navigation resumes only after the menu is closed.
- Inside Ch Save, UP/DOWN and two-digit entry select the destination memory even
  when the frequency came from manual scan; EXIT cancels Ch Save first.
- Ch Save opens on the memory that already holds the frequency, else the first
  empty memory, else CH-01. An occupied memory shows `05 - NAME`, or
  `05 - 101.5` without a name; `CH-05` means empty. Saving the same frequency
  again changes nothing and keeps the name; a new station gets a blank name
  (shown as CH-nn), which never needs an erase of the names sector. With one digit
  typed, any key other than a digit only drops it: MENU writes to the memory on
  the screen, never to another.
- The VFO header reads `VFO CH05` when the tuned frequency is stored. `F+3`
  stays in the VFO when the band has no memory.
- In FM VFO, MENU, MENU opens Ch Save and a third MENU stores.
- Auto scan goes once from the bottom to the top of the selected band: UP/DOWN and
  `F+1` do nothing during it. If it finds no station, FM VFO opens.
- Any key other than a digit or EXIT, and any F+key or long press, drops a
  half-typed frequency or channel.
- Memory band selection skips bands without saved stations instead of silently
  switching to VFO mode.

Every pass of the app's main loop lasts 50 ms, plus the drawing: the resident radio
service counts passes to time its guard against a false opening of the squelch.
The signal bars are read 250 ms after each tuning, when the BK1080 has settled.

Only the BK1080 driver and the persistence bridge remain resident. FM settings,
the 48-channel table and the existing station-name sector keep their original
addresses and formats.
