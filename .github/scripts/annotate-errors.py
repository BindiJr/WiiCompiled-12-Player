#!/usr/bin/env python3
"""Runs a command, shows its output unchanged, and if it fails also reports its first errors as GitHub annotations.

    python3 .github/scripts/annotate-errors.py cmake --build build-platform

A job's log can only be read when signed in to GitHub; annotations are public. GitHub shows at most 10 errors and 10
notices a step, so there are up to 10 errors, each different message once before any repeat, and one notice with the
total. The command's exit code is passed on. Knows clang, CMake, ctest, dotnet and the linker; for anything else it
reports the last lines of the output.
"""
import os
import re
import subprocess
import sys

LIMIT = 10
ANSI = re.compile(r'\x1b\[[0-9;]*[A-Za-z]')
CLANG = re.compile(r'^(?P<file>[^\s:][^:]*):(?P<line>\d+):(?:\d+:)? (?:fatal )?error: (?P<text>.*)')
CMAKE = re.compile(r'^CMake Error(?: \(dev\))?(?: at (?P<file>[^:]+):(?P<line>\d+))?(?: \([^)]*\))?:\s*(?P<text>.*)')
DOTNET = re.compile(r'^\s*(?P<file>[^(]+\.\w+)\((?P<line>\d+),\d+\): error (?P<text>.*)')
CTEST = re.compile(r'^\s*\d+/\d+ Test\s+#\d+: (?P<name>\S+) \.*\s*(?P<result>.*)')
XUNIT = re.compile(r'^\s*(?:\[xUnit[^\]]*\]\s+)?(?P<text>\S.*\[FAIL\])\s*$')
PLAIN = re.compile(r'^(?:clang(?:\+\+)?|ld|ninja|xcrun|lipo|MSBUILD)\b.*?: (?:fatal )?error:? .+|^Undefined symbols|^duplicate symbol|^Traceback ')


def following(lines, at, count, stop=None):
    """The next few lines with text after lines[at], up to one that stop matches."""
    found = []
    for line in lines[at + 1:at + 40]:
        if len(found) == count or (stop is not None and stop.match(line)):
            break
        if line.strip():
            found.append(line.strip())
    return found


def find_errors(lines):
    """(file, line, message) for each error, and the same for the ones that only follow from another."""
    errors, follow_ons = [], []
    for i, line in enumerate(lines):
        if 'too many errors emitted' in line:
            continue
        if m := CLANG.match(line) or DOTNET.match(line):
            errors.append((m['file'], m['line'], m['text']))
        elif m := CMAKE.match(line):
            errors.append((m['file'], m['line'], '\n'.join(filter(None, [m['text']] + following(lines, i, 4, re.compile(r'^\S')))) or line))
        elif m := CTEST.match(line):
            if 'Not Run' in m['result']:
                follow_ons.append((None, None, f"{m['name']}: {m['result']}"))
            elif 'Passed' not in m['result'] and 'Skipped' not in m['result']:
                text = '\n'.join(following(lines, i, 5, re.compile(r'^\s*(Start\s+\d+:|\d+/\d+ Test\s)')))
                errors.append((None, None, f"{m['name']}: {m['result']}\n{text}".strip()))
        elif m := XUNIT.match(line):
            errors.append((None, None, '\n'.join([m['text']] + following(lines, i, 4))))
        elif PLAIN.match(line):
            errors.append((None, None, '\n'.join([line] + following(lines, i, 3))))
    return errors, follow_ons


def pick(errors, follow_ons):
    """No error twice (a header is compiled many times), and a message's second place only after all the others."""
    errors = list(dict.fromkeys(errors))
    seen, first, again = set(), [], []
    for error in errors:
        (again if error[2] in seen else first).append(error)
        seen.add(error[2])
    return first + again + list(dict.fromkeys(follow_ons)), len(first)


def escape(text, is_property=False):
    text = text.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')
    return text.replace(':', '%3A').replace(',', '%2C') if is_property else text


def relative(path):
    """As GitHub wants it, from the top of the checkout; None for a file outside it."""
    if not os.path.isabs(path) and not os.path.exists(path):
        path = os.path.join('runtime', path)  # (CMake names files from the folder it configures)
    try:
        path = os.path.relpath(path, os.environ.get('GITHUB_WORKSPACE', os.getcwd())).replace(os.sep, '/')
    except ValueError:  # (another drive)
        return None
    return None if path.startswith('../') else path


def report(command, lines, code):
    errors, distinct = pick(*find_errors(lines))
    total = len(errors)
    if not errors:
        tail = '\n'.join([line for line in lines if line.strip()][-12:])
        errors = [(None, None, tail or f'no output, exit code {code}')]
    for file, line, text in errors[:LIMIT]:
        place, text = '', text[:1500]
        if file is not None:
            inside = relative(file)
            if inside is None:
                text = f'{file}:{line}: {text}'
            else:
                place = f' file={escape(inside, True)},line={line}'
        print(f'::error{place}::{escape(text)}')
    summary = f'{total} errors, {distinct} different, {min(total, LIMIT)} shown' if total else 'no known error text, last lines shown'
    print(f"::notice::{escape(f'{summary} (exit code {code}): ' + ' '.join(command)[:300])}", flush=True)


def main():
    command = sys.argv[1:]
    if not command:
        sys.exit('usage: annotate-errors.py COMMAND [ARGUMENT...]')
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    lines = []
    try:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding='utf-8', errors='replace')
    except OSError as error:
        report(command, [str(error)], 127)
        return 127
    for line in process.stdout:
        print(line, end='', flush=True)
        lines.append(ANSI.sub('', line.rstrip('\r\n')))
    code = process.wait()
    if code != 0:
        report(command, lines, code)
    return code if 0 <= code < 256 else 1


if __name__ == '__main__':
    sys.exit(main())
