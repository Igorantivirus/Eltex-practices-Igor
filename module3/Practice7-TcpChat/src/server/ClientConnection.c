#include <stdlib.h>

#include <server/ClientConnection.h>

ClientConnection *ccCreate(const TcpSocket socket, const String *const address)
{
    ClientConnection *res = malloc(sizeof(ClientConnection));
    if (!res)
        return NULL;
    res->socket = socket;
    res->address = sInitString(address);
    res->nick = sInitEmpty();
    res->input = bbInit();
    res->output = bbInit();
    res->sendingFile = false;
    res->closing = false;
    return res;
}

void ccDestroy(ClientConnection *self)
{
    if (!self)
        return;
    tsClose(&self->socket);
    sFree(&self->address);
    sFree(&self->nick);
    bbFree(&self->input);
    bbFree(&self->output);
    free(self);
}

void ccDestroyVoid(void *self)
{
    ccDestroy(*(ClientConnection **)self);
}

bool ccIsRegistered(const ClientConnection *const self)
{
    return !sIsEmpty(&self->nick);
}

const char *ccName(const ClientConnection *const self)
{
    return ccIsRegistered(self) ? sCStr(&self->nick) : sCStr(&self->address);
}
