#include <app/TaxiCommands.h>

#include <stdio.h>

#include <dispatcher/Dispatcher.h>
#include <utils/NumberParse.h>
#include <utils/String.h>

// private:

#define MAX_TASK_SECONDS 86400u

static bool argPid(const DynamicArray *const args, const size_t index, pid_t *const pid)
{
    unsigned long value = 0;
    if (!parseUnsigned(sCStr(daGetAt(args, index)), 1, 4194304, &value)) // pid_max в Linux
    {
        printf("Некорректный pid '%s'\n", sCStr(daGetAt(args, index)));
        return false;
    }
    *pid = (pid_t)value;
    return true;
}

static void cmdCreateDriver(void *context, const DynamicArray *args)
{
    (void)args;
    dspCreateDriver(context);
}

static void cmdSendTask(void *context, const DynamicArray *args)
{
    pid_t         pid = 0;
    unsigned long seconds = 0;
    if (!argPid(args, 0, &pid))
        return;
    if (!parseUnsigned(sCStr(daGetAt(args, 1)), 1, MAX_TASK_SECONDS, &seconds))
    {
        printf("task_timer - целое число секунд от 1 до %u\n", MAX_TASK_SECONDS);
        return;
    }
    dspSendTask(context, pid, (uint32_t)seconds);
}

static void cmdGetStatus(void *context, const DynamicArray *args)
{
    pid_t pid = 0;
    if (argPid(args, 0, &pid))
        dspPrintStatus(context, pid);
}

static void cmdGetDrivers(void *context, const DynamicArray *args)
{
    (void)args;
    dspPrintDrivers(context);
}

static const CliCommand TAXI_COMMANDS[] = {
    {"create_driver", "",                   "создать нового водителя",                        0, cmdCreateDriver},
    {"send_task",     "<pid> <task_timer>", "дать водителю задачу на task_timer секунд",      2, cmdSendTask    },
    {"get_status",    "<pid>",              "статус водителя: Busy <осталось> или Available", 1, cmdGetStatus   },
    {"get_drivers",   "",                   "pid и статусы всех водителей",                   0, cmdGetDrivers  },
};

// public:

const CliCommand *taxiCommands(size_t *const count)
{
    *count = sizeof(TAXI_COMMANDS) / sizeof(TAXI_COMMANDS[0]);
    return TAXI_COMMANDS;
}
