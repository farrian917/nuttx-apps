
#include "loadsave.h"
#include "object.h"
#include "critter.h"
#include <cstdlib>
#include <unistd.h>
namespace fallout {
static unsigned char plane[600*1024];
int _init_mode_640_480(){return bindL8(plane,sizeof plane,1024,600,1024,-1)?0:-1;}
void directDrawFree(){view=nullptr;}
void capture(int f){
 static int fd[2],saved;
 if(!f){if(pipe(fd)) _Exit(9);ceInput(fd[0]);}
 if(f==4){saved=gDude->tile;int rc=lsgSaveGame(LOAD_SAVE_MODE_QUICK);fprintf(stderr,"SAVE rc=%d tile=%d\n",rc,saved);if(rc!=1)_Exit(2);}
 if(f==12)_mouse_set_position(222,295);
 if(f==17 && write(fd[1],"J",1)!=1)_Exit(10);
 if(f==170){int before=gDude->tile;fprintf(stderr,"MOVED tile=%d\n",before);if(before==saved)_Exit(3);
 int rc=lsgLoadGame(LOAD_SAVE_MODE_QUICK);fprintf(stderr,"LOAD rc=%d tile=%d\n",rc,gDude->tile);if(rc!=1||gDude->tile!=saved)_Exit(4);}
 if(f==180){fprintf(stderr,"AFTER tile=%d\n",gDude->tile);_Exit(gDude->tile==saved?0:5);}
}
}
