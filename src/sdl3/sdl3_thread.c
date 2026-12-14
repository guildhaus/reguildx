/* sdl3_thread.c -- threads and critical sections on SDL3. A thread's handle is a token: the game never waits for or
   closes a thread, so each one is detached when it starts. */
#include <SDL3/SDL.h>
#include "sdl3_thread.h"

typedef struct SDL3THREADSTART {
  LPTHREAD_START_ROUTINE proc;  /* CreateThread's, or */
  void(__cdecl *cproc)(void *); /* _beginthread's */
  void *param;
} SDL3THREADSTART;

static volatile int sdl3_FrameSize = 16;

static int SDLCALL sdl3_ThreadMain(void *data) {
  SDL3THREADSTART start = *(SDL3THREADSTART *)data;
  volatile char *frame;

  SDL_free(data);
  /* a variable-size allocation gives the function a frame pointer, which restores the stack after a start routine
     that is not WINAPI as LPTHREAD_START_ROUTINE says (msx_Thread is void (void), as Windows' thread start allows) */
  frame = __builtin_alloca(sdl3_FrameSize);
  frame[0] = 0;
  if (start.proc)
    return (int)start.proc(start.param);
  start.cproc(start.param);
  return 0;
}

static SDL_Thread *sdl3_StartThread(const char *name, LPTHREAD_START_ROUTINE proc, void(__cdecl *cproc)(void *),
                                    void *param, size_t stack) {
  SDL3THREADSTART *start;
  SDL_PropertiesID props;
  SDL_Thread *thread;

  start = SDL_malloc(sizeof(*start));
  if (start == NULL)
    return NULL;
  start->proc = proc;
  start->cproc = cproc;
  start->param = param;
  props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void *)sdl3_ThreadMain);
  SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, name);
  SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_USERDATA_POINTER, start);
  if (stack != 0)
    SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, (Sint64)stack);
  thread = SDL_CreateThreadWithProperties(props);
  SDL_DestroyProperties(props);
  if (thread == NULL)
    SDL_free(start);
  return thread;
}

HANDLE sdl3_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T stack, LPTHREAD_START_ROUTINE proc, LPVOID param,
                         DWORD flags, LPDWORD id) {
  SDL_Thread *thread;

  (void)sa;
  if (proc == NULL || (flags & CREATE_SUSPENDED) != 0)
    return NULL;
  thread = sdl3_StartThread("CreateThread", proc, NULL, param, stack);
  if (thread == NULL)
    return NULL;
  if (id != NULL)
    *id = (DWORD)SDL_GetThreadID(thread);
  SDL_DetachThread(thread);
  return (HANDLE)thread;
}

uintptr_t sdl3__beginthread(void(__cdecl *proc)(void *), unsigned stack, void *arg) {
  SDL_Thread *thread;

  if (proc == NULL)
    return (uintptr_t)-1;
  thread = sdl3_StartThread("_beginthread", NULL, proc, arg, stack);
  if (thread == NULL)
    return (uintptr_t)-1;
  SDL_DetachThread(thread);
  return (uintptr_t)thread;
}

HANDLE sdl3_GetCurrentThread(void) { return (HANDLE)(LONG_PTR)-2; }

BOOL sdl3_SetThreadPriority(HANDLE thread, int priority) {
  SDL_ThreadPriority p;

  if (thread != sdl3_GetCurrentThread())
    return FALSE;
  if (priority < 0)
    p = SDL_THREAD_PRIORITY_LOW;
  else if (priority == 0)
    p = SDL_THREAD_PRIORITY_NORMAL;
  else if (priority < 15)
    p = SDL_THREAD_PRIORITY_HIGH;
  else
    p = SDL_THREAD_PRIORITY_TIME_CRITICAL;
  return SDL_SetCurrentThreadPriority(p);
}

void sdl3_InitializeCriticalSection(sdl3_CRITICAL_SECTION *cs) { cs->mutex = SDL_CreateMutex(); }

void sdl3_DeleteCriticalSection(sdl3_CRITICAL_SECTION *cs) {
  SDL_DestroyMutex(cs->mutex);
  cs->mutex = NULL;
}

void sdl3_EnterCriticalSection(sdl3_CRITICAL_SECTION *cs) { SDL_LockMutex(cs->mutex); }

void sdl3_LeaveCriticalSection(sdl3_CRITICAL_SECTION *cs) { SDL_UnlockMutex(cs->mutex); }
