#pragma once

typedef enum
{
    AppModeNone,
    AppModeBroker,
    AppModePublisher,
    AppModeSubscriber
} AppMode;

int brokerAppRun(int argc, char **argv);
