"""Exercise production cache lookup and L8 shading without a game archive."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]/'engine'
def body(name,signature):
    src=(root/name).read_text()
    start=src.rindex(signature)
    return src[start:src.index('\n}',start)+2]
# Count strided accesses separately from the compact full-light column.
rebuild = 'static void rebuildFullLight()'
setup = body('color.cc', rebuild)
blit = body('object.cc','void _dark_trans_buf_to_buf(')
# Count per-pixel transparency tests, not word probes or emitted stores.
assert 'if (c != 0)' in blit
blit = blit.replace('if (c != 0)', 'if (++scalarTests, c != 0)')
src=r"""
#include <cassert>
#include <cstring>
#include <cstdint>
#include <cstdio>
static unsigned probes;
struct Entry {int key;};
struct Table { Entry *items[1024]; Entry* operator[](int i){probes++; return items[i];} };
struct Cache {int entriesLength;Table entries;};
static unsigned strided, scalarTests;
struct Shades {
 unsigned char data[256][256];
 unsigned char* operator[](int i){ ++strided; return data[i]; }
} intensityColorTable;
static unsigned char fullLight[256];
static const unsigned char* gFullLight;
"""+setup+r"""
"""+body('cache.cc','static int cacheFindIndexForKey(')+'\n'+blit+r"""
int main(){
 Cache c{};Entry e[1024];unsigned worst=0;
 for(int n: {0,1,7,64,1024}){
  c.entriesLength=n;
  for(int i=0;i<n;++i){e[i].key=2*i;c.entries.items[i]=&e[i];}
  for(int k=-1;k<=2*n;++k){int pos=-1;probes=0;
   int rc=cacheFindIndexForKey(&c,k,&pos);
   assert(pos==(k+1)/2 && rc==((k>=0 && k<2*n && !(k&1))?2:3));
   if(probes>worst)worst=probes;
  }
 }
 int slot;
 assert(cacheFindIndexForKey(&c, 134, &slot)==2 && slot==67);
 probes=0;
 assert(cacheFindIndexForKey(&c, 134, &slot)==2 && slot==67);
 printf("repeat probes=%u\n", probes);
 if(probes!=1)return 2;
 // A removed entry shifts positions; a shorter table invalidates the slot.
 c.entriesLength=1023;
 for(int i=0;i<1023;i++)c.entries.items[i]=&e[i+1];
 assert(cacheFindIndexForKey(&c, 134, &slot)==2 && slot==66);
 c.entriesLength=2;
 assert(cacheFindIndexForKey(&c, 134, &slot)==3 && slot==2);
 unsigned char src[900],d[1200],ref[1200];
 for(int i=0;i<256;i++)for(int j=0;j<256;j++)intensityColorTable[i][j]=(i*3+j)%256;
 // Before the first palette load use the original table.
 src[0]=1;
 _dark_trans_buf_to_buf(src,1,1,1,d,0,0,1,65536);
 assert(d[0]==131);
 // Switch palettes twice, including colors that map to zero. Transparent
 // inputs leave the sentinel untouched; cycling indices bypass remapping.
 for(int bias: {11, 0}){
  for(int i=0;i<256;i++)intensityColorTable[i][128]=(i*3+128+bias)%256;
  rebuildFullLight();
  for(int i=0;i<256;i++)src[i]=i;
  memset(d,42,sizeof d);
  strided=0;
  _dark_trans_buf_to_buf(src,256,1,256,d,0,0,256,65536);
  assert(d[0]==42);
  for(int i=1;i<256;i++)assert(d[i]==(i<229?(i*3+128+bias)%256:i));
  printf("full-light strided reads=%u\n",strided);
  if(strided)return 3;
 }
 memset(src,0,sizeof src);
 memset(d,42,sizeof d);
 scalarTests=0;
 _dark_trans_buf_to_buf(src+1,95,8,101,d,4,1,113,65536);
 for(auto v:d)assert(v==42);
 printf("transparent scalar tests=%u\n",scalarTests);
#ifdef CE_TEST_L8_WORD_SKIP
 if(scalarTests>8*3)return 4;
#else
 if(scalarTests!=8*95)return 4;
#endif
 for(int i=0;i<900;i++)src[i]=(i%31<12)?0:(i*17)%256;
 for(int w=1;w<=96;w++)for(int off=0;off<4;off++)for(int l=0;l<=128;l+=8){
  memset(d,42,sizeof d);memcpy(ref,d,sizeof d);
  for(int y=0;y<8;y++)for(int x=0;x<w;x++){auto v=src[off+y*101+x];if(v)ref[4+x+(1+y)*113]=v<229?intensityColorTable[v][l]:v;}
  _dark_trans_buf_to_buf(src+off,w,8,101,d,4,1,113,l*512);
  assert(!memcmp(ref,d,sizeof d));
 }
 printf("all pixels and positions passed; maximum probes=%u\n",worst);
 return worst>11;
}
"""
with tempfile.TemporaryDirectory() as work:
    exe=work+'/check'
    for flags in ([], ['-DCE_TEST_L8_WORD_SKIP']):
        subprocess.run(['g++',*flags,'-include','initializer_list','-O2','-fsanitize=undefined,address','-no-pie','-x','c++','-','-o',exe],input=src,text=True,check=True)
        subprocess.run([exe],check=True)
