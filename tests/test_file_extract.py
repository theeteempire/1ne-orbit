from pathlib import Path
import io, tempfile, tarfile, zipfile, subprocess
with tempfile.TemporaryDirectory() as root:
    p=Path(root)
    with zipfile.ZipFile(p/'fixture.zip','w') as z:z.writestr('sub/sample.bin',b'sample!')
    with zipfile.ZipFile(p/'bad.zip','w') as z:z.writestr('../outside.bin',b'no')
    for suffix,mode in [('.tar','w'),('.tar.gz','w:gz'),('.tar.xz','w:xz')]:
        with tarfile.open(p/('fixture'+suffix),mode) as t:
            header=tarfile.TarInfo('sub/sample.bin');header.size=7;t.addfile(header,io.BytesIO(b'sample!'))
    subprocess.run(['./test_file_extract',root],check=True)
