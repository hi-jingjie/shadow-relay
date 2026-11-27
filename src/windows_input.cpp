#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <imm.h>

void disableGameInputMethod() {
    // The game accepts commands only. Let movement keys reach the game instead
    // of opening an input-method composition window on this thread.
    ImmDisableIME(GetCurrentThreadId());
}
