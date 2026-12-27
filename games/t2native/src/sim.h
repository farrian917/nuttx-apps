#ifndef T2_NATIVE_SIM_H
#define T2_NATIVE_SIM_H

/* Native prototype rules, not ROM-derived. One step = 1/60 second.
 * Input is edge-triggered because the serial console has no key-up events.
 */
struct sim
{
  int x, y, ground, left, air;
  int bx, by, dx, fire, pose;
  unsigned shots;
  int vy4, remainder4; /* Night Dock: quarter-pixel units */
  unsigned hits, landings;
};

static inline struct sim sim_start(int x, int y)
{
  return (struct sim){.x=x, .y=y, .ground=y, .bx=-1};
}

static inline void sim_input(struct sim *s, int key, int width, int w, int h)
{
  switch(key)
    {
    case 'a': case 'A':
      s->left=1;
      s->x=s->x<5 ? 0 : s->x-5;
      break;
    case 'd': case 'D':
      s->left=0;
      s->x=s->x+5>width-w ? width-w : s->x+5;
      break;
    case 'w': case 'W':
      if(!s->air)s->air=1;
      break;
    case 'f': case 'F':
      if(s->bx>=0)break;
      s->dx=s->left ? -4 : 4;
      s->bx=s->x+(s->left ? 0 : w);
      s->by=s->y+h/2;
      s->shots++;
      s->fire=24;
      break;
    }
}

static inline void sim_step(struct sim *s, int width)
{
  if(s->air)
    {
      /* Sample the old discrete jump parabola at twice its old rate. */
      int n=s->air;
      s->y=s->ground+n*(n-42)/8;
      s->air=n==42 ? 0 : n+1;
    }
  if(s->bx>=0)
    {
      s->bx+=s->dx;
      if(s->bx<0 || s->bx>=width)s->bx=-1;
    }
  s->pose=0;
  if(s->fire)
    {
      s->pose=1+(24-s->fire)/8;
      s->fire--;
    }
}
#endif
