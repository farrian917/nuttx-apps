// MODIFIED: native H743 silent backend. See LICENSE.md.
#include "mouse.h"
#include "interface.h"
#include "l8.cc"
namespace fallout {
Rect _scr_size{0,0,639,479};
FpsLimiter sharedFpsLimiter;
void _GNW95_zero_vid_mem(){
 if(!view)return;
 for(int y=0;y<480;y++) memset(view+y*stride,0,640);
#ifdef __NuttX__
 up_clean_dcache((uintptr_t)view,(uintptr_t)(view+479*stride+640));
#endif
}
void (*_zero_mem)()=_GNW95_zero_vid_mem;
void _zero_vid_mem(){_zero_mem();}
void _get_start_mode_(){
 _scr_size={0,0,639,479};_mouse_blit_trans=nullptr;
 _mouse_blit=_GNW95_ShowRect;_scr_blit=_GNW95_ShowRect;
}
int _init_mode_320_200(){return -1;}
int _init_mode_320_400(){return -1;}
int _init_mode_640_480_16(){return -1;}
int _init_mode_640_400(){return -1;}
int _init_mode_800_600(){return -1;}
int _init_mode_1024_768(){return -1;}
int _init_mode_1280_1024(){return -1;}
int screenGetWidth(){return 640;}
int screenGetHeight(){return 480;}
int screenGetVisibleHeight(){return 480-(gInterfaceBarMode?0:INTERFACE_BAR_HEIGHT);}
void handleWindowSizeChanged(){_get_start_mode_();}
void renderPresent(){
 // Single visible page. Blits already clean the written cache lines.
 if(paletteError && display>=0)directDrawSetPalette(palette);
}
}
