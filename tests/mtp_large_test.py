"""Stream real data through host-emulated MTP at 4 GiB boundaries.
No full-file allocation; speed refers only to the local pipe/disk, not USB.
"""
import hashlib, os, struct, subprocess, tempfile, time
from mtp_test import Host, PipePair, MPS, BIN, STORAGE, OK, CMD, DATA, RESP, mtp_str, object_info
def run(size, legacy=False, wire=None, manifest=False):
    with tempfile.TemporaryDirectory(dir=os.environ.get("MTP_TEST_DIR", ".")) as root:
        with tempfile.TemporaryFile() as logs:
            p = subprocess.Popen([BIN, root], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                 stderr=logs, env=dict(os.environ, MTP_MPS=str(MPS)))
            h=Host(PipePair(p))
            try:
                assert h.op(0x1002,(1,))[0] == OK
                name="boundary.bin"
                props=(struct.pack("<I I H H", 2,0,0xDC07,0xffff)+mtp_str(name)
                       +struct.pack("<I H H Q",0,0xDC04,8,size))
                if manifest:
                    expected = hashlib.sha256()
                    block = bytes(range(256))*4096
                    for start in range(0,size,len(block)):
                        expected.update(block[:min(len(block),size-start)])
                    with open(os.path.join(root,name+".ns2verify"),"w") as mf:
                        mf.write(f"NS2USB-VERIFY-1\n{size}\n{expected.hexdigest()}\n")
                if legacy:
                    rc, handles, _ = h.op(0x100C,(STORAGE,0),data_out=object_info(name,0xffffffff))
                else:
                    rc, handles, _ = h.op(0x9808,(STORAGE,0,0x3000,size>>32,size&0xffffffff),data_out=props)
                assert rc == OK, hex(rc)
                handle=handles[2]
                h.tid+=1
                header=struct.pack("<IHHI", wire if wire is not None else min(size+12,0xffffffff),DATA,0x100D,h.tid)
                # Send command and header together, then stream aligned frames.
                cmd=struct.pack("<IHHI",12,CMD,0x100D,h.tid)
                h.out_transfer(cmd if legacy else cmd+header)
                chunk=bytes(range(256))*(4096)
                sent=0; digest=hashlib.sha256(); t=time.monotonic()
                while sent<size:
                    start=sent%256
                    count=min(len(chunk)-(12 if legacy and not sent else 0),size-sent)
                    part=chunk if start==0 and count==len(chunk) else (chunk+chunk[:256])[start:start+count]
                    h.out_transfer(header+part if legacy and not sent else part); digest.update(part); sent+=len(part)
                if (size+(12 if legacy else 0))%MPS==0: h.out_transfer(b"")
                r=h.in_transfer()
                assert struct.unpack_from("<IHHI",r)[1:]==(RESP,OK,h.tid),r
                path=os.path.join(root,name)
                assert os.path.getsize(path)==size
                with open(path,"rb") as f: assert hashlib.file_digest(f,"sha256").digest()==digest.digest()
                print(f"{size} bytes upload + disk SHA-256: PASS ({size/(1<<20)/(time.monotonic()-t):.1f} MiB/s incl. hash)",flush=True)
                # Read full data back incrementally; hash without retaining it.
                h.tid+=1; h.out_transfer(struct.pack("<IHHII",16,CMD,0x1009,h.tid,handle))
                got=0; out=hashlib.sha256(); t=time.monotonic(); first=True
                while True:
                    n,=struct.unpack("<I",h._recvn(4)); frame=h._recvn(n)
                    if first:
                        assert struct.unpack_from("<IHHI",frame)==(min(size+12,0xffffffff),DATA,0x1009,h.tid)
                        frame=frame[12:]; first=False
                    got+=len(frame); out.update(frame)
                    if n%MPS or n==0: break
                assert got==size and out.digest()==digest.digest()
                assert struct.unpack_from("<IHHI",h.in_transfer())[1:]==(RESP,OK,h.tid)
                print(f"{size} bytes download + SHA-256: PASS ({size/(1<<20)/(time.monotonic()-t):.1f} MiB/s)",flush=True)
                p.stdin.close(); p.stdin=None; p.communicate(timeout=10); assert p.returncode==0
                logs.seek(0); log=logs.read(); assert b"runtime error" not in log and b"ERROR: AddressSanitizer" not in log
            finally:
                if p.poll() is None: p.kill(); p.communicate()
if __name__=="__main__":
    run((1<<32)-1, wire=11)
    run(1<<32, wire=0)
    run((1<<32)+1, wire=13)
    run((1<<32)+MPS-12, legacy=True, wire=11)
    run((1<<32)+1, legacy=True, wire=0)
    run((1<<32)+13, legacy=True, wire=25)
    run((1<<32)+MPS-12, legacy=True, wire=11, manifest=True)
    run((1<<32)+2)
