#pragma once
// Private CE source compatibility only. Not a binary SDL interface.
#include <stdint.h>
#include <stdio.h>
#include "codes.h"
using Uint32=uint32_t; using Uint8=uint8_t; using SDL_FingerID=int64_t;
struct SDL_Window; struct SDL_Texture; struct SDL_Renderer; struct SDL_Surface;
struct SDL_Rect {int x,y,w,h;};
struct SDL_TouchFingerEvent {SDL_FingerID fingerId; Uint32 timestamp; float x,y;};
struct SDL_Event {
 int type;
 struct {struct {SDL_Scancode scancode;} keysym; int state;} key;
 struct {int x,y;} wheel;
 struct {int event;} window;
 SDL_TouchFingerEvent tfinger;
};
enum {SDL_KEYDOWN=1,SDL_KEYUP,SDL_TEXTINPUT,SDL_MOUSEMOTION,SDL_MOUSEBUTTONDOWN,SDL_MOUSEBUTTONUP,SDL_MOUSEWHEEL,SDL_FINGERDOWN,SDL_FINGERMOTION,SDL_FINGERUP,SDL_WINDOWEVENT,SDL_QUIT,SDL_WINDOWEVENT_EXPOSED,SDL_WINDOWEVENT_SIZE_CHANGED,SDL_WINDOWEVENT_FOCUS_GAINED,SDL_WINDOWEVENT_FOCUS_LOST};
enum {SDL_PRESSED=1,SDL_TRUE=1,SDL_BUTTON_LEFT=1,SDL_BUTTON_RIGHT=3,KMOD_CAPS=1,KMOD_NUM=2,KMOD_SCROLL=4};
#define SDL_BUTTON(i) (1u<<((i)-1))
#define SDL_VERSION_ATLEAST(a,b,c) 1
void ceInput(int);
void SDL_PumpEvents(); int SDL_PollEvent(SDL_Event*); int SDL_PushEvent(SDL_Event*);
void SDL_FlushEvents(int,int); const Uint8* SDL_GetKeyboardState(int*);
int SDL_GetModState(); void SDL_StartTextInput(); void SDL_StopTextInput();
Uint32 SDL_GetRelativeMouseState(int*,int*); int SDL_SetRelativeMouseMode(int);
Uint32 SDL_GetTicks(); void SDL_Delay(Uint32);
using SDL_TimerID=int;
SDL_TimerID SDL_AddTimer(Uint32,Uint32(*)(Uint32,void*),void*);
int SDL_RemoveTimer(int);
