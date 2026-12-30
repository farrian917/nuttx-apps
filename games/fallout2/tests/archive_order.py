"""Exercise the production DAT binary search against each supplied entry."""
from pathlib import Path
import struct, subprocess, sys, tempfile
source=(Path(__file__).resolve().parents[1]/'engine/dfile.cc').read_text()
start=source.index('static int dbaseFindEntryByFilePath(',source.index('// 0x4E5D70'))
end=source.index('// 0x4E5D9C',start)
with tempfile.TemporaryDirectory() as work:
    cpp=Path(work)/'order.cc'
    cpp.write_text('#include <cstdlib>\n#include <cstdio>\n#include <vector>\n#include <string>\nstruct DBaseEntry { const char *path; };\n'+source[start:end]+r'''
int main() {
    char path[1024]; std::vector<std::string> names;
    while (fgets(path,sizeof(path),stdin)) names.emplace_back(path);
    std::vector<DBaseEntry> entries;
    for (auto& s:names) entries.push_back({s.c_str()});
    for (auto& s:names) if (!bsearch(s.c_str(),entries.data(),entries.size(),sizeof(DBaseEntry),dbaseFindEntryByFilePath)) {fprintf(stderr,"missing %s",s.c_str());return 1;}
}
''')
    exe=cpp.with_suffix('')
    subprocess.run(['g++','-std=c++17',str(cpp),'-o',str(exe)],check=True)
    for name in ['master.dat','critter.dat']:
        with (Path(sys.argv[1])/name).open('rb') as f:
            def word(): return struct.unpack('<I',f.read(4))[0]
            f.seek(-8,2); size=word(); f.seek(-8-size,2)
            paths=[]
            for i in range(word()):
                paths.append(f.read(word()).swapcase()+b'\n');f.seek(13,1)
            assert paths
            subprocess.run([str(exe)],input=b''.join(paths),check=True)
            print(name,len(paths),'lookups passed')
