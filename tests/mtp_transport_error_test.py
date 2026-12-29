"""Inject a backend failure after real payload; require clean fresh session."""
import os, struct, subprocess, tempfile, time
from mtp_test import Host, PipePair, MPS, BIN, STORAGE, OK, CMD, DATA, mtp_str
with tempfile.TemporaryDirectory() as root, tempfile.TemporaryFile() as logs:
    p = subprocess.Popen([BIN, root], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=logs, env=dict(os.environ, MTP_MPS=str(MPS), MTP_TEST_FAULT_FRAME="1"))
    h = Host(PipePair(p))
    try:
        assert h.op(0x1002, (1,))[0] == OK
        size = 64 << 20
        props = (struct.pack('<IIHH',2,0,0xDC07,0xffff) + mtp_str('transport-error.bin')
                 + struct.pack('<IHHQ',0,0xDC04,8,size))
        assert h.op(0x9808,(STORAGE,0,0x3000,0,size),data_out=props)[0] == OK
        h.tid += 1
        h.out_transfer(struct.pack('<IHHI',12,CMD,0x100D,h.tid)
                       + struct.pack('<IHHI',size+12,DATA,0x100D,h.tid))
        for _ in range(24):
            h.out_transfer(bytes(1<<20))
        # Special opt-in transport-test frame, not an actual MTP packet.
        p.stdin.write(struct.pack('<I',0xffffffff)); p.stdin.flush()
        deadline = time.monotonic()+8
        while os.listdir(root) and time.monotonic()<deadline: time.sleep(.025)
        assert not os.listdir(root), "partial file remains"
        assert h.op(0x1004)[0] == 0x2003, "old session accepted"
        assert h.op(0x1002,(2,))[0] == OK
        assert h.op(0x1004)[0] == OK
        p.stdin.close(); p.stdin=None; p.communicate(timeout=10)
        assert p.returncode==0
        logs.seek(0); log=logs.read()
        assert b'r=-4' in log and b'USB link reset' in log
        assert b'AddressSanitizer' not in log and b'runtime error' not in log
        print("PASS: real transport error after 24 MiB, partial removed, fresh MTP session works")
    finally:
        if p.poll() is None: p.kill(); p.communicate()
