#!/usr/bin/env python3
"""fetch.py: what `fetch` gets from a server that runs here, for this test alone: a page, one that has moved, one that is not there,
what is sent and answered, and every odd letter in what a program is run with.
"""
import http.server, json, os, subprocess, sys, tempfile, threading

here = os.path.dirname(os.path.abspath(__file__))
compiler = os.path.abspath(os.path.join(here, '..', '..', 'def-phrase', 'def-phrase'))
ODD = ['a b', 'say "hi"', 'C:\\new\\', '\\"', '$HOME `id` %PATH% ; & | > x', "it's", '']
BYTES = bytes(range(256)) * 4096  # a million of them, each kind


class Server(http.server.BaseHTTPRequestHandler):
    def answer(self, code, body, **more):
        self.send_response(code)
        for name, value in more.items():
            self.send_header(name, value)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == '/moved':
            return self.answer(302, b'not this', Location='/page?[1]={2}')
        if self.path == '/to-a-file':
            return self.answer(302, b'', Location='file:///etc/passwd')
        if self.path == '/bytes':
            return self.answer(200, BYTES)
        if self.path.startswith('/page'):
            return self.answer(200, json.dumps({'asked': self.path}).encode())
        self.answer(404, b'nothing here')

    def do_POST(self):
        sent = self.rfile.read(int(self.headers['Content-Length']))
        self.answer(200, f"{self.headers['Content-Type']}, {len(sent)}: ".encode() + sent[:20])

    def log_message(self, *_):
        pass


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Server)
threading.Thread(target=server.serve_forever, daemon=True).start()
at = f'http://127.0.0.1:{server.server_port}'

PROGRAM = '''Page is the page at "AT/page", read as json. Say page at "asked".
Say the page at "AT/page?[1]={{2}}".
Say the page at "AT/moved".
Say bytes in film, where film is the page at "AT/bytes".
Say the page at "AT/none". It did not work? Say the reason.
Say the page at "AT/to-a-file". It did not work? Say "stays on the web".
Say the answer of "AT/orders" to order typed "application/json", where order is ["tea", 2] as json.
Say the answer of "AT/orders" to all typed "text/plain", where all is the text of file "bytes".
Say the answer of "AT/orders" to "@bytes" typed "@bytes".
Odd is the text of file "odd", read as json.
Write what the system hears from "PYTHON" run with odd and given "typed é" to file "heard".

resources
'''.replace('AT', at).replace('PYTHON', sys.executable.replace('\\', '/')) + ''.join(
    f'    lib/{name}\n' for name in 'grammar console errors fetch files formats forms joined lists system tables text'.split())
EXPECTED = f'''/page
{{"asked": "/page?[1]={{2}}"}}
{{"asked": "/page?[1]={{2}}"}}
{len(BYTES)}
cannot fetch {at}/none: The requested URL returned error: 404
stays on the web
application/json, 10: ["tea", 2]
text/plain, 60000: xxxxxxxxxxxxxxxxxxxx
@bytes, 6: @bytes
'''
ECHO = 'import json, sys; print(json.dumps([sys.argv[1:], sys.stdin.buffer.read().decode("utf-8")]))'

with tempfile.TemporaryDirectory(dir=os.path.join(here, 'programs')) as folder:
    files = {'app.def': PROGRAM, 'bytes': 'x' * 60000, 'odd': json.dumps(['-c', ECHO, *ODD])}
    with open(os.path.join(here, 'programs', 'package.txt'), encoding='utf-8') as listed:
        files['package.txt'] = listed.read().replace('=> ../..', '=> ../../..')
    for name, text in files.items():
        with open(os.path.join(folder, name), 'w', encoding='utf-8', newline='\n') as file:
            file.write(text)
    ran = subprocess.run([compiler, 'run', 'app.def'], cwd=folder, capture_output=True, encoding='utf-8', timeout=100)
    said = ran.stdout.replace('\r\n', '\n')
    heard = open(os.path.join(folder, 'heard'), encoding='utf-8').read() if not ran.returncode else 'null'

wrong = []
if said != EXPECTED or ran.returncode:
    wrong.append(f'it said:\n{said}{ran.stderr}\nnot:\n{EXPECTED}')
if json.loads(heard) != [ODD, 'typed é']:
    wrong.append(f'a program run with {ODD} was given {heard}')
print(*(f'FAILED {one}' for one in wrong), f'fetched from a server here, {len(wrong)} wrong', sep='\n')
sys.exit(bool(wrong))
