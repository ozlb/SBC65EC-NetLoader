"""Exercise the C++ executable using a local UDP BLN model and captured traffic."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import threading
import unittest

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--binary', type=Path, required=True)
parser.add_argument('--reference', type=Path)
parser.add_argument('--tshark')
parser.add_argument('--capture', type=Path, action='append', default=[])
parser.add_argument('--runner', help='Optional user-mode emulator, e.g. qemu-aarch64')
OPTIONS = parser.parse_args()
BINARY = str(OPTIONS.binary.resolve())


def record(address, kind, data):
    raw = bytes([len(data)]) + address.to_bytes(2, 'big') + bytes([kind]) + data
    return ':' + (raw + bytes([-sum(raw) & 255])).hex().upper()


class Board:
    def __init__(self, mode='normal'):
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.bind(('127.0.0.1', 0))
        self.socket.settimeout(0.1)
        self.port = self.socket.getsockname()[1]
        self.mode = mode
        self.packets = []
        self.memory = bytearray([0xA5] * 0x18000)
        self.error = None
        self.stopping = threading.Event()
        self.thread = threading.Thread(target=self.run, daemon=True)

    def __enter__(self):
        self.thread.start()
        return self

    def __exit__(self, *args):
        self.stopping.set()
        self.thread.join(2)
        self.socket.close()
        if self.error:
            raise self.error

    def run(self):
        try:
            while not self.stopping.is_set():
                try:
                    packet, peer = self.socket.recvfrom(1024)
                except socket.timeout:
                    continue
                assert len(packet) == 256 and sum(packet) % 256 == 0
                self.packets.append(packet)
                command, length = packet[:2]
                address = int.from_bytes(packet[2:5], 'big')
                reply = bytearray(packet)
                if command == 1:
                    reply[8:13] = bytes([9 if self.mode == 'wrong-board' else 1, 2, 11, 1, 0])
                    reply[6] = 0
                    reply[6] = -sum(reply[:13]) & 255
                elif command == 4:
                    end = address + (length + 1) * 64
                    assert 0x800 <= address < end <= 0x18000
                    self.memory[address:end] = b'\xff' * (end - address)
                    if self.mode == 'erase-no-ack':
                        continue
                elif command == 2:
                    assert address >= 0x800 and address % 8 == 0 and length % 8 == 0
                    self.memory[address:address + length] = packet[8:8 + length]
                    if self.mode == 'drop-write-ack' and sum(p[0] == 2 for p in self.packets) == 1:
                        continue
                elif command == 6:
                    assert packet[:6] == bytes.fromhex('060000001300')
                    if self.mode == 'finish-no-ack':
                        continue
                else:
                    raise AssertionError('Unexpected command')
                if command != 1:
                    # Captured ACK tails contain overwritten NIC memory, not a
                    # checksummed echo of every programmed byte.
                    reply[214:] = b'\xa7' * 42
                if self.mode == 'stale-ack' and command == 2:
                    stale = bytearray(reply)
                    stale[4] ^= 8
                    self.socket.sendto(stale, peer)
                    self.socket.sendto(b'short', peer)
                self.socket.sendto(reply, peer)
        except Exception as error:
            self.error = error


class Tests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.hex = self.root / 'image.hex'
        self.data = bytes(range(256)) * 2
        self.hex.write_text('\n'.join(record(0x800 + i, 0, self.data[i:i + 16])
                                     for i in range(0, len(self.data), 16)) + '\n' + record(0, 1, b'') + '\n')

    def tearDown(self):
        self.directory.cleanup()

    def run_cli(self, *args, env=None):
        prefix = [OPTIONS.runner] if OPTIONS.runner else []
        return subprocess.run([*prefix, BINARY, *map(str, args)], capture_output=True, text=True,
                              timeout=12, env=env)

    def flash(self, board, *args):
        return self.run_cli('flash', self.hex, '--host', '127.0.0.1', '--port', board.port,
                            '--timeout-ms', '80', '--attempts', '3', '--wait-seconds', '1', *args)

    def test_normal_flash_preserves_boot_and_erases_unused_app(self):
        with Board() as board:
            result = self.flash(board)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(board.memory[:0x800], b'\xa5' * 0x800)
            self.assertEqual(board.memory[0x800:0xa00], self.data)
            self.assertEqual(board.memory[0xa00:], b'\xff' * (0x18000 - 0xa00))
            self.assertEqual([p[0] for p in board.packets], [1] + [4]*6 + [2]*3 + [6])

    def test_lost_program_ack_retries_without_restarting_erase(self):
        with Board('drop-write-ack') as board:
            result = self.flash(board)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(sum(p[0] == 4 for p in board.packets), 6)
            writes = [p for p in board.packets if p[0] == 2]
            self.assertEqual(len(writes), 4)
            self.assertEqual(writes[0], writes[1])

    def test_stale_and_truncated_acks_are_ignored(self):
        with Board('stale-ack') as board:
            result = self.flash(board)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_wrong_board_stops_before_erase(self):
        with Board('wrong-board') as board:
            result = self.flash(board)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual([p[0] for p in board.packets], [1])

    def test_persistent_erase_failure_is_bounded_and_no_program_follows(self):
        with Board('erase-no-ack') as board:
            result = self.flash(board)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual([p[0] for p in board.packets], [1, 4, 4, 4])
            self.assertIn('incomplete', result.stderr)

    def test_finish_failure_is_not_reported_as_success(self):
        with Board('finish-no-ack') as board:
            result = self.flash(board)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(sum(p[0] == 6 for p in board.packets), 3)
            self.assertEqual(sum(p[0] == 4 for p in board.packets), 6)

    def test_probe_never_erases(self):
        with Board() as board:
            result = self.run_cli('probe', '--host', '127.0.0.1', '--port', board.port)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual([p[0] for p in board.packets], [1])

    def test_reset_uses_environment_password_once(self):
        with Board() as board, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as reset:
            reset.bind(('127.0.0.1', 0)); reset.settimeout(2)
            env = os.environ.copy(); env['SBC_NETLOADER_PASSWORD'] = 'test-password'
            result = self.run_cli('probe', '--host', '127.0.0.1', '--port', board.port,
                                  '--reset', '--reset-port', reset.getsockname()[1], env=env)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(reset.recvfrom(256)[0], b'admin:test-password m=r')
            self.assertNotIn('test-password', result.stderr + result.stdout)

    def test_invalid_images_do_not_send_reset_or_bootloader_packets(self):
        good = self.hex.read_text()
        images = [good.replace(good[:11], good[:10] + 'Z', 1), good.rsplit(':00000001FF', 1)[0],
                  good + record(0x1000, 0, b'12345678') + '\n',
                  record(0x700, 0, b'12345678') + '\n' + record(0, 1, b''),
                  record(0, 4, bytes.fromhex('0030')) + '\n' + record(0, 0, b'AB') + '\n' + record(0, 1, b''),
                  good.replace(':00000001FF', record(0x800, 0, b'AB') + '\n:00000001FF')]
        with Board() as board:
            for content in images:
                self.hex.write_text(content)
                result = self.flash(board, '--reset')
                self.assertNotEqual(result.returncode, 0)
            self.assertEqual(board.packets, [])

    def test_sparse_hex_gaps_and_alignment_are_ff(self):
        self.hex.write_text(record(0x800, 0, b'ABCD') + '\n' + record(0x811, 0, b'Z') + '\n' + record(0, 1, b'') + '\n')
        with Board() as board:
            result = self.flash(board)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(board.memory[0x800:0x818], b'ABCD' + b'\xff'*13 + b'Z' + b'\xff'*6)

    def test_plan_is_offline_and_never_overwrites_input(self):
        original = self.hex.read_bytes()
        self.assertNotEqual(self.run_cli('plan', self.hex, '--packets', self.hex).returncode, 0)
        self.assertEqual(self.hex.read_bytes(), original)
        self.assertNotEqual(self.run_cli('plan', self.hex, '--reset').returncode, 0)

    @unittest.skipUnless(OPTIONS.reference, 'Pass --reference to check the real 32,000-byte image')
    def test_reference_plan_and_captured_packets(self):
        path = self.root / 'packets.bin'
        result = self.run_cli('plan', OPTIONS.reference, '--packets', path)
        self.assertEqual(result.returncode, 0, result.stderr)
        data = path.read_bytes()
        packets = [data[i:i+256] for i in range(0, len(data), 256)]
        self.assertEqual(len(packets), 137)
        self.assertTrue(all(len(p) == 256 and sum(p) % 256 == 0 for p in packets))
        writes = [p for p in packets if p[0] == 2]
        binary = b''.join(p[8:8+p[1]] for p in writes)
        self.assertEqual(hashlib.sha256(binary).hexdigest(),
                         '176cb61431ab2c0e41f5a99f6c63c1a9a31a7a5c39f0ca642cceba209208f503')
        for capture in OPTIONS.capture:
            output = subprocess.check_output([OPTIONS.tshark, '-r', str(capture), '-Y',
                        'udp.dstport==54211', '-T', 'fields', '-e', 'udp.payload'], text=True)
            captured = [bytes.fromhex(line.strip()) for line in output.splitlines()]
            captured = [p for p in captured if p[0] in (2, 4, 6)]
            self.assertEqual(len(captured), len(packets))
            for got, expected in zip(packets, captured):
                self.assertEqual(got[:6], expected[:6])
                if got[0] == 2:
                    self.assertEqual(got[8:8+got[1]], expected[8:8+expected[1]])
                else:
                    self.assertEqual(got, expected)


if __name__ == '__main__':
    unittest.main(argv=['test_uploader'], verbosity=2)
