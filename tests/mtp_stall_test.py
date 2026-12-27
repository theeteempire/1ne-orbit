"""Simulate a stalled host mid-file. This is not a physical USB test."""
import os, struct, subprocess, tempfile, time
from mtp_test import Host, PipePair, MPS, BIN, STORAGE, OK, CMD, DATA, mtp_str
with tempfile.TemporaryDirectory() as root, tempfile.TemporaryFile() as logs:
    p = subprocess.Popen([BIN, root], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=logs, env=dict(os.environ, MTP_MPS=str(MPS)))
    h = Host(PipePair(p))
    try:
        assert h.op(0x1002, (1,))[0] == OK
        size = 64 << 20
        props = (struct.pack('<IIHH',2,0,0xDC07,0xffff) + mtp_str('stall.bin')
                 + struct.pack('<IHHQ',0,0xDC04,8,size))
        assert h.op(0x9808,(STORAGE,0,0x3000,0,size),data_out=props)[0] == OK
        h.tid += 1
        h.out_transfer(struct.pack('<IHHI',12,CMD,0x100D,h.tid)
                       + struct.pack('<IHHI',size+12,DATA,0x100D,h.tid))
        for _ in range(32):
            h.out_transfer(bytes(1<<20))
        start=time.monotonic()
        assert any(n.endswith('.part') for n in os.listdir(root))
        while os.listdir(root) and time.monotonic()-start < 75:
            time.sleep(.25)
        assert not os.listdir(root)
        elapsed = time.monotonic()-start
        assert 58 <= elapsed < 75, elapsed
        # A new session is required; the command pipe emulates reconnection.
        assert h.op(0x1004)[0] == 0x2003
        assert h.op(0x1002,(2,))[0] == OK
        assert h.op(0x1004)[0] == OK
        p.stdin.close(); p.stdin=None
        p.communicate(timeout=10)
        assert p.returncode==0
        logs.seek(0)
        log=logs.read()
        assert b'r=-1' in log and b'USB link reset' in log
        assert b'AddressSanitizer' not in log and b'runtime error' not in log
        print(f'STALL PASS: {elapsed:.2f}s, staging removed, fresh session works')
    finally:
        if p.poll() is None: p.kill(); p.communicate()
