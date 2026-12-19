#include "platform.h"

#include <errno.h>

int platform_schedule(Vehicle *v, const Task *tasks, size_t count)
{
    if (!v || (!tasks && count) || v->tick > LAST_TICK) {
        errno = EINVAL;
        return -1;
    }
    /* Validate the entire table before any callback can change the vehicle. */
    for (size_t i = 0; i < count; ++i) {
        if (!tasks[i].period || !tasks[i].run) {
            errno = EINVAL;
            return -1;
        }
    }

    const uint32_t tick = v->tick;
    for (size_t i = 0; i < count; ++i) {
        const Task *task = &tasks[i];
        if (tick >= task->first && (tick - task->first) % task->period == 0) {
            int result = task->run(v);
            if (result != 0) {
                if (result > 0)
                    errno = EPROTO;
                return -1;
            }
        }
    }
    return 0;
}
