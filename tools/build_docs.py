#!/usr/bin/env python3
"""Copies code snippets into README*.md and cpp/*.md.

  tools/build_docs.py            update the snippets
  tools/build_docs.py --check    only verify that the snippets are up to date
  tools/build_docs.py --doxygen  additionally run doxygen (into gh-pages/doxygen)

All code in the documentation is copied from files which are compiled by the
tests.  The start and the end of a snippet are marked with the same line (this
is the syntax of doxygen):

    // [name]
    the code
    // [name]

In a markdown file everything between those comments is replaced:

    <!-- snippet: doc/code/src/example_uart.cpp name -->
    <!-- end snippet -->

Several names are joined with a line `// ...`.  Indentation is removed.

Comments in src/ use doxygen (files in doc/code/src don't need a directory):

    @snippet{trimleft} example_uart.cpp name
"""
import re
import shutil
import subprocess
import sys
import textwrap
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / 'doc'
BUILD = DOC / 'build'
GITHUB = 'https://github.com/close2/alibvr/blob/master'
EXAMPLES = DOC / 'code/src'
HEADERS = sorted((ROOT / 'src').rglob('*.h'))
PAGES = sorted([*ROOT.glob('README*.md'), *ROOT.glob('cpp/*.md')])

MARKER = re.compile(r'[ \t]*// \[(\w+)\][ \t]*')
IN_PAGE = re.compile(r'^<!-- snippet: (?P<file>\S+) (?P<names>[\w ]+) -->\n'
                     r'(?P<old>.*?)^<!-- end snippet -->$', re.M | re.S)
IN_HEADER = re.compile(r'@snippet\S* (\S+) (\w+)')


def extract_snippets(file):
    """Returns the snippets of a file: {name: code}."""
    snippets, open_snippets = {}, {}
    for line in file.read_text().splitlines():
        marker = MARKER.fullmatch(line)
        if not marker:
            for lines in open_snippets.values():
                lines.append(line)
        elif marker[1] in open_snippets:
            code = textwrap.dedent('\n'.join(open_snippets.pop(marker[1])))
            snippets[marker[1]] = '\n'.join(map(str.rstrip, code.split('\n'))).strip('\n')
        elif marker[1] in snippets:
            sys.exit(f'{file}: snippet {marker[1]} exists more than once')
        else:
            open_snippets[marker[1]] = []
    if open_snippets:
        sys.exit(f'{file}: no end of snippet {", ".join(open_snippets)}')
    return snippets


class Snippets:
    """All snippets.  Remembers which ones are used."""
    def __init__(self):
        self.code = {(file, name): code
                     for file in [*HEADERS, *sorted(EXAMPLES.glob('*.cpp'))]
                     for name, code in extract_snippets(file).items()}
        self.unused = set(self.code)

    def get(self, user, file, name):
        if (file, name) not in self.code:
            sys.exit(f'{user}: unknown snippet {file} {name}')
        self.unused.discard((file, name))
        return self.code[file, name]

    def update(self, page):
        """Returns the text of the page with the current snippets."""
        def replace(match):
            if '\n<!-- snippet:' in '\n' + match['old']:
                sys.exit(f'{page}: no end of snippet {match["names"]}')
            code = '\n// ...\n'.join(self.get(page, ROOT / match['file'], name)
                                     for name in match['names'].split())
            return (f'<!-- snippet: {match["file"]} {match["names"]} -->\n'
                    f'```C++\n{code}\n```\n<!-- end snippet -->')
        text = page.read_text()
        if len(IN_PAGE.findall(text)) != len(re.findall('^<!-- (?:end )?snippet', text, re.M)) / 2:
            sys.exit(f'{page}: broken snippet comments')
        return IN_PAGE.sub(replace, text)

    def check_header(self, header):
        for file, name in IN_HEADER.findall(header.read_text()):
            self.get(header, EXAMPLES / file, name)


def run_doxygen():
    """Doxygen runs on a copy, in which the links are adapted."""
    shutil.rmtree(BUILD, ignore_errors=True)
    shutil.copytree(ROOT / 'src', BUILD / 'src')
    # The READMEs are the first pages.  Links to source code lead to GitHub.
    for file in PAGES:
        text = re.sub(r'\]\((?:\.\./)?((?:doc|project_template|src|test)/)', rf']({GITHUB}/\1', file.read_text())
        text = re.sub(r'^<!-- (?:end )?snippet.*-->\n', '', text, flags=re.M)
        # Doxygen can't distinguish two files with the name README.md.
        copy = BUILD / file.relative_to(ROOT)
        text = text.replace('](cpp/README.md', '](cpp/overview.md')
        if copy.parent.name == 'cpp':
            text = text.replace('](README.md', '](overview.md')
            copy = copy.with_stem(copy.stem.replace('README', 'overview'))
        copy.parent.mkdir(parents=True, exist_ok=True)
        copy.write_text(text)
    out = ROOT / 'gh-pages/doxygen'
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True, exist_ok=True)
    config = (ROOT / 'Doxyfile').read_text() + f'\nOUTPUT_DIRECTORY = "{out}"\n'
    result = subprocess.run(['doxygen', '-'], input=config, text=True, cwd=BUILD).returncode

    # Doxygen doesn't convert links with an anchor to another markdown file.
    def convert(match):
        name = match['name'].replace('_', '__').replace('/', '_2')
        target = out / f'html/md_{name}.html'
        # Doxygen adds a number, if the same title exists in another file.
        anchor = re.search(rf'id="({match["anchor"]}(?:-\d+)?)"', target.read_text())
        if not anchor:
            sys.exit(f'{target}: no title {match["anchor"]}')
        return f'href="{target.name}#{anchor[1]}"'
    for page in (out / 'html').glob('md_*.html'):
        folder = 'cpp/' if page.name.startswith('md_cpp_2') else ''
        text = page.read_text().replace('href="../', 'href="')
        text = re.sub(r'href="(?!https?:|cpp/)(?=[^"#]+\.md#)', f'href="{folder}', text)
        page.write_text(re.sub(r'href="(?!https?:)(?P<name>[^"#]+)\.md#(?P<anchor>[^"]+)"', convert, text))
    return result


def main():
    args = sys.argv[1:]
    if set(args) - {'--check', '--doxygen'}:
        sys.exit(__doc__)

    snippets = Snippets()
    outdated = []
    for page in PAGES:
        text = snippets.update(page)
        if page.read_text() != text:
            outdated.append(str(page.relative_to(ROOT)))
            if '--check' not in args:
                page.write_text(text)
    for header in HEADERS:
        snippets.check_header(header)
    for file, name in sorted(snippets.unused):
        print(f'unused snippet: {file.relative_to(ROOT)} {name}')

    if '--check' in args and outdated:
        sys.exit(f'Outdated: {", ".join(outdated)}\nRun tools/build_docs.py')
    print('changed: ' + (', '.join(outdated) or 'nothing'))
    if '--doxygen' in args:
        sys.exit(run_doxygen())


if __name__ == '__main__':
    main()
