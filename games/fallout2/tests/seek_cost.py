# Exercise actual FAT chain traversal on a fragmented, shared read-only file.
from pathlib import Path
import subprocess,tempfile
s=(Path(__file__).resolve().parents[4]/'nuttx/fs/fat/fs_fat32.c').read_text()
a=s.index('  /* Traverse the existing chain */',s.index('static int fat_get_sectors(')); b=s.index('  if (read)',a)
code="""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#define fs_heap_zalloc(n) calloc(1,n)
static int reads;
static int expected(int i){return (i*37)%120001+2;}
struct fs_t{int fs_nclusters;} fs0={120002},*fs=&fs0;
struct state {uint32_t *s_seek; int s_step;} state,*shared=&state;
static int fat_getcluster(struct fs_t *f,int c){reads++;return (c-2+37)%120001+2;}
static int get(int new_num_clu){int i,num_clu=90000,num_traversed=1,cluster=2,read=1;
"""+s[a:b]+"""
return cluster;}
int main(){assert(get(90000)==expected(89999)); reads=0;
for(int j=0;j<800;j++){int n=1+(j*7907)%90000;assert(get(n)==expected(n-1));}
printf("FAT links: %d\\n",reads);free(state.s_seek);return reads>800*24;}
"""
with tempfile.TemporaryDirectory() as work:
    subprocess.run(['gcc','-O2','-fsanitize=undefined,address','-no-pie','-x','c','-','-o',work+'/t'],input=code,text=True,check=True)
    subprocess.run([work+'/t'],check=True)