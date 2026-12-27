#include <assert.h>
#include <stdio.h>
#include "sim.h"
int main(void)
{
  struct sim s = sim_start(80,156);
  sim_input(&s,'w',320,56,56);
  for(int n=1;n<=42;n++) {
    sim_step(&s,320);
    if(n==10)sim_input(&s,'w',320,56,56);
    if(!(n%2))assert(s.y==156-10*(n/2)+(n/2)*(n/2-1)/2);
  }
  assert(s.y==156 && !s.air);
  sim_input(&s,'f',320,56,56);
  sim_input(&s,'f',320,56,56);
  for(int i=0;i<24;i++) {
    sim_step(&s,320);
    assert(s.pose==1+i/8 && s.shots==1 && s.bx==140+i*4);
  }
  for(int i=0;i<60;i++)sim_step(&s,320);
  assert(!s.pose && s.bx==-1);
  for(int i=0;i<80;i++)sim_input(&s,'d',320,56,56);
  assert(s.x==264 && !s.left);
  for(int i=0;i<80;i++)sim_input(&s,'a',320,56,56);
  assert(s.x==0 && s.left);
  sim_input(&s,'f',320,56,56);
  sim_step(&s,320);
  assert(s.bx==-1 && s.shots==2);
  puts("PASS: jump trajectory, retrigger, shot lifecycle, poses, edges");
}
