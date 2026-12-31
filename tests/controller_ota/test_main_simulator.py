#!/usr/bin/env python3
"""Compare the isolated-bench simulator with the engineer's actual frame builders."""
import ast
import hashlib
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "scripts" / "canalyst_ota_sim"))
from simulate import MainControllerSimulator

script = Path(sys.argv[1])
firmware = Path(sys.argv[2]).read_bytes()
source = ast.parse(script.read_text(encoding="utf-8"))
names = {"build_trigger_frame1", "build_start_frame1", "build_trigger_version_frames", "build_batch_frame", "build_single_byte"}
builders = ast.Module(body=[
    node for node in source.body if isinstance(node, ast.FunctionDef) and node.name in names
], type_ignores=[])
namespace = {"CMD_START": 1, "CMD_DATA_BATCH": 7, "MAGIC_SUB_OTA": 0x5355}
exec(compile(builders, str(script), "exec"), namespace)
assert namespace["build_trigger_frame1"](len(firmware), 0)[1:3] == bytes.fromhex("53 55")
assert namespace["build_start_frame1"](len(firmware), 0)[1:3] == bytes.fromhex("53 55")
print("PASS: engineer script actually sends 53 55 in both start builders")
namespace["MAGIC_SUB_OTA"] = 0x5356  # user-confirmed main target; all other fields come from the script
sent, messages = [], []
sim = MainControllerSimulator(lambda i, d: sent.append((i, bytes(d))), firmware, messages.append)
trigger = namespace["build_trigger_frame1"](len(firmware), 0)
sim.handle(0x700, trigger)
assert sim.phase == "version" and not sent
for frame in namespace["build_trigger_version_frames"]("FPS100MCR01A01V03"):
    sim.handle(0x700, frame)
assert sim.phase == "start" and sent.pop()[1][0] == 0x25
sim.handle(0x700, namespace["build_start_frame1"](len(firmware), 0))
assert sim.phase == "digest" and sent.pop()[1][0] == 0
md5 = hashlib.md5(firmware).digest()
for index, chunk in enumerate((md5[:6], md5[6:12], md5[12:]), 1):
    sim.handle(0x700, bytes((2, index)) + chunk)
assert sim.phase == "header" and sent.pop()[1][0] == 0
wire = firmware + b"\xff" * (-len(firmware) % 8)
for batch, offset in enumerate(range(0, len(wire), 512)):
    chunk = wire[offset:offset+512]
    sim.handle(0x700, namespace["build_batch_frame"](batch+2, len(chunk)//8))
    assert sent.pop()[1][0] == 0
    for index in range(len(chunk)//8):
        sim.handle(0x710+index, chunk[index*8:(index+1)*8])
    response = sent.pop()[1]
    assert response[0] == 0x23 and int.from_bytes(response[1:5], "little") == min(offset+len(chunk), len(firmware))
    assert int.from_bytes(response[5:8], "little") == len(firmware)
sim.handle(0x700, namespace["build_single_byte"](3))
assert sim.success and sim.image == firmware and sent.pop()[1][0] == 0
assert any("长度和 MD5 校验通过" in line for line in messages)
print("PASS: full script-format main transfer, {} bytes, MD5 {}, exact BIN".format(len(firmware), md5.hex()))
wrong = MainControllerSimulator(lambda i, d: None, output=lambda m: None)
wrong.handle(0x700, bytes.fromhex("01 53 55 01 00 00 00 00"))
assert wrong.phase == "idle"
print("PASS: sub target is not accepted as main")
