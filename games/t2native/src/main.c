/* T2NATIVE V1.5: ROM-authentic captured intro, native Cortex-M7 playback.
 * Capture was performed OFFLINE using the original ROM and Musashi/VDP.
 * Intro playback needs no ROM. Native level diagnostics read /mnt/t2.gen.
 */
#include <nuttx/config.h>
#include <nuttx/video/fb.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <poll.h>
#include <stdbool.h>
#include "intro_assets.h"
#include "game_assets.h"
#include "sim.h"
#include "collision.h"
#include "rom_check.h"
#include "behavior_check.h"
#include "move_check.h"
#include "terrain.h"
#include "world.h"
#include "play.h"
#include <nuttx/crc32.h>
#define GAME_W 320
#define GAME_H 224
#define PIXELS (GAME_W*GAME_H)

struct display_s {
  int fd,w,h,stride;
  uint8_t *fb,*logical,*previous;
  bool valid;
};
static int init_display(struct display_s *d)
{
  struct fb_videoinfo_s vi;
  struct fb_planeinfo_s pi;
  d->fd=open("/dev/fb0",O_RDWR);
  if(d->fd<0) {perror("T2NATIVE open /dev/fb0");return -1;}
  if(ioctl(d->fd,FBIOGET_VIDEOINFO,(unsigned long)(uintptr_t)&vi)<0 ||
     ioctl(d->fd,FBIOGET_PLANEINFO,(unsigned long)(uintptr_t)&pi)<0)
    {perror("T2NATIVE framebuffer ioctl");return -1;}
  d->w=vi.xres;d->h=vi.yres;d->stride=pi.stride;d->fb=pi.fbmem;
  if(d->w!=1024 || d->h!=600 || pi.bpp!=8 || d->stride<d->w ||
     pi.fblen<(size_t)d->stride*d->h || !d->fb)
    {printf("T2NATIVE: unsupported framebuffer %dx%d %ubpp stride=%d\n",
            d->w,d->h,(unsigned)pi.bpp,d->stride);return -1;}
  d->logical=malloc(PIXELS);
  if(!d->logical){printf("T2NATIVE: no 320x224 backbuffer\n");return -1;}
#ifdef FBIOPUT_CMAP
  uint8_t r[256],g[256],b[256];
  for(unsigned i=0;i<256;i++){
    r[i]=(uint8_t)(((i>>5)&7u)*255u/7u);
    g[i]=(uint8_t)(((i>>2)&7u)*255u/7u);
    b[i]=(uint8_t)((i&3u)*255u/3u);
  }
  struct fb_cmap_s cmap={0};cmap.first=0;cmap.len=256;
  cmap.red=r;cmap.green=g;cmap.blue=b;
  if(ioctl(d->fd,FBIOPUT_CMAP,(unsigned long)(uintptr_t)&cmap)<0)
    {perror("T2NATIVE FBIOPUT_CMAP");return -1;}
#else
  printf("T2NATIVE: FBIOPUT_CMAP unavailable\n");return -1;
#endif
  printf("T2NATIVE V1.5: FB %dx%d 8bpp stride=%d at %p, viewport %dx%d centered at %d,%d\n",d->w,d->h,d->stride,d->fb,800,560,112,20);
  return 0;
}
/* Centered 800x560 viewport (320x224 at 2.5x), with 112px horizontal
 * and 20px vertical black borders on the 1024x600 LTDC framebuffer.
 * Compare aligned groups of 8 pixels (20 output bytes). Assumes this
 * app owns the same framebuffer throughout playback and gameplay.
 */
#define VIEW_W 800
#define VIEW_H 560
#define VIEW_X ((1024-VIEW_W)/2)
#define VIEW_Y ((600-VIEW_H)/2)
static void present(struct display_s *d)
{
  _Alignas(4) uint8_t expanded[VIEW_W];
  for(int y=0;y<GAME_H;y++)
    {
      const uint8_t *src=d->logical+y*GAME_W;
      int lo=0,hi=GAME_W;
      if(d->previous)
        {
          uint8_t *old=d->previous+y*GAME_W;
          if(d->valid)
            {
              if(!memcmp(src,old,GAME_W))continue;
              while(lo<hi && !memcmp(src+lo,old+lo,8))lo+=8;
              while(hi>lo && !memcmp(src+hi-8,old+hi-8,8))hi-=8;
            }
          memcpy(old+lo,src+lo,hi-lo);
        }
      for(int x=lo;x<hi;x+=2)
        {
          int o=(x-lo)/2*5;
          expanded[o]=expanded[o+1]=expanded[o+2]=src[x];
          expanded[o+3]=expanded[o+4]=src[x+1];
        }
      /* Even rows repeat three times, odd rows twice. Never read LTDC RAM. */
      int dy=VIEW_Y+(y*5+1)/2;
      size_t len=(hi-lo)/2*5;
      uint8_t *dst=d->fb+(size_t)dy*d->stride+VIEW_X+lo/2*5;
      memcpy(dst,expanded,len);
      memcpy(dst+d->stride,expanded,len);
      if(!(y&1))memcpy(dst+2*d->stride,expanded,len);
    }
  d->valid=d->previous!=NULL;
}
static void clear_borders(struct display_s *d)
{
  for(int y=0;y<d->h;y++)
    {
      uint8_t *row=d->fb+(size_t)y*d->stride;
      if(y<VIEW_Y || y>=VIEW_Y+VIEW_H)memset(row,0,d->w);
      else
        {
          memset(row,0,VIEW_X);
          memset(row+VIEW_X+VIEW_W,0,d->w-VIEW_X-VIEW_W);
        }
    }
}
/* Minimal LZ4 raw-block decoder. Bounds checks prevent corrupt data writes.
 * Each frame expands to exactly 320*224 bytes, either absolute or XOR delta.
 */
static int lz4_decode(const uint8_t *src,size_t size,uint8_t *dst,size_t cap)
{
  size_t ip=0,op=0;
  while(ip<size){
    uint8_t token=src[ip++];size_t lit=token>>4;
    if(lit==15){unsigned v;do{if(ip>=size)return -1;v=src[ip++];lit+=v;}while(v==255);}
    if(lit>size-ip || lit>cap-op)return -1;
    memcpy(dst+op,src+ip,lit);ip+=lit;op+=lit;
    if(ip==size)break;
    if(ip+2>size)return -1;
    unsigned dist=(unsigned)src[ip]|((unsigned)src[ip+1]<<8);ip+=2;
    if(!dist || dist>op)return -1;
    size_t match=(token&15u)+4u;
    if((token&15u)==15u){unsigned v;do{if(ip>=size)return -1;v=src[ip++];match+=v;}while(v==255);}
    if(match>cap-op)return -1;
    for(size_t j=0;j<match;j++)dst[op+j]=dst[op+j-dist];
    op+=match;
  }
  return op==cap?0:-1;
}
/* Original VDP sample numbers are nonuniform. Preserve their gaps.
 * Default 25 percent deliberately slows sparse captures by 4x.
 */
#ifndef T2_INTRO_SPEED_PERCENT
#  define T2_INTRO_SPEED_PERCENT 25u
#endif
#if T2_INTRO_SPEED_PERCENT < 1 || T2_INTRO_SPEED_PERCENT > 400
#  error "T2_INTRO_SPEED_PERCENT must be 1..400"
#endif
static uint64_t monotonic_ns(void)
{
  struct timespec ts;
  if(clock_gettime(CLOCK_MONOTONIC,&ts)<0)return 0;
  return (uint64_t)ts.tv_sec*1000000000ull+(uint64_t)ts.tv_nsec;
}
static void wait_until(uint64_t deadline)
{
  for(;;)
    {
      uint64_t now=monotonic_ns();
      if(!now || now>=deadline)break;
      uint64_t remain=deadline-now;
      struct timespec ts={(time_t)(remain/1000000000ull),(long)(remain%1000000000ull)};
      if(nanosleep(&ts,NULL)<0 && errno!=EINTR)break;
    }
}
static int play_intro(struct display_s *d)
{
  uint8_t *decoded=malloc(PIXELS);
  if(!decoded){printf("T2NATIVE: no frame decode buffer\n");return -1;}
  memset(d->logical,0,PIXELS);
  clear_borders(d);
  uint64_t start=monotonic_ns();
  uint64_t max_render_ns=0;
  unsigned late_frames=0;
  unsigned first=t2_intro_frames[0].sample;
  for(unsigned i=0;i<t2_intro_frame_count;i++){
    uint64_t render_start=monotonic_ns();
    const struct t2_intro_frame_s *fr=&t2_intro_frames[i];
    if(fr->offset>t2_intro_blob_len || fr->size>t2_intro_blob_len-fr->offset ||
       lz4_decode(t2_intro_blob+fr->offset,fr->size,decoded,PIXELS)<0){
      printf("T2NATIVE: damaged intro asset %u\n",i);free(decoded);return -1;
    }
    if(fr->keyframe)memcpy(d->logical,decoded,PIXELS);
    else for(unsigned p=0;p<PIXELS;p++)d->logical[p]^=decoded[p];
    present(d);
    uint64_t render_ns=monotonic_ns()-render_start;
    if(render_ns>max_render_ns)max_render_ns=render_ns;
    /* Absolute deadlines avoid accumulated timing drift. */
    unsigned next=(i+1<t2_intro_frame_count)
      ?t2_intro_frames[i+1].sample:fr->sample+180u;
    uint64_t deadline=start+((uint64_t)(next-first)*1000000000ull*100ull)/(60ull*T2_INTRO_SPEED_PERCENT);
    if(monotonic_ns()>deadline)late_frames++;
    if(i==0 || i%10==0 || i+1==t2_intro_frame_count)
      printf("T2NATIVE V1.5: original ROM frame %u/%u snapshot=%u\n",
             i+1,t2_intro_frame_count,fr->sample);
    wait_until(deadline);
  }
  printf("T2NATIVE V1.5: intro diagnostics: max_decode_present=%lu ms late_frames=%u/%u\n",
         (unsigned long)(max_render_ns/1000000ull),late_frames,t2_intro_frame_count);
  free(decoded);
  return 0;
}

/* T2NATIVE V1.5: original ROM-derived gameplay graphics.
 * Background: VDP capture frame 530 (first level, no player visible).
 * Character: exact changed pixels between VDP frames 530 and 700.
 * All game physics, controls, composition and projectiles are native.
 */
static int read_key(int timeout_ms)
{
  struct pollfd p={.fd=STDIN_FILENO,.events=POLLIN};
  if(poll(&p,1,timeout_ms)<=0 || !(p.revents&POLLIN))return -1;
  unsigned char ch;
  return read(STDIN_FILENO,&ch,1)==1?(int)ch:-1;
}
static void rect(struct display_s *d,int x,int y,int w,int h,uint8_t color)
{
  if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
  if(x>=GAME_W || y>=GAME_H || w<=0 || h<=0)return;
  if(w>GAME_W-x)w=GAME_W-x;
  if(h>GAME_H-y)h=GAME_H-y;
  for(int row=0;row<h;row++)memset(d->logical+(size_t)(y+row)*GAME_W+x,color,(size_t)w);
}
static void blit_player(struct display_s *d,const uint8_t *pixels,
                        const uint8_t *mask,int px,int py,bool facing_left)
{
  for(int sy=0;sy<T2_PLAYER_H;sy++)
    {
      int y=py+sy;
      if(y<0||y>=GAME_H)continue;
      for(int sx=0;sx<T2_PLAYER_W;sx++)
        {
          int x=px+sx;
          if(x<0||x>=GAME_W)continue;
          int ix=sy*T2_PLAYER_W+(facing_left?(T2_PLAYER_W-1-sx):sx);
          if(mask[ix])d->logical[y*GAME_W+x]=pixels[ix];
        }
    }
}
static void gameplay(struct display_s *d, bool scroll)
{
  const size_t sprite_bytes=(size_t)T2_PLAYER_W*T2_PLAYER_H;
  const size_t all_sprite_bytes=sprite_bytes*2*T2_PLAYER_FRAME_COUNT;
  uint8_t *background=malloc(PIXELS);
  struct tilemap *map=scroll ? malloc(sizeof(*map)) : NULL;
  uint8_t *sprite=malloc(all_sprite_bytes);
  if(!background||!sprite || (scroll && !map) ||
     (!scroll && lz4_decode(t2_stage_lz4,t2_stage_lz4_size,background,PIXELS)<0) ||
     lz4_decode(t2_player_lz4,t2_player_lz4_size,sprite,all_sprite_bytes)<0)
    {
      printf("T2NATIVE V1.5: gameplay asset decode failed\n");
      free(map);free(background);free(sprite);return;
    }
  const int width=scroll ? MAP_WIDTH : GAME_W;
  int camera=0, cached=-1, drive=0;
  unsigned scroll_frames=0;
  if(scroll)
    {
      map_init(map);
      clear_borders(d);
      printf("Night Dock: %dx224, j/l cruise left/right, k stop, p position\n",width);
    }
  else printf("T2NATIVE V1.5: VDP plane background + SAT-reconstructed T-800 sprites loaded\n");
  printf("T2NATIVE V1.5: a/d move, w jump, f fire, q exit (serial may require Enter)\n");
  struct sim state=sim_start(T2_PLAYER_ORIGIN_X,scroll ? 13*16-DOCK_FOOT : T2_PLAYER_ORIGIN_Y);
  unsigned ticks=0,frames=0,late=0;
  unsigned remainder=0;
  uint64_t start=monotonic_ns(),next=start,max_work=0;
  for(;;)
    {
      uint64_t begin=monotonic_ns();
      int key;
      while((key=read_key(0))>=0)
        {
          if(key=='q'||key=='Q')goto done;
          if(scroll)
            {
              if(key=='j')drive=-2;
              if(key=='l')drive=2;
              if(key=='k'||key=='a'||key=='d'||key=='A'||key=='D')drive=0;
              if(drive)state.left=drive<0;
              if(key=='p')
                printf("dock x=%d y=%d supported=%d hits=%u landings=%u\n",
                       state.x,state.y,dock_supported(map,&state),state.hits,state.landings);
              dock_input(map,&state,key);
              continue;
            }
          sim_input(&state,key,width,T2_PLAYER_W,T2_PLAYER_H);
        }
      /* Catch up fixed simulation ticks without redrawing stale frames. */
      do
        {
          if(scroll)
            {
              dock_tick(map,&state,drive);
              camera=camera_follow(camera,state.x+T2_PLAYER_W/2);
            }
          else sim_step(&state,width);
          ticks++;
          /* Carry sixtieths of a nanosecond independently of ticks. */
          next+=1000000000u/60;
          remainder+=1000000000u%60;
          if(remainder>=60)
            {
              remainder-=60;
              next++;
            }
        }
      while(next<=begin);
      if(scroll && camera!=cached)
        {
          map_draw(map,background,camera);
          cached=camera;
          scroll_frames++;
        }
      memcpy(d->logical,background,PIXELS);
      const uint8_t *frame=sprite+state.pose*2u*sprite_bytes;
      blit_player(d,frame,frame+sprite_bytes,state.x-camera,state.y,state.left!=0);
      if(state.bx>=0)rect(d,state.bx-camera,state.by,5,2,0xfc);
      present(d);
      uint64_t end=monotonic_ns();
      if(end-begin>max_work)max_work=end-begin;
      if(end>next)late++;
      frames++;
      wait_until(next);
    }
done: ;
  uint64_t elapsed=monotonic_ns()-start;
  printf("T2NATIVE sim: ticks=%u frames=%u elapsed_ms=%lu late=%u max_work_us=%lu shots=%u\n",
         ticks,frames,(unsigned long)(elapsed/1000000ull),
         late,(unsigned long)(max_work/1000ull),state.shots);
  if(scroll)printf("world_x=%d camera=%d redraws=%u y=%d hits=%u landings=%u\n",
                   state.x,camera,scroll_frames,state.y,state.hits,state.landings);
  free(map);free(background);free(sprite);
}
static void title_loop(struct display_s *d)
{
  printf("T2NATIVE V1.5: title ready. Press s then Enter to start, q then Enter to quit.\n");
  for(;;)
    {
      int key=read_key(100);
      if(key=='s'||key=='S'||key=='\n'||key=='\r')break;
      if(key=='q'||key=='Q')return;
    }
  gameplay(d,false);
}
/* Read one complete ROM window, including short reads. */
static int level_read(int fd,off_t pos,uint8_t *buf,size_t size)
{
  if(lseek(fd,pos,SEEK_SET)!=pos)return 0;
  while(size)
    {
      ssize_t n=read(fd,buf,size);
      if(n<0 && errno==EINTR)continue;
      if(n<=0)return 0;
      buf+=n;size-=(size_t)n;
    }
  return 1;
}

/* Optional ASCII USB keyboard plus the NSH input stream. */
static int play_loop(struct display_s *d,struct play_state *g,int kbd)
{
  struct play_clock clk={.next=monotonic_ns()};
  uint64_t start=clk.next;
  unsigned ticks=0,frames=0,resync=0;
  if(!start)return 1;
  for(;;)
    {
      wait_until(clk.next);
      uint64_t now=monotonic_ns();
      if(!now)return 1;
      if(now<clk.next)continue;
      for(unsigned i=0;i<32;i++)
        {
          int key=read_key(0);
          if(key<0)break;
          if(play_key(g,key))goto done;
        }
      if(kbd>=0)
        {
          uint8_t keys[32];
          ssize_t n=read(kbd,keys,sizeof keys);
          for(ssize_t i=0;i<n;i++)if(play_key(g,keys[i]))goto done;
        }
      if(g->stop){clk.next=now;play_advance(&clk);continue;}
      unsigned steps=0;
      do
        {
          g->stop=play_step(g);
          play_advance(&clk);
          if(g->stop)
            {
              printf("play: stopped at %05x, R restart / Q exit\n",g->stop);
              break;
            }
          ticks++;steps++;
        }
      while(clk.next<=now && steps<4);
      if(g->stop)continue;
      if(clk.next<=now){clk.next=now;play_advance(&clk);resync++;}
      if(!play_draw(g,d->logical)){printf("play: render error\n");return 1;}
      present(d);frames++;
    }
done:
  printf("play: ticks=%u frames=%u elapsed_ms=%lu resync=%u\n",ticks,frames,
         (unsigned long)((monotonic_ns()-start)/1000000ull),resync);
  return 0;
}

static int play_command(void)
{
  struct display_s d={.fd=-1};
  int fd=open("/mnt/t2.gen",O_RDONLY),kbd=-1,ret=1;
  if(fd<0){perror("/mnt/t2.gen");return 1;}
  uint8_t *rom=malloc(1048576);
  struct play_state *g=malloc(sizeof *g);
  if(!rom || !g){printf("play: not enough RAM\n");goto cleanup;}
  if(lseek(fd,0,SEEK_END)!=1048576 || !level_read(fd,0,rom,1048576) ||
     crc32_ieee(rom,1048576)!=0x2f75e896u)
    {printf("play: expected 1 MiB T2 ROM CRC32 2F75E896\n");goto cleanup;}
  close(fd);fd=-1;
  if(!play_init(g,rom)){printf("play: asset load failed\n");goto cleanup;}
  if(init_display(&d)<0)goto cleanup;
  d.previous=malloc(PIXELS);
  clear_borders(&d);
#ifdef FBIOPUT_CMAP
  struct fb_cmap_s cmap={0};
  cmap.first=0;cmap.len=256;
  cmap.red=g->tiles.red;cmap.green=g->tiles.green;cmap.blue=g->tiles.blue;
  if(ioctl(d.fd,FBIOPUT_CMAP,(unsigned long)(uintptr_t)&cmap)<0)
    {perror("play palette");goto cleanup;}
#endif
  kbd=open("/dev/kbda",O_RDONLY|O_NONBLOCK);
  printf("T2 native play: A/D left/right, S stop, W/V up/down, Z/X/C pad A/B/C, R restart, Q exit\n");
  ret=play_loop(&d,g,kbd);
cleanup:
  if(kbd>=0)close(kbd);
  if(fd>=0)close(fd);
  if(d.fd>=0)close(d.fd);
  free(d.logical);free(d.previous);free(g);free(rom);
  return ret;
}

static int level_load(struct level_map *m,uint64_t *decode_ns)
{
  int fd=open("/mnt/t2.gen",O_RDONLY);
  if(fd<0){perror("/mnt/t2.gen");return 0;}
  int ok=level_read(fd,MAP_INDEX,m->index,sizeof m->index) &&
         level_read(fd,MAP_PACKED,m->packed,sizeof m->packed);
  close(fd);
  if(!ok || crc32_ieee(m->index,sizeof m->index)!=0x5e37d211u ||
     crc32_ieee(m->packed,sizeof m->packed)!=0xb2403966u)
    {printf("tilemap: incomplete or wrong level bank\n");return 0;}
  uint64_t start=monotonic_ns();
  for(unsigned i=0;i<24;i++)
    if(!level_block(m,i)){printf("tilemap: invalid block %u\n",i);return 0;}
  *decode_ns=monotonic_ns()-start;
  return 1;
}

static int level_check(void)
{
  struct level_map *m=malloc(sizeof *m);
  if(!m){printf("tilemap: allocation failed\n");return 1;}
  uint64_t elapsed;
  if(!level_load(m,&elapsed)){free(m);return 1;}
  uint32_t sig=2166136261u;
  for(unsigned i=0;i<24;i++)
    for(unsigned j=0;j<512;j++)sig=t2_mix(sig,m->blocks[i][j]);
  unsigned pairs=0;
  for(unsigned area=0;area<5;area++)
    {
      printf("area %u blocks:",area);
      for(unsigned page=0;page<m->index[area*12+9];page++)
        {
          const uint8_t *a=level_page(m,area,page,0),*b=level_page(m,area,page,1);
          if(!a || !b){free(m);printf(" invalid page\n");return 1;}
          printf(" %u/%u",(unsigned)((uintptr_t)a-(uintptr_t)m->blocks)/512,
                 (unsigned)((uintptr_t)b-(uintptr_t)m->blocks)/512);
          pairs++;
        }
      printf("\n");
    }
  int ok=pairs==11 && sig==0x325770ddu;
  printf("tilemap: %u bytes %u pages x 2 layers decode=%lu us %08lx %s\n",
         (unsigned)sizeof m->blocks,pairs,(unsigned long)(elapsed/1000),
         (unsigned long)sig,ok?"PASS":"FAIL");
  free(m);return !ok;
}

static int world_check(const uint8_t *map,const uint8_t *bank)
{
  uint32_t sig=2166136261u;
  unsigned transfers=0;
  struct world w;
  struct player p;
  for(unsigned test=0;test<20;test++)
    {
      memset(&w,0,sizeof w);
      unsigned page=world_pages[test%10],token=world_tokens[test%10];
      p=player_seed();p.obj[3]=page;p.obj[5]=85;p.obj[8]=170;
      for(unsigned tick=0;tick<42;tick++)
        {
          if(!tick || tick==(test<10?1:24))
            {
              int result=world_enter(&w,&p,map,bank,page,token);
              if(result<0)return 1;
              transfers+=result;
            }
          world_tick(&w,map);
          sig=t2_mix(sig,w.count);
          for(unsigned j=0;j<10;j++)sig=t2_mix(sig,w.flags[j]);
          for(unsigned j=0;j<w.count;j++)
            for(unsigned k=0;k<13;k++)sig=t2_mix(sig,w.anim[j][k]);
          for(unsigned j=0;j<56;j++)sig=t2_mix(sig,p.obj[j]);
        }
    }
  memset(&w,0,sizeof w);
  p=player_seed();p.obj[6]=230;p.obj[22]&=~16;
  for(int n=0;n<2;n++)
    {
      struct move_context c;
      if(!terrain_query(&p,&c))return 1;
      behavior_velocity(p.obj,0xfe00,0);
      if(player_move(&p,&c)!=MOVE_LINK ||
         world_enter(&w,&p,map,bank,p.obj[3],c.link)!=n)return 1;
      printf("link=%02x page=%u x=%u y=%u active=%u\n",c.link,p.obj[3],p.obj[6],p.obj[9],w.count);
      world_tick(&w,map);
    }
  int pass=sig==0x0a9fc0fdu && transfers==14 && p.obj[3]==10 &&
           p.obj[6]==0xe6 && p.obj[9]==0xef;
  printf("world: 840 ticks %u transfers %08lx %s\n",transfers,(unsigned long)sig,pass?"PASS":"FAIL");
  return !pass;
}

static int player_command(const char *keys,int dispatch)
{
  const char *path="/mnt/t2.gen";
  int fd=open(path,O_RDONLY);
  if(fd<0){perror(path);return 1;}
  uint8_t *bank=malloc(PLAYER_BYTES+(dispatch>=2?WORLD_BYTES:0));
  int ret=1;
  if(!bank){printf("player: not enough RAM\n");goto cleanup;}
  if(lseek(fd,0x30000,SEEK_SET)!=0x30000){perror("player seek");goto cleanup;}
  size_t used=0;
  while(used<PLAYER_BYTES)
    {
      ssize_t n=read(fd,bank+used,PLAYER_BYTES-used);
      if(n<0 && errno==EINTR)continue;
      if(n<=0){printf("player: incomplete table bank\n");goto cleanup;}
      used+=(size_t)n;
    }
  if(crc32_ieee(bank,used)!=0x638047b9u)
    {
      printf("player: wrong table bank (expected T2 2F75E896)\n");
      goto cleanup;
    }
  struct world world={0};
  uint8_t *map=bank+PLAYER_BYTES;
  if(dispatch>=2)
    {
      if(lseek(fd,WORLD_BASE,SEEK_SET)!=WORLD_BASE){perror("world seek");goto cleanup;}
      used=0;
      while(used<WORLD_BYTES)
        {
          ssize_t n=read(fd,map+used,WORLD_BYTES-used);
          if(n<0 && errno==EINTR)continue;
          if(n<=0){printf("world: incomplete map\n");goto cleanup;}
          used+=(size_t)n;
        }
      if(crc32_ieee(map,used)!=0xa64cbc4fu)
        {printf("world: wrong level data\n");goto cleanup;}
      if(dispatch==3){ret=world_check(map,bank);goto cleanup;}
    }
  struct player p=player_seed();
  struct player_script script={0};
  struct attack_batch attacks={0};
  struct behavior_env env={0};
  uint32_t sig=2166136261u;
  unsigned entered=0,immediate=0;
  for(unsigned n=0;keys ? keys[n]!=0 : n<512;n++)
    {
      uint8_t pad=player_input(n);
      if(keys)
        {
          const char *buttons="udlrabc";
          const char *k=strchr(buttons,keys[n]);
          if(dispatch==2 && keys[n]=='!')script_signal71(&script);
          else if(dispatch==2 && keys[n]=='*')
            {
              /* Diagnostic: submit one in-range $3EEB1 attack. */
              if(!world_queue_attack(&attacks,0x20,0,0))goto cleanup;
            }
          else if(!k && keys[n]!='.')
            {printf("player: u d l r a b c or . for idle\n");goto cleanup;}
          pad=k ? (1u<<(k-buttons)) : 0;
        }
      struct move_context contact={0};
      int rc;
      if(dispatch==2)
        {
          unsigned stop=player_script_tick(&p,&script,bank,t2_pad(pad),&contact,&rc);
          if(stop || !p.obj[0])
            {
              printf("move: stopped at %05x tick %u\n",stop?stop:0xfd18,n);
              goto cleanup;
            }
          p.prev=p.cmd;
        }
      else rc=player_tick(&p,bank,t2_pad(pad));
      if(rc<0){printf("player: invalid transition at %u\n",n);goto cleanup;}
      if(dispatch)
        {
          /* Trace only: object scripts are not executed. */
          if(rc==2)
            {
              printf("%c script re-entry at F1E0; trace stopped\n",keys[n]);
              ret=0;goto cleanup;
            }
          unsigned slot=p.obj[21];
          env.directions=(uint8_t)t2_pad(pad);
          unsigned next=player_dispatch(&p,&env);
          if(next==BEHAVIOR_INVALID)
            {printf("dispatch: invalid player slot %u\n",slot);goto cleanup;}
          if(dispatch==2)
            {
              printf("raw=%02x gap=%u floor=%02x link=%02x ",contact.surface,
                     contact.layer,p.terrain,contact.link);
              unsigned page=p.obj[3];
              if(next==BEHAVIOR_AIR)next=player_descend(&p,&env,&contact,bank);
              if(next==BEHAVIOR_MOVE)next=player_move(&p,&contact);
              if(next==MOVE_LINK)
                {
                  int rc_link=world_enter(&world,&p,map,bank,page,contact.link);
                  if(rc_link<0){printf("invalid world link\n");goto cleanup;}
                  printf("%s ",rc_link?"transfer":"waiting");
                  next=0;
                }
              world_attacks(&attacks,&p,&script,t2_pad(pad));
              world_tick(&world,map);
              printf("hp=%u ",p.obj[27]);
              printf("%c h=%u page=%u x=%04x y=%04x vx=%04x vy=%04x next=%05x\n",
                     keys[n],slot,p.obj[3],pl_le(p.obj+5),pl_le(p.obj+8),
                     pl_le(p.obj+11),pl_le(p.obj+13),next);
              if(next || !p.obj[0])
                {printf("movement trace stopped\n");ret=next==MOVE_BAD_PAGE;goto cleanup;}
              continue;
            }
          printf("%c h=%u pc=%05x vx=%04x vy=%04x next=%05x\n",
                 keys[n],slot,behavior_target(slot),pl_le(p.obj+11),pl_le(p.obj+13),next);
          continue;
        }
      entered+=rc>0;immediate+=rc==2;
      sig=t2_mix(sig,p.event);sig=t2_mix(sig,p.cmd);sig=t2_mix(sig,p.latch);
      for(unsigned j=0;j<sizeof p.obj;j++)sig=t2_mix(sig,p.obj[j]);
      if(keys)printf("%c event=%02x state=%04x row=%u timer=%u handler=%u%s\n",
                     keys[n],p.event,pl_le(p.obj+15),p.obj[20],p.obj[18],p.obj[21],
                     rc==2 ? " script" : "");
    }
  if(dispatch){ret=0;goto cleanup;}
  ret=!keys && sig!=0x55de08eeu;
  printf("player: entries=%u immediate=%u signature=%08lx %s\n",
         entered,immediate,(unsigned long)sig,keys ? "trace" : ret ? "FAIL" : "PASS");
cleanup:
  close(fd);free(bank);return ret;
}
int main(int argc,char **argv)
{
  if(argc>1 && strcmp(argv[1],"play")==0)return play_command();
  if(argc>1 && strcmp(argv[1],"player")==0)
    return player_command(argc>2 ? argv[2] : NULL,0);
  if(argc>1 && strcmp(argv[1],"tilemap")==0)return level_check();
  if(argc>1 && strcmp(argv[1],"world")==0)return player_command(NULL,3);
  if(argc>1 && strcmp(argv[1],"terrain")==0)
    {
      uint32_t sig=2166136261u;
      unsigned hits=0;
      for(unsigned i=0;i<TERRAIN_CASES;i++)
        {
          struct player p=terrain_case(i);
          struct move_context c;
          int ok=terrain_query(&p,&c);
          sig=t2_mix(sig,ok);
          if(!ok)continue;
          hits++;
          sig=t2_mix(sig,((uint32_t)c.surface<<24)|(c.layer<<16)|(p.terrain<<8)|c.link);
        }
      int pass=sig==0x59dff84fu;
      printf("terrain: %u hits %u boundaries %08lx %s\n",hits,TERRAIN_CASES-hits,
             (unsigned long)sig,pass ? "PASS" : "FAIL");
      return pass ? 0 : 1;
    }
  if(argc>1 && strcmp(argv[1],"move")==0)
    {
      if(argc>2)
        {
          printf("Movement trace: level 1 terrain, 8.8 hex coordinates, ! signals $71, * tests a hit\n");
          return player_command(argv[2],2);
        }
      uint32_t sig=move_check();
      int pass=sig==0x44a54620u;
      printf("movement: %u cases %08lx %s\n",MOVE_CASES,(unsigned long)sig,pass ? "PASS" : "FAIL");
      return pass ? 0 : 1;
    }
  if(argc>1 && strcmp(argv[1],"dispatch")==0)
    {
      if(argc>2)return player_command(argv[2],1);
      uint32_t sig=behavior_check();
      int pass=sig==0xa15ad4e4u;
      printf("dispatch: 73 routes x 256 cases %08lx %s\n",
             (unsigned long)sig,pass ? "PASS" : "FAIL");
      return pass ? 0 : 1;
    }
  if(argc>1 && strcmp(argv[1],"romcheck")==0)
    {
      uint32_t sig=t2_rom_check();
      int pass=sig==0xfaa51b45u;
      printf("T2 native logic: %08lx %s\n",(unsigned long)sig,pass ? "PASS" : "FAIL");
      return pass ? 0 : 1;
    }
  bool scroll=argc>1 && strcmp(argv[1],"scroll")==0;
  struct display_s d={.fd=-1};
  if(!scroll)printf("T2NATIVE V1.5: embedded original intro + authentic first-level gameplay graphics, no Musashi\n");
  if(init_display(&d)<0)goto fail;
  if(!scroll)printf("T2NATIVE V1.5: intro playback speed %u%%\n",(unsigned)T2_INTRO_SPEED_PERCENT);
  d.previous=malloc(PIXELS); /* NULL falls back to full redraw. */
  if(scroll)gameplay(&d,true);
  else
    {
      if(play_intro(&d)<0)goto fail;
      title_loop(&d);
    }
  close(d.fd);free(d.previous);free(d.logical);return 0;
fail:
  if(d.fd>=0)close(d.fd);
  free(d.previous);free(d.logical);return 1;
}
