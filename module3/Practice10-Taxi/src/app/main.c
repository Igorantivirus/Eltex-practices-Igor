#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include <app/TaxiApp.h>
#include <utils/StopSignal.h>

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault();       // Ctrl+C - штатный выход с остановкой водителей
    signal(SIGPIPE, SIG_IGN); // запись в канал умершего водителя - ошибка, а не смерть процесса

    TaxiApp app;
    taInit(&app);
    taRun(&app);
    taFree(&app);
    return EXIT_SUCCESS;
}
