"""Compile the actual portable compatibility import from the engine."""
from pathlib import Path
import tempfile, subprocess
source=Path("tools/orbit_engine.cpp").read_text()
a=source.index("static void copy_compat_stream(")
b=source.index("static bool import_local_compat()",a)
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)/"test.cpp"
    p.write_text("""#include <cstdio>
#include <cstdint>
#include <memory>
#include <string>
#include <stdexcept>
#include <cstring>
#include <vector>
#include <cassert>
static void check_cancel(){}
"""+source[a:b]+"""
int main(int argc,char**argv){
 assert(argc==3);
 copy_compat_stream(argv[1],argv[2]);
 bool failed=false;try{copy_compat_stream(argv[1],"/dev/full");}catch(const std::runtime_error&){failed=true;}assert(failed);
 puts("Portable compatibility copy and write failure: PASS");
}
""")
    subprocess.run(["g++","-std=c++17","-Wall","-Wextra","-Werror",str(p),"-o",str(p.with_suffix(""))],check=True)
    src=Path(tmp)/"src";dest=Path(tmp)/"dest";src.write_bytes(bytes(range(251))*1400)
    subprocess.run([str(p.with_suffix("")),str(src),str(dest)],check=True)
    assert src.read_bytes()==dest.read_bytes()
