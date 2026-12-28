"""Usage: python3 tools/test_rom.py /path/to/t2.gen (host only)."""
from pathlib import Path
import hashlib, shutil, subprocess, sys, tempfile

app = Path(__file__).resolve().parents[1]
rom = Path(sys.argv[1]).resolve()
if hashlib.sha256(rom.read_bytes()).hexdigest() != '08ac0f65af6e8ef20e7371327f1fbfd5a2e7c359b65e45cd0a3ccc640ccef2ca':
    sys.exit('Expected Genesis T2 revision CRC32 2F75E896')
core = app.parent / 't2gen/src/musashi'
# The MCU-specific tables require external SDRAM. Use the existing original
# static-table sources on the host without modifying the t2gen checkout.
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    for name in ['m68kcpu.c','m68kcpu.h','m68kops.c','m68kfpu.c','m68kmmu.h']:
        shutil.copyfile(core / (name+'.bak'), work / name)
    (work / 'm68kops.h').write_text('void m68ki_build_opcode_table(void);\n')
    subprocess.run(['gcc','-O1','-DM68K_USE_64_BIT=1','-I',core,'-I',app/'src',
                    app/'tools/test_rom.c','m68kcpu.c','m68kops.c',core/'softfloat/softfloat.c',
                    '-lm','-o','oracle'], cwd=work, check=True)
    subprocess.run([work/'oracle',rom],cwd=work,check=True)
    subprocess.run(['gcc','-O1','-DM68K_USE_64_BIT=1','-I',core,'-I',core.parent,
                    '-I',app/'src',app/'tools/test_player.c',core.parent/'t2gen_vdp.c',
                    'm68kcpu.c','m68kops.c',core/'softfloat/softfloat.c',
                    '-lm','-o','player_trace'], cwd=work, check=True)
    subprocess.run([work/'player_trace',rom],cwd=work,check=True)
    subprocess.run(['gcc','-O3','-I',app/'src',app/'tools/test_scroll.c',
                    '-o','scroll'],cwd=work,check=True)
    subprocess.run([work/'scroll',rom],cwd=work,check=True)
    subprocess.run(['gcc','-O3','-I',app/'src',app/'tools/test_animation.c',
                    '-o','animation'],cwd=work,check=True)
    subprocess.run([work/'animation',rom],cwd=work,check=True)
    subprocess.run(['gcc','-O3','-I',app/'src',app/'tools/test_play.c',
                    '-o','play'],cwd=work,check=True)
    subprocess.run([work/'play',rom],cwd=work,check=True)
