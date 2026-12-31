#!/usr/bin/env python3
"""Run the Windows logging loop with an in-memory CAN adapter."""
import hashlib
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts' / 'canalyst_ota_sim'))
import simulate_vendor

image = b'controller ota test'
size = len(image)
wire = image + b'\xff' * (-size % 8)
version = b'M-0123456789abcde'.ljust(18, b'\0')
md5 = hashlib.md5(image).digest()
start = b'\x01\x53\x56' + size.to_bytes(4, 'little') + b'\0'
frames = [(0x700, start)]
frames += [(0x700, bytes((6, i + 1)) + version[i*6:i*6+6]) for i in range(3)]
frames += [(0x700, start)]
frames += [(0x700, bytes((2, i + 1)) + part) for i, part in enumerate((md5[:6], md5[6:12], md5[12:]))]
frames += [(0x700, bytes((7, 2, 1, len(wire)//8)))]
frames += [(0x710 + i, wire[i*8:i*8+8]) for i in range(len(wire)//8)]
frames += [(0x700, bytes.fromhex('0300000000'))]

class FakeAdapter:
    def __init__(self, index, channel):
        self.incoming = list(frames)
    def open(self): pass
    def close(self): pass
    def send(self, can_id, data): pass
    def receive(self):
        if not self.incoming:
            raise KeyboardInterrupt
        return [self.incoming.pop(0)]

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    (folder / 'FSE100.bin').write_bytes(image)
    with patch.object(simulate_vendor, '__file__', str(folder / 'simulate_vendor.py')), \
         patch.object(simulate_vendor, 'VendorCan', FakeAdapter), \
         patch('builtins.input', return_value='YES'), \
         patch.object(simulate_vendor.time, 'sleep', return_value=None):
        trace = simulate_vendor.Trace()
        path = trace.path
        try:
            assert simulate_vendor.run(SimpleNamespace(device=0, channel=0, bin=None), trace) == 0
        finally:
            trace.close()
        log = path.read_text(encoding='utf-8')
        assert 'RX 平板->模拟器 ID=0x700 DLC=8 DATA=01 53 56' in log
        assert 'RX 平板->模拟器 ID=0x710 DLC=8 DATA=' in log
        assert 'TX 模拟器->平板 ID=0x7F0 DLC=8 DATA=' in log
        assert '模拟传输完成，长度和 MD5 校验通过' in log
        assert '收到的内容与指定 BIN 完全一致' in log
        assert '最终状态：done' in log
print('PASS: Windows runner writes complete TX/RX and success status to a log')
