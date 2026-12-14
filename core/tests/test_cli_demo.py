import os
import subprocess
import sys
import tempfile
from pathlib import Path

exe = sys.argv[1]
def run(args, data=b''):
    return subprocess.run([exe] + args, input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=15)
def check(value, message):
    if not value:
        raise RuntimeError(message)

golden = run(['demo', 'ABRACADABRA'])
check(golden.returncode == 0, repr(golden.stderr))
for text in ['Heap inicial (vetor interno)', 'Árvore de construção', 'Árvore de decodificação canônica', '69 CF 68', '23 bits úteis', 'Metadados: 38 bytes', 'Container: 41 bytes', 'CRC32 verificado: 9AE96B5F', '73.86%', '+272.73%', 'Restaurado: ABRACADABRA']:
    check(text.encode() in golden.stdout, text)
check(golden.stdout.count('> Mínimos'.encode()) == 4, 'merge count')
for args in [['demo', 'AAB', '--tree'], ['demo', 'AAB', '--decode'], ['--no-color', 'demo', 'X'], ['demo', ''], ['demo', 'A'*64], ['demo', '--', '-x']]:
    r = run(args)
    check(r.returncode == 0 and b'\x1b' not in r.stdout, repr(args))
check(run(['demo', 'A'*65]).returncode == 4, 'limit')
check(run(['demo', 'A', '--tree', '--decode']).returncode == 2, 'flags')
check(b'\\x1B' in run(['demo', '\x1b']).stdout, 'escape')
check('cancelada'.encode() in run(['demo', 'ABC', '--step'], b'q\n').stdout, 'step cancel')
check(b'EOF' in run(['demo', 'ABC', '--step']).stdout, 'step eof')
check('Opção inválida'.encode() in run(['menu'], b'x\n0\n').stdout, 'menu invalid')
for n in range(1, 11):
    r = run(['menu'], ('7\n%d\n0\n' % n).encode())
    check(r.returncode == 0 and 'CRC32 verificado'.encode() in r.stdout, 'preset %d' % n)
if os.path.exists('/dev/full'):
    with open('/dev/full', 'wb') as full:
        r = subprocess.run([exe, 'demo', 'AB'], stdin=subprocess.DEVNULL, stdout=full, stderr=subprocess.PIPE, timeout=15)
        check(r.returncode == 5, 'full')

with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    source = path / 'entrada com espaços'
    packed = path / 'arquivo comprimido'
    restored = path / 'arquivo restaurado'
    source.write_bytes(bytes(range(256)))
    commands = ('1\n%s\n%s\n3\n%s\n4\n%s\n2\n%s\n%s\n0\n' % (source, packed, packed, packed, packed, restored)).encode()
    r = run(['menu'], commands)
    check(r.returncode == 0 and restored.read_bytes() == source.read_bytes(), 'file menu')
    check(run(['menu'], ('1\n%s\n%s\n0\n' % (source, packed)).encode()).returncode == 5, 'overwrite')
check(run(['demo', 'é'*33]).returncode == 4, 'utf8 bytes')
check(run(['demo', 'A', '--step'], b'\n').returncode == 0, 'step navigation')

text = golden.stdout.decode('utf-8')
positions = [text.index(x) for x in ['> Mínimos #2 (1) + #3 (1)', '> Mínimos #1 (2) + #5 (2)', '> Mínimos #4 (2) + #6 (4)', '> Mínimos #0 (5) + #7 (6)']]
check(positions == sorted(positions), 'merge order')
aab = run(['demo', 'AAB']).stdout.decode('utf-8')
check('#2 peso=3 -> 0:#1 1:#0' in aab and 'A 0x41 1 bit: 0' in aab, 'distinct trees')
check('N/A' in run(['demo', '']).stdout.decode('utf-8'), 'empty ratio')
check('profundidade estrutural zero' in run(['demo', 'X']).stdout.decode('utf-8'), 'singleton')
check(b'\\xC3\\xA9' in run(['demo', 'é']).stdout, 'utf8 escaped')
check('Entrada inválida'.encode() in run(['menu'], b'5\n' + b'A'*65 + b'\nABC\n0\n').stdout, 'oversize line')
check('Entrada inválida'.encode() in run(['menu'], b'5\nA\x00B\nABC\n0\n').stdout, 'nul line')
check(run(['demo', 'A', '--step', '--step']).returncode == 2, 'duplicate flag')
check(run(['menu', 'extra']).returncode == 2, 'menu args')
check(run(['demo', 'AB', '--step'], b'\n'*10).returncode == 0, 'multiple steps')
# A narrow pseudo-terminal exercises the interactive stream without color.
import fcntl
import pty
import struct
import termios
import select
import time
master, slave = pty.openpty()
try:
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', 24, 40, 0, 0))
    proc = subprocess.Popen([exe, '--no-color', 'demo', 'AAB'], stdin=subprocess.DEVNULL, stdout=slave, stderr=subprocess.PIPE)
    os.close(slave)
    slave = -1
    chunks = []
    deadline = time.monotonic() + 15
    while True:
        remaining = deadline - time.monotonic()
        check(remaining > 0 and select.select([master], [], [], remaining)[0], "pty timeout")
        try:
            data = os.read(master, 4096)
        except OSError:
            break
        if not data:
            break
        chunks.append(data)
    check(proc.wait(timeout=15) == 0 and b'\x1b' not in b''.join(chunks), 'narrow tty')
finally:
    os.close(master)
    if slave >= 0:
        os.close(slave)

# CRLF delimiters are not part of the 64-byte text limit.
r = run(['menu'], b'5\r\n' + b'A' * 64 + b'\r\n0\r\n')
check(r.returncode == 0 and b'Restaurado: ' + b'A' * 64 in r.stdout, 'CRLF boundary')
r = run(['demo', 'ABRACADABRA', '--step'], b'\r\n' * 100)
check(r.returncode == 0 and b'Restaurado: ABRACADABRA' in r.stdout, 'CRLF step')
r = run(['demo', 'AB', '--step'], b'q\r\n')
check(r.returncode == 0 and 'cancelada'.encode() in r.stdout, 'CRLF cancel')
r = run(['demo', 'AB', '--step'], b'qextra\r\nq\n')
check(b'Use Enter' in r.stdout, 'reject extra cancellation bytes')

for flag in ('--version', '-V'):
    check(run([flag]).stdout == b'compression-lab 1.0.0\n', 'exact version')
r = run(['demo', 'AAB', '--step'], b'x\n' * 1100)
check(r.returncode == 0 and len(r.stdout.splitlines()) <= 1024, 'bounded retries')
check('limite de saída'.encode() in r.stdout and b'CRC32 verificado' in r.stdout, 'bounded summary')
r = run(['menu'], b'6\nAAB\n')
check(b'EOF' in r.stdout and b'Resultado: 0' not in r.stdout and r.stdout.count(b'Op') == 1, 'menu EOF')
check('Árvore de construção'.encode() in golden.stdout and b'|-- 0:' in golden.stdout, 'hierarchical tree')
check(b'Codifica' not in run(['demo','AAB','--decode']).stdout, 'decode focus')
r = run(['demo', 'X', '--tree', '--step'], b'')
check(b'EOF' in r.stdout, 'singleton partial page')

# Validate actual emitted widths, with a bounded PTY read deadline.
def pty_width(columns, args):
    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', 24, columns, 0, 0))
    proc = subprocess.Popen([exe, '--no-color', *args], stdin=subprocess.DEVNULL,
                            stdout=slave, stderr=subprocess.PIPE)
    os.close(slave)
    output = bytearray()
    try:
        deadline = time.monotonic() + 15
        while True:
            remaining = deadline - time.monotonic()
            check(remaining > 0 and select.select([master], [], [], remaining)[0], 'width timeout')
            try:
                part = os.read(master, 4096)
            except OSError:
                break
            if not part:
                break
            output.extend(part)
            check(len(output) < 200000, 'pty output bound')
        check(proc.wait(timeout=1) == 0, 'pty exit')
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        os.close(master)
    lines = output.decode('utf-8').splitlines()
    check(all(len(line) <= columns for line in lines), 'width %d' % columns)
    return lines

for width in (40, 80):
    check(any('CRC32' in line for line in pty_width(width, ['demo', 'AAB'])), 'narrow summary')
maximum = ''.join(chr(i) for i in range(33, 97))
r = run(['demo', maximum, '--step'], b'\n' * 600)
check(r.returncode == 0 and len(r.stdout.splitlines()) <= 1024, 'maximum lesson lines')
check('limite de saída'.encode() not in r.stdout and b'CRC32 verificado' in r.stdout, 'complete maximum')

# Boundary normalization in path inputs happens before filesystem access.
for ending in (b'\n', b'\r\n'):
    r = run(['menu'], b'3\n' + b'x' * 4095 + ending + b'0\n')
    check('Entrada inválida'.encode() not in r.stdout, 'valid path length')
    r = run(['menu'], b'3\n' + b'x' * 4096 + ending + b'\n0\n')
    check('Entrada inválida'.encode() in r.stdout, 'invalid path length')
    r = run(['menu'], b'5\n' + b'A' * 65 + ending + b'\n0\n')
    check('Entrada inválida'.encode() in r.stdout, 'invalid text length')
for width in (40, 80):
    lines = pty_width(width, ['demo', maximum])
    check(len(lines) <= 1024 and any('CRC32' in line for line in lines), 'maximum narrow output')

check(b'Padding: 1 bit zero [0]' in golden.stdout, 'singular padding')

# Prompt must be visible before the first input is sent to an interactive PTY.
master, slave = pty.openpty()
proc = subprocess.Popen([exe, 'demo', 'AAB', '--step'], stdin=slave,
                        stdout=slave, stderr=subprocess.PIPE)
os.close(slave)
try:
    captured = bytearray()
    deadline = time.monotonic() + 10
    while b'[Enter continua' not in captured:
        remaining = deadline - time.monotonic()
        check(remaining > 0 and select.select([master], [], [], remaining)[0], 'prompt timeout')
        captured.extend(os.read(master, 4096))
        check(len(captured) < 100000, 'prompt output bound')
    os.write(master, b'q\n')
    while proc.poll() is None:
        remaining = deadline - time.monotonic()
        check(remaining > 0, 'cancel timeout')
        if select.select([master], [], [], min(remaining, 0.1))[0]:
            try:
                captured.extend(os.read(master, 4096))
            except OSError:
                break
    check(proc.wait(timeout=2) == 0, 'interactive cancel exit')
finally:
    if proc.poll() is None:
        proc.kill()
        proc.wait()
    os.close(master)
