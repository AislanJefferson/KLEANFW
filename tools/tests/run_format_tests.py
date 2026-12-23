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
#     Unless required by applicable law or agreed to in writing, software
#     distributed under the License is distributed on an "AS IS" BASIS,
#     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
#     See the License for the specific language governing permissions and
#     limitations under the License.
"""Compare the firmware's compact sprintf() with the full printf library.

Takes every format of sprintf() and snprintf() from the firmware sources,
refuses one that App/helper/format.c does not support, then runs both versions
on all of them with random arguments. Needs a host compiler (clang, or HOST_CC).

  tools/tests/run_format_tests.py
"""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
STRING = r'"((?:[^"\\]|\\.)*)"'
CONVERSION = re.compile(r'%([-0 ]*)(\*|\d+)?(\.(?:\*|\d+)?)?([a-zA-Z%])')
# Not used today, but supported.
EXTRA = ['%-4u|', '%4X', '%-8d|', '%o', '% d', '%09d', '%5c|', '%-5c|', '%10.4s|', '%-*s|', '%*d', '%.s|']


def sources():
    for pattern in ('*.c', '*.h'):
        for path in sorted((ROOT / 'App').rglob(pattern)):
            parts = path.relative_to(ROOT / 'App').parts
            if parts[0] == 'external' or (parts[0] == 'apps' and len(parts) > 2):
                continue            # third-party code, and the overlay apps' own
            text = path.read_text(errors='replace')
            text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m[0]), text, flags=re.S)
            yield path.relative_to(ROOT), re.sub(r'//[^\n]*', '', text)


def calls(text):
    """The arguments of each sprintf()/snprintf() call, with its line."""
    for m in re.finditer(r'\b(s|sn)printf\s*\(', text):
        i, depth, args, start = m.end(), 1, [], m.end()
        while depth:
            quoted = re.compile(STRING + r"|'(?:[^'\\]|\\.)*'").match(text, i)
            if quoted:
                i = quoted.end()
                continue
            c = text[i]
            if c in '([{':
                depth += 1
            elif c in ')]}':
                depth -= 1
            if (c == ',' and depth == 1) or not depth:
                args.append(text[start:i].strip())
                start = i + 1
            i += 1
        yield args[1 if m[1] == 's' else 2:], text.count('\n', 0, m.start()) + 1


def formats():
    found = {}
    for path, text in sources():
        for args, line in calls(text):
            if not args:
                continue                                        # a declaration or a macro
            literals = re.findall(STRING, args[0])
            rest = re.sub(STRING, '', args[0]).strip()
            if literals and not rest:
                literals = [''.join(literals)]                  # "a" "b"
            # A table of plain names can be a format too: none may hold a '%'.
            for name in re.findall(r'\b[A-Za-z_]\w*\b', rest):
                table = re.search(r'\bchar\b[^;=]*\b' + name + r'\s*\[[^=;]*=\s*\{(.*?)\};', text, re.S)
                if table:
                    if '%' in table[1]:
                        sys.exit(f'{path}:{line}: {name} is used as a format and holds a %')
                    literals.append('')
            if not literals:
                sys.exit(f'{path}:{line}: cannot tell which format is used: {args[0]}')
            for literal in literals:
                found.setdefault(literal, f'{path}:{line}')
    return found


def arguments(fmt, where):
    kinds, end = '', 0
    for m in CONVERSION.finditer(fmt):
        if '%' in fmt[end:m.start()]:
            break
        end = m.end()
        flags, width, precision, kind = m.groups()
        if kind == '%':
            continue
        if kind not in 'duXocs' or (precision and kind != 's'):
            sys.exit(f'{where}: App/helper/format.c does not support {m[0]!r}')
        if '0' in flags and width not in (None, '*') and int(width) > 15:
            sys.exit(f'{where}: zero padding stops at 15 characters: {m[0]!r}')
        kinds += ('w' if width == '*' else '') + ('p' if precision == '.*' else '')
        kinds += kind if kind in 'sc' else 'i'
    if '%' in fmt[end:]:
        sys.exit(f'{where}: App/helper/format.c does not support a conversion of "{fmt}"')
    return kinds


def main():
    if len(sys.argv) > 1:
        print(__doc__.strip())
        return 0 if sys.argv[1] in ('-h', '--help') else 2
    found = formats()
    if len(found) < 100:
        sys.exit(f'only {len(found)} formats found in App/: the extraction is broken')
    found.update((f, 'EXTRA') for f in EXTRA)
    cc = os.environ.get('HOST_CC', 'clang')
    with tempfile.TemporaryDirectory(prefix='kleanfw-format-') as tmp:
        tmp = Path(tmp)
        (tmp / 'formats.inc').write_text(''.join(f'{{"{f}", "{arguments(f, w)}"}},\n' for f, w in found.items()))
        # The library converts through long, which has 32 bits in the radio.
        library = (ROOT / 'App/external/printf/printf.c').read_text()
        (tmp / 'library.c').write_text(re.sub(r'\blong\b', 'int', library))
        flags = ['-std=c11', '-g', '-O1', '-D_GNU_SOURCE', f'-I{ROOT}/App', f'-I{ROOT}/App/external/printf', f'-I{tmp}']
        renamed = ['-DPRINTF_INCLUDE_CONFIG_H', '-fwrapv', '-w'] + [
            f'-D{n}_=library_{n}' for n in ('vsnprintf', 'sprintf', 'snprintf', 'printf', 'vprintf')]
        strict = ['-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-fno-sanitize-recover=all']

        def compile_(name, source, extra):
            subprocess.run([cc, *flags, *extra, '-c', str(source), '-o', str(tmp / name)], check=True)
        try:
            compile_('library.o', tmp / 'library.c', renamed)
            compile_('format.o', ROOT / 'App/helper/format.c', strict)
            compile_('test.o', ROOT / 'tools/tests/format_test.c', [*strict, '-DROUNDS=20000'])
            subprocess.run([cc, '-fsanitize=address,undefined', *(str(tmp / f) for f in ('library.o', 'format.o', 'test.o')),
                            '-o', str(tmp / 'test')], check=True)
        except FileNotFoundError:
            sys.exit(f'{cc} not found: install it or set HOST_CC')
        return subprocess.run([str(tmp / 'test')]).returncode


if __name__ == '__main__':
    sys.exit(main())
