#include "drive.h"

#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <string.h>

/* The parent opens one recorder after fork and closes it before returning. */
static FILE *stream;

int events_start(void)
{
    if (stream) {
        errno = EBUSY;
        return -1;
    }
    stream = fopen("logs/events.log", "w");
    return stream ? 0 : -1;
}

int events_stop(void)
{
    FILE *out = stream;
    stream = NULL;
    return out && fclose(out) == EOF ? -1 : 0;
}

int event_write(uint32_t tick, const char *kind, const char *detail)
{
    if (!stream || !kind || !detail || strpbrk(kind, "\r\n ") || strpbrk(detail, "\r\n")) {
        errno = EINVAL;
        return -1;
    }
    if (fprintf(stream, "%" PRIu32 " %s %s\n", tick, kind, detail) < 0)
        return -1;
    return fflush(stream) == EOF ? -1 : 0;
}

int record(uint32_t tick, const char *kind, const char *fmt, ...)
{
    char detail[512];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(detail, sizeof detail, fmt, args);
    va_end(args);
    if (n < 0)
        return -1;
    if ((size_t)n >= sizeof detail) {
        errno = EOVERFLOW;
        return -1;
    }
    return event_write(tick, kind, detail);
}

int record_frame(const Vehicle *v, const CanStats *before, const CanFrame *frame, int outcome)
{
    if (!stream)
        return 0; /* Standalone transport tests have no active drive log. */
    if (outcome == 0) {
        if (frame->id == CAN_CLOSURE)
            return record(v->tick, "CLOSE", "cell=(%d,%d)", frame->data[0], frame->data[1]);
        return 0;
    }
    const CanStats *after = &v->can;
    const char *why = after->unknown_id != before->unknown_id ? "unknown" :
                      after->bad_length != before->bad_length ? "length" :
                      after->bad_checksum != before->bad_checksum ? "checksum" :
                      after->flood != before->flood ? "flood" : "value";
    return record(v->tick, "REJECT", "id=0x%03X reason=%s", (unsigned)frame->id, why);
}
