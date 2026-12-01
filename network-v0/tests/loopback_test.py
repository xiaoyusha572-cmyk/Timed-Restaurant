"""Real TCP integration checks; Python 3 standard library only."""
import pathlib
import argparse
import socket
import subprocess
import sys
import time

# Windows CI can default to a legacy console encoding. Keep the UTF-8 payload
# test intact and make its diagnostic output independent of that code page.
sys.stdout.reconfigure(encoding='utf-8')
sys.stderr.reconfigure(encoding='utf-8')

ROOT = pathlib.Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--bin-dir', type=pathlib.Path, default=ROOT / 'build',
                    help='Directory containing the compiled host/client programs')
args = parser.parse_args()
BIN = args.bin_dir.resolve()
suffix = '.exe' if sys.platform == 'win32' else ''
HOST = BIN / ('host' + suffix)
CLIENT = BIN / ('client' + suffix)
RESULTS = ROOT / 'test-results'
RESULTS.mkdir(exist_ok=True)


def check(condition, label):
    if not condition:
        raise AssertionError(label)
    print('PASS:', label, flush=True)


def run_client(port, data):
    return subprocess.run([str(CLIENT), '127.0.0.1', str(port)], input=data,
                          text=True, encoding='utf-8', capture_output=True, timeout=15)


with socket.socket() as probe:
    probe.bind(('127.0.0.1', 0))
    port = probe.getsockname()[1]

with (RESULTS / 'host.log').open('w', encoding='utf-8') as log:
    host = subprocess.Popen([str(HOST), str(port)], stdout=log, stderr=subprocess.STDOUT)
    try:
        deadline = time.monotonic() + 5
        while True:
            try:
                with socket.create_connection(('127.0.0.1', port), timeout=.2):
                    break
            except OSError:
                if host.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError('Host failed to start; see test-results/host.log')
                time.sleep(.05)

        first = run_client(port, 'hello host\nsecond message\n你好，房主\n/quit\n')
        (RESULTS / 'client.log').write_text(first.stdout + first.stderr, encoding='utf-8')
        check(first.returncode == 0, 'client exits cleanly')
        for message in ['hello host', 'second message', '你好，房主']:
            check('Reply: host received: ' + message in first.stdout, 'reply matches: ' + message)

        again = run_client(port, 'reconnected\n/quit\n')
        check(again.returncode == 0 and 'Reply: host received: reconnected' in again.stdout,
              'host accepts a new client after disconnect')

        with socket.create_connection(('127.0.0.1', port), timeout=2) as raw:
            raw.sendall(b'frag')
            time.sleep(.02)
            raw.sendall(b'mented\none\ntwo\r\n')
            with raw.makefile('rb') as stream:
                for expected in [b'fragmented', b'one', b'two']:
                    check(stream.readline() == b'host received: ' + expected + b'\n',
                          'TCP framing: ' + expected.decode())

        with socket.create_connection(('127.0.0.1', port), timeout=2) as raw:
            raw.sendall(b'x' * 4096 + b'\n')
            with raw.makefile('rb') as stream:
                check(stream.readline() == b'host received a long message\n', '4096-byte payload accepted')

        with socket.create_connection(('127.0.0.1', port), timeout=2) as raw:
            raw.sendall(b'x' * 4097 + b'\n')
            try:
                closed = raw.recv(128) == b''
            except ConnectionResetError:
                closed = True
            check(closed, 'oversized message rejected')

        with socket.create_connection(('127.0.0.1', port), timeout=2) as raw:
            raw.sendall(b'incomplete')
        final = run_client(port, 'still alive\n/quit\n')
        check(final.returncode == 0 and 'Reply: host received: still alive' in final.stdout,
              'host survives incomplete/disconnected client')

        bad = subprocess.run([str(CLIENT), 'not-an-ip', str(port)], capture_output=True,
                             text=True, timeout=5)
        check(bad.returncode != 0 and 'Invalid IPv4' in bad.stderr, 'invalid IP rejected')
        bad_port = subprocess.run([str(HOST), '0'], capture_output=True, text=True, timeout=5)
        check(bad_port.returncode != 0, 'invalid port rejected')
        check(host.poll() is None, 'host remains running')
    finally:
        host.terminate()
        try:
            host.wait(timeout=3)
        except subprocess.TimeoutExpired:
            host.kill()
            host.wait()

refused = run_client(port, 'hello\n')
check(refused.returncode != 0 and 'Connect failed' in refused.stderr,
      'host-not-running error is reported')
print('All checks passed. Logs: test-results/host.log and client.log')
