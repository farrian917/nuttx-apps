# Check the production quicksave branch with failed and successful writes.
from pathlib import Path
import subprocess, tempfile
src=(Path(__file__).resolve().parents[1]/'engine/loadsave.cc').read_text()
a=src.index('        int v6 = _QuickSnapShot();')
b=src.index('        if (_snapshotBuf != nullptr)',a)
code="""
int result;
int _QuickSnapShot() { return 1; }
int lsgPerformSaveGame() { return result; }
int test() {
"""+src[a:b]+"""
return v6; }
int main() {
  result = -1;
  if(test() != -1) return 1;
  result = 0;
  return test() != 0;
}
"""
with tempfile.TemporaryDirectory() as work:
    exe=work+'/quick'
    subprocess.run(['g++','-x','c++','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
    print('PASS quicksave success and error propagation')
