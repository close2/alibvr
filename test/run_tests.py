#!/usr/bin/env python3
"""Compiles and tests alibvr.  Needs avr-gcc, avr-libc, gcc, make and
libsimavr (Debian: libsimavr-dev).

  test/run_tests.py            run everything
  test/run_tests.py ports adc  only run tests with one of those words in their name

- headers:    every header in src/ can be included on its own
- examples:   doc/code/src/*.cpp compile without warnings, with 8 and 16 MHz and the flags
              of README.md.
              test/examples/<name>.txt is executed in simavr.  It contains the devices which
              are connected, and what must happen.  See test/simulator.c for the commands.
              `CLOCKS: 1 8` replaces the frequencies.
- template:   the Makefile of project_template, with a second .cpp file
- must_fail:  test/must_fail/*.cpp do not compile, with the expected error.
              `// FILES: a.inc` is a second .cpp file.
- sim:        test/sim/*.cpp are executed in simavr with different settings.
              test/devices/<name>.c is a simulated device for test/sim/<name>.cpp.
              `// DEVICES: a b` in the test adds more of them, `// FLAGS: -DX` adds a compiler
              option, and `// CLOCKS: 8 16` only tests those frequencies.

F_CPU isn't defined by the library, but by the command line.
"""
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MCU = 'atmega328p'
README_FLAGS = ['-fwhole-program', '-mcall-prologues']
FLAGS = ['-std=c++20', f'-mmcu={MCU}', f'-I{ROOT / "src"}',
         f'-I{ROOT / "third_party/avr-libstdcpp/include"}', '-fno-exceptions', '-fno-rtti',
         '-fno-threadsafe-statics',
         '-Wall', '-Wextra', '-Wpedantic', '-Werror']
GC = '-ffunction-sections -fdata-sections -Wl,--gc-sections'
# -fwhole-program only works with a single file.
SIM_CONFIGS = [('-Os ' + ' '.join(README_FLAGS), 8000000), ('-Os', 1000000),
               ('-O2 ' + GC, 16000000), ('-Os -flto ' + GC, 20000000), ('-Og', 8000000)]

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


def build_simulator(tmp, devices):
    """devices: the names of the files in test/devices"""
    simulator = tmp / '_'.join(['simulator', *devices])
    if not simulator.exists():
        subprocess.run(['gcc', '-O2', '-Wall', '-Wextra',
                        '-isystem', '/usr/include/simavr',  # for the parts
                        f'-I{ROOT / "test"}', str(ROOT / 'test/simulator.c'),
                        *(str(ROOT / f'test/devices/{d}.c') for d in devices),
                        '-o', str(simulator), '-lsimavrparts', '-lsimavr', '-lm'], check=True)
    return simulator


def simulate(simulator, elf, f_cpu, *script):
    try:
        r = subprocess.run([str(simulator), str(elf), str(f_cpu), *map(str, script)], timeout=60,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        out = r.stdout
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b'') + b'\nTIMEOUT'
    return [line.rstrip() for line in out.decode(errors='replace').splitlines()]


def report_simulation(name, lines):
    bad = [l for l in lines if 'FAIL' in l]
    finished = 'END' in lines
    report(name, finished and not bad,
           '\n'.join(bad if finished else lines[-10:] + ['did not finish']))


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
            script = ROOT / f'test/examples/{example.stem}.txt'
            text = script.read_text() if script.exists() else ''
            clocks = re.search(r'^CLOCKS: (.*)', text, re.M)
            devices = re.search(r'^DEVICES: (.*)', text, re.M)
            for mhz in clocks[1].split() if clocks else ('8', '16'):
                name = f'example {example.stem} {mhz}MHz'
                if not selected(name):
                    continue
                ok, err = compile_cpp([example], elf, '-Os', *README_FLAGS, f'-DF_CPU={mhz}000000UL')
                if ok and text:
                    simulator = build_simulator(tmp, devices[1].split() if devices else [])
                    report_simulation(name, simulate(simulator, elf, f'{mhz}000000', script))
                else:
                    report(name, ok, err)

        if selected('template'):
            project = tmp / 'project'
            shutil.copytree(ROOT / 'project_template', project, ignore=shutil.ignore_patterns('build'))
            (project / 'src/second.cpp').write_text('#include "clock.h"\n'
                'uint16_t second_file() { return alibvr::clock::Clock; }\n')
            r = subprocess.run(['make', '-C', str(project), f'ALIBVR={ROOT}', 'release', 'debug', 'listing'],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            script = ROOT / 'test/examples/project_template.txt'
            if r.returncode or 'warning:' in r.stdout:
                report('template', False, r.stdout)
            else:
                for kind in ('release', 'debug'):
                    report_simulation(f'template {kind}', simulate(build_simulator(tmp, []),
                                      project / f'build/{kind}/my_program.elf', 16000000, script))

        for cpp in sorted((ROOT / 'test/must_fail').glob('*.cpp')):
            for opt in ('-Os', '-Os ' + GC):
                name = f'must_fail {cpp.stem} {opt.replace(GC, "gc")}'
                if not selected(name):
                    continue
                text = cpp.read_text()
                expected = re.search(r'// EXPECT: (.*)', text)[1]
                flags = re.findall(r'// FLAGS: (.*)', text)
                files = [cpp]
                for second in re.findall(r'// FILES: (.*)', text):
                    files += ['-x', 'c++', cpp.with_name(second)]
                ok, err = compile_cpp(files, elf, *opt.split(), '-DF_CPU=8000000UL', *flags)
                err = err.replace('‘', "'").replace('’', "'")
                report(name, not ok and re.search(expected, err), err or 'compiled without error')

        for cpp in sorted((ROOT / 'test/sim').glob('*.cpp')):
            second = cpp.with_name(cpp.stem + '_second_file.inc')
            devices = [cpp.stem] if (ROOT / f'test/devices/{cpp.stem}.c').exists() else []
            text = cpp.read_text()
            for names in re.findall(r'// DEVICES: (.*)', text):
                devices += names.split()
            flags = re.findall(r'// FLAGS: (.*)', text)
            clocks = re.search(r'// CLOCKS: (.*)', text)
            for opt, f_cpu in SIM_CONFIGS:
                name = f'sim {cpp.stem} {opt.replace(GC, "gc").replace(" ".join(README_FLAGS), "readme")} ' \
                       f'{f_cpu // 1000000}MHz'
                if not selected(name) or clocks and str(f_cpu // 1000000) not in clocks[1].split():
                    continue
                files = [cpp]
                if second.exists():
                    files += ['-x', 'c++', second]
                    opt = opt.replace('-fwhole-program', '')
                ok, err = compile_cpp(files, elf, *opt.split(), f'-DF_CPU={f_cpu}UL', *flags)
                if not ok:
                    report(name, False, err)
                    continue
                report_simulation(name, simulate(build_simulator(tmp, devices), elf, f_cpu))

    print(f'\n{count - failed} of {count} passed')
    return 1 if failed or not count else 0


if __name__ == '__main__':
    sys.exit(main())
