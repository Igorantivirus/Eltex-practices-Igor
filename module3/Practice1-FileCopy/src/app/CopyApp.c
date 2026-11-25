#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include <app/CopyApp.h>
#include <channel/Channel.h>
#include <copy/FileReceiver.h>
#include <copy/FileSender.h>

// private:

// ===== Дочерний процесс ===== //
static int runChildProcess(Channel *const channel)
{
    if (!chOpenChildSide(channel))
        return EXIT_FAILURE;

    FileReceiver receiver = frInit(channel);
    bool         finished = frRun(&receiver);
    if (!finished)
        fprintf(stderr, "Потомок: связь с родителем потеряна\n");

    chDestroy(channel); // FIFO не удалит: владелец - родитель
    return finished && receiver.filesFailed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

// ===== Родительский процесс ===== //
static int waitChild(const pid_t child)
{
    int status = 0;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR)
            return EXIT_FAILURE;
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    fprintf(stderr, "Родитель: потомок завершился аварийно\n");
    return EXIT_FAILURE;
}

static int runParentProcess(Channel *const channel, const CopyConfig *const config, const pid_t child)
{
    bool ok = chOpenParentSide(channel);
    bool allFilesOk = true;

    if (ok)
    {
        FileSender sender = fsInit(channel, config->blockSize);
        for (size_t i = 0; i < config->files.size && ok; ++i)
        {
            const char *path = *(const char **)daGetAt(&config->files, i);
            SendResult  result = fsSendFile(&sender, path);
            ok = result != SendResultChannelError;
            allFilesOk = allFilesOk && result == SendResultOk;
        }
        ok = ok && fsFinish(&sender);
    }
    if (!ok)
        fprintf(stderr, "Родитель: передача прервана из-за ошибки канала\n");

    chClose(channel); // потомок увидит EOF, если что-то пошло не так
    int childCode = waitChild(child);
    chDestroy(channel); // удаляем FIFO после завершения потомка

    printf("Родитель: потомок завершился с кодом %d\n", childCode);
    return ok && allFilesOk && childCode == EXIT_SUCCESS ? EXIT_SUCCESS : EXIT_FAILURE;
}

// public:

int copyAppRun(const CopyConfig *const config)
{
    Channel channel = chInit();
    if (!chCreate(&channel, sIsEmpty(&config->pipeName) ? NULL : sCStr(&config->pipeName)))
    {
        chDestroy(&channel);
        return EXIT_FAILURE;
    }

    // Если потомок умрёт, write() вернёт EPIPE вместо убийства процесса сигналом
    signal(SIGPIPE, SIG_IGN);
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        chDestroy(&channel);
        return EXIT_FAILURE;
    }
    if (pid == 0)
    {
        int code = runChildProcess(&channel);
        fflush(stdout);
        _exit(code);
    }
    return runParentProcess(&channel, config, pid);
}
