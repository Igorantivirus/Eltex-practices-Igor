#include <utils/LineBuffer.h>

#include <string.h>

LineBuffer lbInit()
{
    LineBuffer res;
    res.pending_ = sInitEmpty();
    return res;
}

void lbFree(LineBuffer *const self)
{
    sFree(&self->pending_);
}

bool lbAppend(LineBuffer *const self, const char *const data, const size_t size)
{
    return sAppendCharsN(&self->pending_, data, size);
}

bool lbNextLine(LineBuffer *const self, String *const line)
{
    const char *begin = sCStr(&self->pending_);
    const char *newline = memchr(begin, '\n', self->pending_.size);
    if (!newline)
        return false;

    const size_t lineLength = (size_t)(newline - begin);
    *line = sInitCharArrayN(begin, lineLength);
    String rest = sInitCharArrayN(newline + 1, self->pending_.size - lineLength - 1);
    sFree(&self->pending_);
    self->pending_ = rest;
    return true;
}
