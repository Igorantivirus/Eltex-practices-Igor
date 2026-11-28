#include <utils/StopSignal.h>

#include <string.h>

#include <signal.h>

// private:

static volatile sig_atomic_t stopRequested_ = 0;

static void ssHandler(int signum)
{
    (void)signum;
    stopRequested_ = 1;
}

// public:

bool ssInstall(const int signum)
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = ssHandler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0; // без SA_RESTART
    return sigaction(signum, &action, NULL) == 0;
}

bool ssInstallDefault()
{
    return ssInstall(SIGINT) && ssInstall(SIGTERM);
}

bool ssIsRequested()
{
    return stopRequested_ != 0;
}

void ssRequest()
{
    stopRequested_ = 1;
}
