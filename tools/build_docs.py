#!/usr/bin/env python3
"""Injects code snippets into the documentation.

  tools/build_docs.py            create README*.md and cpp/*.md from doc/
  tools/build_docs.py --check    only verify that those files are up to date
  tools/build_docs.py --doxygen  additionally run doxygen (into gh-pages/doxygen)

All code in the documentation is copied from files which are compiled by the
tests.  A snippet in a source file looks like this:

    // «NAME»
    the code
    /*¤*/

and is inserted into a documentation file (or a comment in src/) with
+++NAME+++.  Both may be followed by [from,to].  `from` is a regular
expression, which is replaced with `to` once in every line.  Often used to
remove («NAME[^  ,]») or to add (+++NAME[^, * ]+++) indentation.
"""
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / 'doc'
BUILD = DOC / 'build'
GITHUB = 'https://github.com/close2/alibvr/blob/master'
CODE = [*(ROOT / 'src').glob('*.h'), *(ROOT / 'src/internal').glob('*.h'),
        *(DOC / 'code/src').glob('*.cpp')]

REPLACEMENT = r'(?:\[(?P<from>[^,\]]*),(?P<to>[^\]]*)\])?'
START = re.compile(r'«(?P<name>\w+)' + REPLACEMENT + r'»(?: ?\*/)?')
END = re.compile(r'(?:/\*|\* |// )?¤(?:\*/)?')
INJECT = re.compile(r'\+\+\+(?P<name>\w+)' + REPLACEMENT + r'\+\+\+')


def replace_lines(text, match):
    if match['from'] is None:
        return text
    return '\n'.join(re.sub(match['from'], lambda _: match['to'], line, count=1)
                     for line in text.split('\n'))


def extract_snippets(files):
    snippets = {}
    for file in sorted(files):
        text = file.read_text()
        for start in START.finditer(text):
            name = start['name']
            end = END.search(text, start.end())
            following = START.search(text, start.end())
            if not end or (following and following.start() < end.start()):
                sys.exit(f'{file}: snippet {name} has no end (¤)')
            if name in snippets:
                sys.exit(f'{file}: snippet {name} exists more than once')
            code = text[start.end():end.start()].removeprefix('\n').rstrip()
            snippets[name] = replace_lines(code, start)
    return snippets


def inject(file, snippets):
    def snippet(match):
        if match['name'] not in snippets:
            sys.exit(f'{file}: unknown snippet {match["name"]}')
        # Snippets may be indented, which adds whitespace to empty lines.
        code = replace_lines(snippets[match['name']], match)
        return '\n'.join(line.rstrip() for line in code.split('\n'))
    return INJECT.sub(snippet, file.read_text())


def run_doxygen(snippets):
    """Doxygen runs on a copy, in which the snippets are injected."""
    shutil.rmtree(BUILD, ignore_errors=True)
    for file in (f for f in CODE if f.is_relative_to(ROOT / 'src')):
        text = START.sub('', inject(file, snippets))
        text = re.sub(r'^[ \t/*]*\n(?<=//\n)', '', END.sub('', text), flags=re.M)
        copy = BUILD / file.relative_to(ROOT)
        copy.parent.mkdir(parents=True, exist_ok=True)
        copy.write_text(text)
    # The READMEs are the first pages.  Links to source code lead to GitHub.
    for file in [*ROOT.glob('README*.md'), *ROOT.glob('cpp/*.md')]:
        text = re.sub(r'\]\((?:\.\./)?((?:doc|project_template|src|test)/)', rf']({GITHUB}/\1', file.read_text())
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

    snippets = extract_snippets(CODE)
    outdated = []
    for template in sorted([*DOC.glob('README*.md'), *DOC.glob('cpp/*.md')]):
        text = inject(template, snippets)
        target = ROOT / template.relative_to(DOC)
        if target.exists() and target.read_text() == text:
            continue
        outdated.append(str(target.relative_to(ROOT)))
        if '--check' not in args:
            target.parent.mkdir(exist_ok=True)
            target.write_text(text)

    if '--check' in args and outdated:
        sys.exit(f'Outdated: {", ".join(outdated)}\nRun tools/build_docs.py')
    print('changed: ' + (', '.join(outdated) or 'nothing'))
    if '--doxygen' in args:
        sys.exit(run_doxygen(snippets))


if __name__ == '__main__':
    main()
