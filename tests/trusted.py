#!/usr/bin/env python3
"""trusted.py [DIR]: try the lines that proofs take on trust.

What a word written in C needs and says of itself under `Proofs:` is proven by nobody, and every proof rests on it. So
each such line in the library DIR (the one this file is in, when left out) is asked here of odd values: those
where whole numbers and fractions meet, and where either runs out. A line of a word with lines under it (`for each`) holds
in those lines, and one of a word with a name of its own (`∫ x² dx from 0 to 3`) in what the name is in: it is counted, and not asked. What a def says of itself has to be proven.
What a word `answers` is compared with what its C gives.
"""
import itertools, math, operator, os, re, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
library = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..'))
ODD = '0, -1, 1, 2, 3, 0.1, 0.3, -0.5, TINY, 9007199254740992, 9007199254740993, 9007199254740992.5, -9007199254740993, 9223372036854775807'.replace('TINY', '0.' + '0' * 200 + '1')
FEW = '-2, 0, 1, 3'
# what a place is given, by its name; any other gets odd numbers
GIVEN = {**dict.fromkeys(['ITEMS', 'LIST'], 'lists'), **dict.fromkeys(['THING', 'TABLE'], 'tables'), **dict.fromkeys(['TEXT', 'PART', 'PIECE', 'OUT'], 'texts'), 'KEY': 'names', 'QUESTION': 'truths'}
# what is said of a word that is no question: a flag, as the library writes it (`ⁿ is N` has a sign, not a word)
flags = [re.escape(said).replace('SIGN', r'\W+') for said in re.findall(r'^statement (.*)$', open(os.path.join(library, 'grammar', 'flags', 'flags.def'), encoding='utf-8').read(), re.M)]
FLAG = re.compile('|'.join(re.sub(r'\b[A-Z]{2,}\b', '.+', said) for said in flags))


def bare(sentence):
    """a sentence as it reads inside another: without its dot, and its capital"""
    sentence = sentence.strip().removesuffix('.')
    return sentence[0].lower() + sentence[1:] if re.match('[A-Z][a-z]', sentence) else sentence


def words(path):
    """(header, needs, proofs) of each word in C that says something of itself; `inside` has those with a name of their own"""
    header, part = None, None
    for line in open(path, encoding='utf-8').read().split('\n') + ['end']:
        if line and not line.startswith(' '):
            if header and proofs:
                yield header, needs, proofs
            header = line[len('machine '):] if line.startswith('machine ') else None
            needs, proofs = [], []
            part = needs if header else None # nothing is said under a comment or another entry
        elif line == '    Proofs:':
            part = proofs
        elif re.match(r' {4}\S', line) and part is not proofs:
            part = None # the C, after what is said of the word
        elif part is not None and ' is a name only in ' in line:
            inside.add(header)
        elif part is not None and line.strip() and not FLAG.fullmatch(bare(line)):
            if bare(line).startswith('answers ') or bare(line).startswith('Answers '):
                answers.append((header, bare(line)[len('answers '):]))
            else:
                part.append(bare(line))


KIND = {'int': ['0', '-7', '9007199254740993'], 'float': ['0.5', '-2.5'], 'bool': ['yes', 'no'], 'text': ['""', '"7"', '"ab"'], 'list': ['[]', '[1, "a"]'], 'table': ['one', 'a new table'], 'nothing': ['no value']}
SIGNS = {'+': operator.add, '-': operator.sub, '*': operator.mul, '/': operator.truediv, '%': math.fmod, '<': operator.lt, '<=': operator.le, '>': operator.gt, '>=': operator.ge}
TRUTHS = {'and': lambda a, b: a and b, 'or': lambda a, b: a or b, 'not': operator.not_}


def compared(phrase, says):
    """a program that says what the C of PHRASE gives of each value, and those values with what it `answers`: they are in a list of every
    kind, so that the compiler does not know the kind, and cannot answer in place of the C"""
    small = re.sub(r'\b[A-Z]+\b', '{}', phrase)
    if says in SIGNS:
        some = [0, 1, -3, 7] + [0.5, -2.5] * (says != '%')
        places = [some, [n for n in some if n or says not in '/%']]
        expected = [([str(a), str(b)], SIGNS[says](a, b)) for a, b in itertools.product(*places)]
    elif says in TRUTHS:
        places = [['no', 'yes']] * (1 if says == 'not' else 2)
        expected = [(given, TRUTHS[says](*(one == 'yes' for one in given))) for given in itertools.product(*places)]
    else:
        places = [[value for values in KIND.values() for value in values]]
        expected = [([value], kind in says.split(' or ')) for kind, values in KIND.items() for value in values]
    lines = ['One is a new table.', 'Yes is 1 > 0.', 'No is 0 > 1.']
    lines += [f'All{i} is [{", ".join(map(str, place))}, "end"].' for i, place in enumerate(places)]
    names = [f'v{i}' for i in range(len(places))]
    for i, place in enumerate(places):
        lines.append('    ' * i + f'For each place{i} in numbers from 1 to {len(place)}:')
        lines.append('    ' * (i + 1) + f'v{i} is item place{i} of all{i}.')
    lines.append('    ' * len(places) + 'Got is ' + ('' if says in SIGNS and says[0] not in '<>' else 'whether ') + small.format(*names) + '.')
    lines.append('    ' * len(places) + 'Say got.')
    return '\n'.join(lines), expected


def asked(phrase, needs, line, number):
    """the lines that ask LINE of every odd value, and what is said when it does not hold"""
    claim, _, when = line.partition(' when ')
    def told(text):
        """TEXT with a name for each `the result` in it, and what they are"""
        ways = [f'result{n}' for n in range(text.count('the result'))]
        for way in ways:
            text = text.replace('the result', way, 1)
        return text + ''.join(f', {"and" if n else "where"} {way} is {phrase}' for n, way in enumerate(ways))
    claim, when = told(claim), told(when)
    ends = when == 'it ends' # of what its places are once it is done
    names = sorted(set(re.findall(r'\b[A-Z]+\b', ' '.join([claim, phrase if ends else when] + needs))))
    out, depth = [], 0
    def add(text):
        out.append('    ' * depth + text + ('' if text.endswith('?') else ':' if text.startswith('for each') else '.'))
    for name in names:
        add(f'for each {name.lower()} in {GIVEN.get(name) or ("anything" if " is a " in line and not ends else "few" if " is one of " in line else "odd")}')
        depth += 1
    small = lambda text: re.sub(r'\b[A-Z]+\b', lambda m: m[0].lower(), text)
    for question in needs + ([when] if when and not ends else []):
        add(f'so is whether {small(question)}')
        add('it did not work?') # the word gives nothing here, so nothing is said of what it gives
        out.append('    ' * (depth + 1) + 'so is 0 > 1.')
        add('so?')
        depth += 1
    if ends:
        for name in (own := sorted(set(re.findall(r'\b[A-Z]+\b', claim)))): # `for each` names the item itself: change a copy
            add(f'my{name.lower()} is {name.lower()}')
        phrase, claim = (re.sub(rf"\b({'|'.join(own)})\b", r'MY\1', text) for text in (phrase, claim))
        add('ran is 1 > 0')
        add(small(phrase))
        add('it did not work?')
        out.append('    ' * (depth + 1) + 'ran is 0 > 1.')
        add('ran?')
        depth += 1
    add(f'held is whether {small(claim)}')
    add('it did not work?') # it gave nothing, and said why: that breaks no promise
    out.append('    ' * (depth + 1) + 'held is 1 > 0.')
    add('not held?')
    out.append('    ' * (depth + 1) + f'say "not so: line {number}".')
    return out


def run(name, program):
    """PROGRAM, started inside the copy of the library, where it may say what only the library sees"""
    path = os.path.join(copy, f'odd-{name}', 'odd.def')
    os.mkdir(os.path.dirname(path))
    with open(path, 'w', encoding='utf-8') as f:
        f.write(program + '\n\nresources\n' + ''.join(f'    {c}\n' for c in chapters))
    return subprocess.Popen([os.path.join(here, '..', '..', 'def-phrase', 'def-phrase'), 'run', path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding='utf-8')


inside = set()
lines, unasked, wrong, failed, answers, differs = [], 0, set(), [], [], []
with tempfile.TemporaryDirectory() as home:
    copy = os.path.join(home, 'library')
    shutil.copytree(library, copy, ignore=shutil.ignore_patterns('.git'))
    chapters = sorted({os.path.relpath(folder, copy).split(os.sep)[0] for folder, _, files in os.walk(copy) if folder != copy and not folder.startswith(os.path.join(copy, 'tests')) and any(f.endswith('.def') for f in files)})
    # first, so that what the library makes to compile with is there for the rest
    path = os.path.join(copy, 'every.def')
    with open(path, 'w', encoding='utf-8') as f:
        f.write('Say 1.\n\nresources\n' + ''.join(f'    {c}\n' for c in chapters))
    said = subprocess.run([os.path.join(here, '..', '..', 'def-phrase', 'def-phrase'), 'proofs', path], capture_output=True, text=True, encoding='utf-8')
    proven, unproven = said.stdout.count(' is proven\n'), [l for l in (said.stdout + said.stderr).split('\n') if ' is not proven: ' in l or 'nothing before it shows' in l]
    if said.returncode or unproven or not proven:
        failed.append('\n'.join(unproven) + '\n' if unproven else said.stderr)
    programs = []
    for chapter in chapters:
        program = [f'odd is [{ODD}]', f'few is [{FEW}]', 'lists is ["", "ab", [], [1, 2]]', 'truths is [1 > 0, 0 > 1]',
                   'one is a new table', 'put 1 in one at "a"', 'tables is [one, a new table]', 'names is ["a", "b"]', 'texts is ["", "a", "a é b", 7]', 'anything is [one, "ab", "", [], [1], 0]']
        before = len(lines)
        for file in sorted(os.path.join(folder, f) for folder, _, files in os.walk(os.path.join(copy, chapter)) for f in files if f.endswith('.def')):
            for phrase, needs, proofs in words(file):
                for line in proofs:
                    if phrase in inside or phrase.startswith(('for each', 'repeat', 'STEP until', 'STEP while')):
                        unasked += 1
                        continue
                    lines.append((phrase, line))
                    program += asked(phrase, needs, line, len(lines) - 1)
        if len(lines) > before:
            programs.append(run(chapter, '\n'.join(l if l[-1] in '.:?' else l + '.' for l in program)))
    answering = []
    for phrase, says in answers:
        program, expected = compared(phrase, says)
        answering.append((phrase, says, expected, run(f'answers-{len(answering)}', program)))
    for program in programs:
        said, error = program.communicate()
        if program.returncode < 0:
            error += f'stopped by signal {-program.returncode}\n'
        wrong |= {int(n) for n in re.findall(r'not so: line (\d+)', said)}
        if program.returncode:
            failed.append(error)
    for phrase, says, expected, program in answering:
        said, error = program.communicate()
        given_by_c = said.split('\n')[:-1]
        if program.returncode or len(given_by_c) != len(expected):
            failed.append(error)
        for (given, result), got in zip(expected, given_by_c):
            if got != str(result) if isinstance(result, bool) else not math.isclose(float(got), result, abs_tol=1e-12):
                differs.append(f'`{phrase}` answers {says}, and its C gives {got} of {", ".join(given)}')
if not lines:
    sys.exit(f'{library}: no word in C says anything of itself')
for n in sorted(wrong):
    print(f'not always so: `{lines[n][1]}`, of `{lines[n][0]}`')
print(*differs, sep='\n', end='\n' if differs else '')
print(*failed, sep='\n', end='')
print(f'{len(lines)} trusted lines, {len(wrong)} wrong ({unasked} more hold only in the lines under their word)')
print(f'{len(answers)} words answer as their C does' if not differs and not failed else f'{len(differs)} answers are not what the C gives', f'({sum(len(one[2]) for one in answering)} tried)')
print(f'{proven} lines of defs proven, {len(unproven)} not')
sys.exit(bool(wrong or failed or differs))
