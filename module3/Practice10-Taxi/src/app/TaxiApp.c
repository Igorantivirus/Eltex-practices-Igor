#include <app/TaxiApp.h>

#include <errno.h>
#include <stdio.h>

#include <sys/select.h>
#include <unistd.h>

#include <app/TaxiCommands.h>
#include <utils/StopSignal.h>

// private:

#define INPUT_CHUNK 1024

static void taExecuteLines(TaxiApp *const self)
{
    String line = sInitEmpty();
    while (self->running_ && lbNextLine(&self->input_, &line))
    {
        if (cliExecute(&self->cli_, &line) == CliResultExit)
            self->running_ = false;
        sFree(&line);
    }
}

static void taOnKeyboard(TaxiApp *const self)
{
    char    chunk[INPUT_CHUNK];
    ssize_t got = read(STDIN_FILENO, chunk, sizeof(chunk));
    if (got < 0 && errno == EINTR)
        return;
    if (got <= 0) // Ctrl+D
    {
        printf("\n");
        self->running_ = false;
        return;
    }
    lbAppend(&self->input_, chunk, (size_t)got);
    taExecuteLines(self);
}

// public:

void taInit(TaxiApp *const self)
{
    self->dispatcher_ = dspInit();
    size_t            count = 0;
    const CliCommand *commands = taxiCommands(&count);
    self->cli_ = cliInit(commands, count, &self->dispatcher_);
    self->input_ = lbInit();
    self->running_ = false;
}

void taRun(TaxiApp *const self)
{
    printf("Опорный пункт такси (pid %d)\n", (int)getpid());
    cliPrintHelp(&self->cli_);

    self->running_ = true;
    while (self->running_ && !ssIsRequested())
    {
        cliPrintPrompt(&self->cli_);

        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(STDIN_FILENO, &readSet);
        int maxFd = STDIN_FILENO;
        dspAddToFdSet(&self->dispatcher_, &readSet, &maxFd);

        if (select(maxFd + 1, &readSet, NULL, NULL, NULL) < 0)
        {
            if (errno == EINTR)
                continue; // Ctrl+C - проверим флаг
            perror("select");
            break;
        }
        // Сначала уведомления водителей, потом команда пользователя
        dspHandleReadable(&self->dispatcher_, &readSet);
        if (FD_ISSET(STDIN_FILENO, &readSet))
            taOnKeyboard(self);
    }
    printf("Завершение: останавливаю водителей...\n");
}

void taFree(TaxiApp *const self)
{
    dspFree(&self->dispatcher_);
    lbFree(&self->input_);
}
