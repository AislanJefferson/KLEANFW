#!/usr/bin/env python3
# Copyright 2026 AislanJefferson
# https://github.com/AislanJefferson/KLEANFW
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""Run the Spectrum foreground loop and main-screen handoff under ASan/UBSan."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
os.chdir(ROOT)
includes = ['App', 'App/app', 'Core/Inc', 'Drivers/PY32F071_HAL_Driver/Inc',
            'Drivers/CMSIS/Include', 'Drivers/CMSIS/Device/PY32F071/Include']
features = ['FEAT_F4HWN', 'FEAT_F4HWN_SPECTRUM', 'FEAT_F4HWN_NARROWER',
            'FEAT_F4HWN_FULL_WATCH', 'FEAT_F4HWN_AUDIO', 'WIDE_RX', 'SPECTRUM',
            'RSSI_BAR', 'SCAN_RANGES', 'UART', 'GOGUFW_SCRAMBLER', 'KEEP_MEM_NAME',
            'COPY_CHAN_TO_VFO']
flags = ['-std=gnu11', '-funsigned-char', '-Wno-c23-extensions', '-DSQL_TONE=550',
         '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
         '-fno-omit-frame-pointer', '-ffunction-sections',
         '-fdata-sections', '-Wl,--gc-sections', '-Wl,--wrap=RADIO_SetupRegisters',
         '-Wno-int-to-pointer-cast', '-Wno-pointer-to-int-cast', '-Wno-unknown-attributes',
         '-DPY32F071x8', '-DPRINTF_INCLUDE_CONFIG_H']
sources = ['tools/tests/spectrum_test.c', 'App/app/main.c', 'App/app/common.c',
           'App/app/chFrScanner.c', 'App/radio.c', 'App/settings.c', 'App/misc.c',
           'App/frequencies.c', 'App/dcs.c', 'App/ui/helper.c', 'App/ui/inputbox.c', 'App/ui/main.c',
           'App/bitmaps.c', 'App/font.c', 'App/external/printf/printf.c']

with tempfile.TemporaryDirectory(prefix='kleanfw-spectrum-') as tmp:
    # Run the same save/reconfigure block as a released F+5. Keep unrelated
    # ProcessKey dispatchers (TX, menu, etc.) out of the host hardware mock.
    action = Path('App/app/action.c').read_text()
    app = Path('App/app/app.c').read_text()
    start = app.index('    if (gRequestSaveVFO) {', app.index('\nSkip:'))
    end = app.index('    if (gFlagRefreshSetting)', start)
    handoff = Path(tmp) / 'handoff.c'
    step_and_watch = app.index('uint32_t APP_SetFreqByStepAndLimits(')
    handoff.write_text(app[:app.index('static void ProcessKey(')]
                       + app[step_and_watch:app.index('static void DualwatchAlternate(', step_and_watch)]
                       + action[action.index('void ACTION_Update('):action.index('void ACTION_Mute(')]
                       + 'void finish_key(void) {\n'
                       '    const bool bKeyPressed = false, bKeyHeld = false;\n'
                       + app[start:end] + '}\n')
    for variant in ([], ['-DENABLE_BYP_RAW_DEMODULATORS']):
        print('Testing Spectrum with BYP/RAW' if variant else 'Testing Spectrum', flush=True)
        exe = Path(tmp) / 'spectrum'
        subprocess.run([os.environ.get('HOST_CC', 'clang'), *flags,
                        *['-I' + p for p in includes], *['-DENABLE_' + f for f in features],
                        *variant, *sources, str(handoff), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True, timeout=90)
