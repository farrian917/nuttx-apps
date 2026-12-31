#!/usr/bin/env python3
"""Validate a real combined NuttX image. Run from nuttx/."""
from pathlib import Path
import struct, subprocess as sp, re, hashlib
rom=Path('nuttx.bin').read_bytes()
def tool(name,*args):return sp.check_output(['arm-none-eabi-'+name,*args,'nuttx'],text=True)
assert not tool('nm','-u').strip()
assert 'Tag_ABI_enum_size: small' in tool('readelf','-A')
s={name:int(addr,16) for addr,_,name in (row.split(maxsplit=2) for row in tool('nm').splitlines() if len(row.split())>=3)}
base=0x8000000
assert s['_vectors']==base and len(rom)<=2**21
sp0,rv=struct.unpack_from('<II',rom)
assert 0x24000000<=sp0<=0x24080000 and sp0%8==0 and rv==s['start']+1
assert '<__start>' in tool('objdump','-d','--start-address='+hex(rv-1),'--stop-address='+hex(rv+10))
assert s['ce_data']==0xc1a00000<s['ce_data_end']==s['ce_begin']<s['ce_end']<=0xc1c00000
assert s['ce_load']+s['ce_data_end']-s['ce_data']==base+len(rom)
assert s['ce_init_start']<s['ce_init_end']<=s['_sinit']
for addr in range(s['ce_init_start'],s['ce_init_end'],4):
 ptr=struct.unpack_from('<I',rom,addr-base)[0];assert ptr&1 and base<ptr<s['ce_init_start']
for symbol,expected in [('arm_addregion',['0x20000','0x30000000','<stm32_fmc_init>','0x1a00000','0xc0000000']),('ce_prepare',['<memcpy>','<memset>','blx']),('fallout2_main',['<ce_prepare>','<ce_native_main>']),('_Znwj',['<malloc>']),('_ZdlPv',['<free>'])]:
 code=tool('objdump','-d','--disassemble='+symbol)
 for word in expected:
  assert word in code,(symbol,word);code=code.split(word,1)[1]
# Check both the fixed and configurable Genesis SRAM2 layouts.
config = Path('.config').read_text().splitlines()
if any(line.startswith('CONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE=') for line in config):
 assert 'CONFIG_GAMES_SEGA_GENESIS_CACHE_START=0x30020000' in config
 assert 'CONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE=131072' in config
else:
 assert s['_st2_tile_cache']==s['g_v038_sram2_tile_cache']==0x30020000
 assert s['_et2_tile_cache']==0x30040000
pos=s['g_builtins']-base;commands={}
for i in range(128):
 ptr,prio,size,entry=struct.unpack_from('<4I',rom,pos+i*16)
 if ptr==0:break
 key=rom[ptr-base:ptr-base+48].split(b'\0')[0].decode();assert key not in commands
 commands[key]=(prio,size,entry)
else: raise ValueError('unterminated builtin registry')
for key in ['fallout2','sega']:
 assert commands[key][2]==s[key+'_main']+1
 print(key,commands[key][:2],hex(commands[key][2]))
assert commands['fallout2'][1]>=65536
assert 'fallout::falloutMain(' in tool('nm','-C')
print('reset',hex(rv),'SP',hex(sp0),'flash',len(rom),'spare',2**21-len(rom),'CE static',s['ce_end']-s['ce_data'],'gap',0xc1c00000-s['ce_end'],'above initial stack',0x24080000-sp0)
print('sha256',hashlib.sha256(rom).hexdigest())
