#!/usr/bin/env python3
"""examples.py [DIR]: run the examples written above the words of a package.

An example is in the comment over a word:

    Example: sum of [1, 2, 3]
             → 6
    ---

The result after → is checked when it is one value: a number, True or False, nothing, a text in
"double quotes" (as JSON writes it), a text in 'single quotes' (as it is, letter for letter), a list
in [brackets] or a table in {braces} (as JSON writes them), or `error: MESSAGE` for a word that
fails. A result that says more (`like 4`, `, when ...`, `(not checked)`) is only read, not run.

DIR is the library (the one this file is in, when left out), with a folder for each chapter. Every checked example runs in one program; one that fails runs alone.
The example of a word only its package sees (`only in this chapter`) runs in a program inside the package.
"""
import itertools
import json, os, re, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
compiler = os.path.join(here, '..', '..', 'def-phrase', 'def-phrase')
package = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..'))
named = 'lib'


def slashed(path):
    """A path as def-phrase writes it, on Windows too."""
    return path.replace(os.sep, '/')


def value(text):
    """The value a written result stands for, or None when it is not one value."""
    text = text.strip()
    if text.startswith("'") and text.endswith("'") and len(text) > 1:
        return text[1:-1]
    if text in ('True', 'False'):
        return text == 'True'
    if text == 'nothing':
        return {'nothing': True}
    try:
        return json.loads(text)
    except ValueError:
        return None


examples = []  # (file, line, expression, expected, error message or None, whether its word is its package's own)
chapters = []
for root, folders, names in os.walk(package):
    if root == package: folders[:] = [name for name in folders if name != 'tests']
    if '/.' in slashed(root):
        continue
    for name in sorted(names):
        if not name.endswith('.def'):
            continue
        path = os.path.join(root, name)
        chapter = slashed(os.path.relpath(root, package)).split('/')[0]  # with a folder for each part, or none
        if chapter not in chapters:
            chapters.append(chapter)
        lines = open(path, encoding='utf-8').read().split('\n')
        for n, line in enumerate(lines):
            found = re.match(r'\s*Example: (.*)$', line)
            if not found or n + 1 >= len(lines):
                continue
            result = re.match(r'\s+→ (.*)$', lines[n + 1])
            if not result:
                continue
            said = result.group(1)
            at = next((i for i in range(n, len(lines)) if re.match(r'(def|machine)\b', lines[i])), len(lines))
            top = lines[at:at + 1] + list(itertools.takewhile(lambda l: l.startswith(('    ', 'def ')), lines[at + 1:]))
            own = '        Only in this chapter.' in top
            where = (slashed(os.path.relpath(path, package)), n + 1)
            if said.startswith('error: '):
                examples.append(where + (found.group(1), None, said[7:], own))
            elif value(said) is not None or said in ('null',):
                examples.append(where + (found.group(1), value(said), None, own))

uses = 'resources\n' + ''.join('    %s/%s\n' % (named, c) for c in sorted(chapters))
own_uses = 'resources\n' + ''.join('    %s\n' % c for c in sorted(chapters))
work, inside = os.path.realpath(tempfile.mkdtemp()), tempfile.mkdtemp(prefix='.examples-', dir=package)
with open(os.path.join(work, 'package.txt'), 'w') as f:
    f.write('%s from example.invalid/checked\n%sreplace example.invalid/checked => %s\n' % (
        named, ''.join('    %s v0.0.0\n' % c for c in sorted(chapters)), slashed(package)))


def run(lines, own=False):
    """What a program of these lines says, and whether it ran: inside the package for its own words."""
    folder = inside if own else work
    with open(os.path.join(folder, 'examples.def'), 'w', encoding='utf-8') as f:
        f.write((own_uses if own else uses) + ''.join(l + '.\n' for l in lines))
    done = subprocess.run([compiler, 'run', 'examples.def'], cwd=folder, capture_output=True, encoding='utf-8',
                          env=dict(os.environ, NO_COLOR='1'))
    return done.stdout, done.stderr, done.returncode == 0


def shown(example):
    return 'say shown as json, where shown is %s' % example[2]


failed = 0
results = []  # (example, what it said, or None)
for own in (False, True):
    checked = [e for e in examples if e[4] is None and e[5] == own]
    said, wrong, ran = run([shown(e) for e in checked], own) if checked else ('', '', True)
    outputs = said.split('\n')
    if not ran or len(outputs) < len(checked):
        outputs = []
        for e in checked:  # one at a time, to find the one that does not run
            one, why, ok = run([shown(e)], own)
            outputs.append(one.strip() if ok else None)
            if not ok:
                failed += 1
                print('FAILED %s, line %d: %s\n    %s' % (e[0], e[1], e[2], why.strip().replace('\n', '\n    ')))
    results += zip(checked, outputs)
for e, out in results:
    if out is None:
        continue
    try:
        got = json.loads(out)
    except ValueError:
        got = out
    if got != e[3] and not (e[3] == {'nothing': True} and got is None):
        failed += 1
        print('FAILED %s, line %d: %s\n    gives %s, not %s' % (e[0], e[1], e[2], out, json.dumps(e[3], ensure_ascii=False)))
for e in examples:
    if e[4] is None:
        continue
    one, why, ok = run(['say %s' % e[2]], e[5])
    if not ok and 'cannot read this sentence' in why:  # a step, which gives nothing to say
        one, why, ok = run([e[2]], e[5])
    if ok or e[4] not in why:
        failed += 1
        print('FAILED %s, line %d: %s\n    should fail with "%s", but %s' % (
            e[0], e[1], e[2], e[4], ('says ' + one.strip()) if ok else why.strip()))

shutil.rmtree(work), shutil.rmtree(inside)
print('%d examples, %d failed' % (len(examples), failed))
sys.exit(1 if failed else 0)
