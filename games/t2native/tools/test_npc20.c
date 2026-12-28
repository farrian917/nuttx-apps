#include <assert.h>
#include <stdio.h>
#include <npc20.h>

int main(void)
{
  uint8_t o[75]={0},event=0;
  o[9]=239;
  assert(npc20_check(o,236,0,0,7)==0x394af && o[41]==7);
  assert(npc20_check(o,239,0,0,0)==0x394af && !o[41]);
  assert(npc20_check(o,240,0,0,1)==0x3f15a);
  assert(npc20_check(o,239,1,0,0)==0x3f13f);
  o[42]=99;o[43]=1;
  unsigned pc=0xee82;
  for(unsigned i=0;i<33;i++)
    {
      assert(!npc20_phase(o,pc,&event,239,0,0,0));
      assert(event==(i/11==1?12:2));
      assert(o[42]==(i%11==10?10:i%11+1) && !o[43]);
      pc=o[38]+256u*o[39];
      assert(pc==0xee83+(i/11)*8+(i%11==10?7:0));
    }
  assert(pc==0xee9a);
  assert(npc20_phase(o,pc,&event,239,0,0,0)==0x3ee9a);
  o[30]=8;
  assert(npc20_phase(o,0xee8a,&event,239,0,0,0)==0x388e5);
  puts("PASS NPC phase chain, branch boundaries and interrupt");
}
