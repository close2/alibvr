#!/usr/bin/env python3
"""Compiles and tests alibvr.  Needs avr-gcc, avr-libc, gcc and
libsimavr (Debian: libsimavr-dev).

  test/run_tests.py            run everything
  test/run_tests.py ports adc  only run tests with one of those words in their name

- headers:    every header in src/ can be included on its own
- examples:   doc/code/src/*.cpp compile without warnings
- must_fail:  test/must_fail/*.cpp do not compile, with the expected error
- sim:        test/sim/*.cpp are executed in simavr with different settings.
              test/devices/<name>.c is a simulated device for test/sim/<name>.cpp.
              `// DEVICES: a b` in the test adds more of them.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MCU = 'atmega328p'
FLAGS = ['-std=c++20', f'-mmcu={MCU}', f'-I{ROOT / "src"}',
         f'-I{ROOT / "third_party/avr-libstdcpp/include"}', '-fno-exceptions', '-fno-rtti',
         '-fno-threadsafe-statics',
         '-Wall', '-Wextra', '-Wpedantic', '-Werror']
GC = '-ffunction-sections -fdata-sections -Wl,--gc-sections'
SIM_CONFIGS = [('-Os', 8000000), ('-Os', 1000000), ('-O2 ' + GC, 16000000),
               ('-Os -flto ' + GC, 8000000), ('-Og', 8000000)]

failed = 0
count = 0


def report(name, ok, details=''):
    global failed, count
    count += 1
    if not ok:
        failed += 1
    print(f'{"ok  " if ok else "FAIL"} {name}', flush=True)
    if not ok and details:
        lines = details.strip().splitlines()
        for line in lines[:15] + (['...'] if len(lines) > 15 else []):
            print('     ' + line)


def compile_cpp(files, out, *flags):
    r = subprocess.run(['avr-gcc', *FLAGS, *flags, *map(str, files), '-o', str(out)],
                       capture_output=True, text=True, cwd=ROOT)
    return r.returncode == 0, r.stderr


def simulate(simulator, elf, f_cpu):
    try:
        r = subprocess.run([str(simulator), str(elf), str(f_cpu)], timeout=60,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        out = r.stdout
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b'') + b'\nTIMEOUT'
    return [line.rstrip() for line in out.decode(errors='replace').splitlines()]


def main():
    words = sys.argv[1:]

    def selected(name):
        return not words or any(w in name for w in words)

    with tempfile.TemporaryDirectory(prefix='alibvr') as tmp:
        tmp = Path(tmp)
        elf = tmp / 'test.elf'

        for header in sorted((ROOT / 'src').glob('*.h')):
            name = f'header {header.relative_to(ROOT / "src")}'
            if selected(name):
                cpp = tmp / 'header.cpp'
                cpp.write_text(f'#include "{header}"\n')
                report(name, *compile_cpp([cpp], elf, '-Os', '-DF_CPU=8000000UL', '-c'))

        for example in sorted((ROOT / 'doc/code/src').glob('*.cpp')):
            name = f'example {example.stem}'
            if selected(name):
                report(name, *compile_cpp([example], elf, '-Os', '-fwhole-program'))

        for cpp in sorted((ROOT / 'test/must_fail').glob('*.cpp')):
            for opt in ('-Os', '-Os ' + GC):
                name = f'must_fail {cpp.stem} {opt.replace(GC, "gc")}'
                if not selected(name):
                    continue
                text = cpp.read_text()
                expected = re.search(r'// EXPECT: (.*)', text)[1]
                flags = re.findall(r'// FLAGS: (.*)', text)
                ok, err = compile_cpp([cpp], elf, *opt.split(), '-DF_CPU=8000000UL', *flags)
                err = err.replace('‘', "'").replace('’', "'")
                report(name, not ok and re.search(expected, err), err or 'compiled without error')

        for cpp in sorted((ROOT / 'test/sim').glob('*.cpp')):
            second = cpp.with_name(cpp.stem + '_second_file.inc')
            own_device = ROOT / f'test/devices/{cpp.stem}.c'
            devices = [own_device] if own_device.exists() else []
            for names in re.findall(r'// DEVICES: (.*)', cpp.read_text()):
                devices += [ROOT / f'test/devices/{name}.c' for name in names.split()]
            simulator = tmp / '_'.join(['simulator', *(d.stem for d in devices)])
            for opt, f_cpu in SIM_CONFIGS:
                name = f'sim {cpp.stem} {opt.replace(GC, "gc")} {f_cpu // 1000000}MHz'
                if not selected(name):
                    continue
                files = [cpp] + (['-x', 'c++', second] if second.exists() else [])
                ok, err = compile_cpp(files, elf, *opt.split(), f'-DF_CPU={f_cpu}')
                if not ok:
                    report(name, False, err)
                    continue
                if not simulator.exists():
                    subprocess.run(['gcc', '-O2', '-Wall', '-Wextra',
                                    '-isystem', '/usr/include/simavr',  # for the parts
                                    f'-I{ROOT / "test"}', str(ROOT / 'test/simulator.c'),
                                    *map(str, devices), '-o', str(simulator),
                                    '-lsimavrparts', '-lsimavr', '-lm'], check=True)
                lines = simulate(simulator, elf, f_cpu)
                bad = [l for l in lines if l.startswith('FAIL')]
                finished = 'END' in lines
                report(name, finished and not bad,
                       '\n'.join(bad if finished else lines[-10:] + ['did not finish']))

    print(f'\n{count - failed} of {count} passed')
    return 1 if failed or not count else 0


if __name__ == '__main__':
    sys.exit(main())
