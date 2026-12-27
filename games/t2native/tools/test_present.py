"""Run the production scaler on Linux without a NuttX display driver."""
from pathlib import Path
import subprocess, tempfile

src = (Path(__file__).resolve().parents[1] / 'src/main.c').read_text()
code = r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
static uint8_t fb[1040*600], pixels[320*224], prev[320*224];
static size_t reads, writes;
static int in_fb(const void *p) {
  return (uintptr_t)p-(uintptr_t)fb < sizeof fb;
}
static void *copy(void *to,const void *from,size_t n) {
  if(in_fb(from)) reads+=n;
  if(in_fb(to)) writes+=n;
  return memcpy(to,from,n);
}
#define memcpy copy
"""
code += src[src.index('#define GAME_W'):src.index('static int init_display')]
code += src[src.index('#define VIEW_W'):src.index('static void clear_borders')]
code += r"""
#include "intro_assets.h"
"""
code += src[src.index('static int lz4_decode'):src.index('/* Original VDP')]
code += r"""
int main(void) {
  struct display_s d={.logical=pixels,.fb=fb,.stride=1040};
  d.previous=prev;
  memset(fb,0xa5,sizeof fb);
  for(int n=0;n<10;n++) {
    if(n==0 || n==6) for(int i=0;i<PIXELS;i++) pixels[i]=(i*37+i/320+n)&255;
    if(n==2) pixels[0]^=1;
    if(n==3) pixels[PIXELS-1]^=1;
    if(n==4) pixels[12345]^=1;
    if(n==5) memset(pixels,0,sizeof pixels);
    if(n==8) d.previous=NULL;
    reads=writes=0;
    present(&d);
    for(int y=0;y<600;y++) for(int x=0;x<1040;x++) {
      int v=0xa5;
      if(x>=112 && x<912 && y>=20 && y<580)
        v=pixels[(y-20)*2/5*320+(x-112)*2/5];
      assert(fb[y*1040+x]==v);
    }
    printf("frame %d: reads=%zu writes=%zu\n",n,reads,writes);
    if(n==0 && writes!=448000) return 1;
    if(n==1 && (reads || writes)) return 2;
    if(n>=2 && n<=4 && (!writes || writes>60)) return 3;
    if(n>=2 && reads) return 4;
  }
  static uint8_t decoded[PIXELS];
  memset(pixels,0,sizeof pixels);
  d.previous=prev; d.valid=false;
  reads=writes=0;
  for(unsigned n=0;n<t2_intro_frame_count;n++) {
    const struct t2_intro_frame_s *f=&t2_intro_frames[n];
    assert(f->offset<=t2_intro_blob_len && f->size<=t2_intro_blob_len-f->offset);
    assert(!lz4_decode(t2_intro_blob+f->offset,f->size,decoded,PIXELS));
    for(int i=0;i<PIXELS;i++) pixels[i]=f->keyframe?decoded[i]:pixels[i]^decoded[i];
    present(&d);
    for(int y=0;y<560;y++) for(int x=0;x<800;x++)
      assert(fb[(20+y)*1040+112+x]==pixels[y*2/5*320+x*2/5]);
  }
  printf("intro: %u frames, %zu bytes written vs %zu, %zu reads\n",
         t2_intro_frame_count,writes,(size_t)t2_intro_frame_count*448000,reads);
  assert(!reads && writes < (size_t)t2_intro_frame_count*448000);
  return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = str(Path(tmp) / 'check')
    subprocess.run(['gcc','-O2','-fsanitize=undefined,address','-no-pie','-I',str(Path(__file__).resolve().parents[1]/'src'),str(Path(__file__).resolve().parents[1]/'src/intro_assets.c'),'-x','c','-','-o',exe], input=code, text=True, check=True)
    subprocess.run([exe],check=True)