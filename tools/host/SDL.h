/* Host stand-in for SDL, enough to render the menu to an image. */
#pragma once
#include <stdint.h>
#include <stddef.h>
typedef struct { int dummy; } SDL_GameController;
typedef struct { int dummy; } SDL_Joystick;
typedef struct { int dummy; } SDL_Window;
typedef struct { uint32_t format; } SDL_PixelFormat;
typedef struct { SDL_PixelFormat *format; } SDL_Surface;
typedef int32_t SDL_JoystickID;
typedef enum { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
  SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_DPAD_UP,
  SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
  SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER } SDL_GameControllerButton;
enum { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_CONTROLLER_AXIS_TRIGGERRIGHT };
enum { SDL_CONTROLLERDEVICEADDED = 1, SDL_CONTROLLERDEVICEREMOVED, SDL_QUIT };
enum { SDL_INIT_VIDEO = 1, SDL_INIT_GAMECONTROLLER = 2, SDL_WINDOWPOS_UNDEFINED = 0, SDL_WINDOW_SHOWN = 0,
       SDL_PIXELFORMAT_ARGB8888 = 0 };
typedef struct { int which; } SDL_ControllerDeviceEvent;
typedef union { int type; SDL_ControllerDeviceEvent cdevice; } SDL_Event;
static SDL_GameController host_pad;
static inline SDL_GameController *SDL_GameControllerOpen(int i) { (void)i; return &host_pad; }
static inline void SDL_GameControllerClose(SDL_GameController *c) { (void)c; }
static inline int SDL_GameControllerGetPlayerIndex(SDL_GameController *c) { (void)c; return 1; }
static inline const char *SDL_GameControllerName(SDL_GameController *c) { (void)c; return "host"; }
static inline SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *c) { (void)c; return 0; }
static inline SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *j) { (void)j; return 0; }
static inline int16_t SDL_GameControllerGetAxis(SDL_GameController *c, int a) { (void)c; (void)a; return 0; }
static inline uint8_t SDL_GameControllerGetButton(SDL_GameController *c, int b) { (void)c; (void)b; return 0; }
static inline void SDL_GameControllerUpdate(void) {}
static inline uint32_t SDL_GetTicks(void) { return 0; }
static inline int SDL_PollEvent(SDL_Event *e) { (void)e; return 0; }
static inline int SDL_Init(int f) { (void)f; return 0; }
static inline void SDL_Quit(void) {}
static inline void SDL_Delay(int ms) { (void)ms; }
static inline const char *SDL_GetError(void) { return ""; }
static inline SDL_Window *SDL_CreateWindow(const char *t, int x, int y, int w, int h, int f) { return 0; }
static inline SDL_Surface *SDL_GetWindowSurface(SDL_Window *w) { return 0; }
static inline SDL_Surface *SDL_CreateRGBSurfaceWithFormatFrom(void *p, int w, int h, int d, int pitch, int f) { return 0; }
static inline const char *SDL_GetPixelFormatName(uint32_t f) { return ""; }
static inline int SDL_BlitSurface(SDL_Surface *a, void *r, SDL_Surface *b, void *r2) { return 0; }
static inline int SDL_UpdateWindowSurface(SDL_Window *w) { return 0; }
