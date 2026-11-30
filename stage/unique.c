// The player's own press state in d18a and s18a, run with its frame count (snake18st.c's frame), as
// snakestate.c's snake_unique_act does in the main executable (the same file, there inlined).
#include "sdk.h"
#include "error.h"
#include "snake18.h"


// In each stage's data:
extern char unique_file[];              // "unique.c"

void unique_act(snake18_work *work)
{
    if (work->flags & 0x100) {
        if (work->unique_state == 0) {
            assertion_failed(unique_file, 13);
        }
        ((void (*)(snake18_work *, int))work->unique_state)(work, work->unique_time++);
    }
}
