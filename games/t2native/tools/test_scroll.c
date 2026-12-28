#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <sprites.h>
static struct level_map m;
static struct tile_bank t;
static uint8_t rom[1048576],view[320*224];
int main(int argc,char **argv){
 assert(argc==2); FILE *f=fopen(argv[1],"rb");assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
 memcpy(m.index,rom+MAP_INDEX,sizeof m.index);memcpy(m.packed,rom+MAP_PACKED,sizeof m.packed);
 for(unsigned i=0;i<24;i++)assert(level_block(&m,i));
 assert(tile_decode(&t,rom+tile_addr[0],0));tile_palette(&t,rom+0x8c81e);
 static uint8_t expected[320*224];
 struct tile_cache cache={0};
 unsigned lastx=0,lasty=0,lastarea=99;
 for(unsigned i=0;i<2048;i++) {
   unsigned area=i>=2000;
   unsigned x=i<1000?2*(i%609):i<1800?1216-(i-1000):i<2000?(i*319)%1217:i%193;
   unsigned y=i<600?31:(i*7)%33;
   if(i==2)x=lastx;
   static uint8_t prior[320*224];
   memcpy(prior,view,sizeof prior);
   int count=tile_scroll(&cache,&m,&t,area,x,y,view);
   assert(count>=0);
   assert(tile_view(&m,&t,area,x,y,expected));
   unsigned changed=0;
   for(unsigned j=0;j<sizeof view;j++)changed+=prior[j]!=view[j];
   if(changed>(unsigned)count){
     fprintf(stderr,"frame %u changed %u physical bytes, budget %d\n",i,changed,count);return 1;
   }
   for(unsigned line=0;line<224;line++){
     struct tile_row row=tile_scanline(&cache,line);
     assert(row.length>0 && row.length<=320);
     const uint8_t *ref=expected+320*line;
     uint8_t clean[320];
     assert(sprite_line(&cache,line,NULL,0,NULL,0,clean));
     assert(!memcmp(clean,ref,320));
   }
   unsigned dx=x>lastx?x-lastx:lastx-x,dy=y>lasty?y-lasty:lasty-y;
   unsigned overlap=area==lastarea && dx<320?(320-dx)*(224-dy):0;
   if(count!=(int)(sizeof view-overlap)){
     fprintf(stderr,"frame %u composed %d expected %zu\n",i,count,sizeof view-overlap);return 1;
   }
   lastx=x;lasty=y;lastarea=area;
 }
 assert(tile_scroll(&cache,&m,&t,0,1217,0,view)<0);
 assert(!tile_scanline(&cache,0).first);
 assert(tile_scroll(&cache,&m,&t,0,0,33,view)<0);
 assert(tile_scroll(&cache,&m,&t,0,0,0,view)==320*224);
 assert(tile_scroll(&cache,&m,&t,0,0,0,expected)==320*224);
 assert(!tile_scanline(&cache,224).first);
 cache.valid=0;
 assert(tile_scroll(&cache,&m,&t,0,0,0,expected)==320*224);
 puts("PASS 2048 ring frames, pixel budgets, bounds and invalidation");
 volatile unsigned check=0;
 for(unsigned mode=0;mode<2;mode++) {
   cache.valid=0;
   clock_t start=clock();
   for(unsigned i=0;i<2000;i++){
     unsigned step=i%1216,x=2*(step<=608?step:1216-step);
     if(mode)assert(tile_scroll(&cache,&m,&t,0,x,31,view)>=0);
     else assert(tile_view(&m,&t,0,x,31,view));
     if(mode){
       struct tile_row row=tile_scanline(&cache,i/320);
       unsigned col=i%320;
       check+=(col<row.length?row.first[col]:row.second[col-row.length])&63;
     } else check+=view[i];
   }
   printf("%s 2000 frames: %.2f ms checksum=%u\n",mode?"ring":"full",
          1000.0*(clock()-start)/CLOCKS_PER_SEC,check);check=0;
 }
}
