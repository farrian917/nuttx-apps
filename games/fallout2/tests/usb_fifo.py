"""Run actual STM32 FIFO packing loops for unaligned full and tail packets."""
from pathlib import Path
import subprocess,tempfile
src=(Path(__file__).resolve().parents[4]/'nuttx/arch/arm/src/stm32h7/stm32_otghost.c').read_text()
tx=src[src.index('  src = ',src.index('/* Transfer all of the data into the Tx FIFO */')):src.index('  /* Increment the count of bytes "in-flight"')]
rx=src[src.index('            dest   = '):src.index('            stm32_pktdump("Received"')]
code=r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define MIN(x,y) ((x)<(y)?(x):(y))
#define STM32_OTG_DFIFO_HCH(n) 0
#define stm32_putreg(f,v) words[wr++]=(v)
#define stm32_getreg(f) words[rd++]
int main(void){
for(int off=0;off<4;off++)for(int n=1;n<=512;n++){
 uint32_t words[128]={0};int wr=0,rd=0,i,fifo,bcnt=n,bcnt32,buflen=n,buflen32=(n+3)/4;
 uint8_t input[520],output[520], *buffer=input+off;
 memset(output,0xa5,sizeof output);
 for(i=0;i<520;i++)input[i]=i+1;
 const volatile uint8_t *src;volatile uint8_t *dest;
"""+tx+rx.replace('priv->chan[chidx].buffer','output+off')+r"""
 assert(wr==buflen32 && rd==wr);
 assert(!memcmp(buffer,output+off,n));
 assert(output[off+n]==0xa5);
 if(n%4)assert((words[wr-1]>>(8*(n%4)))==0);
}}
"""
with tempfile.TemporaryDirectory() as work:
    exe=work+'/fifo'
    subprocess.run(['gcc','-fsanitize=undefined,address','-no-pie','-x','c','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
    print('PASS 2048 USB FIFO round trips')
