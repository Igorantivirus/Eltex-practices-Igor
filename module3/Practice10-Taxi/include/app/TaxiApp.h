#pragma once

#include <stdbool.h>

#include <cli/Cli.h>
#include <dispatcher/Dispatcher.h>
#include <utils/LineBuffer.h>

// Опорный пункт целиком: один select ждёт и ввод с клавиатуры, и сообщения от всех водителей
typedef struct
{
    Dispatcher dispatcher_;
    Cli        cli_;
    LineBuffer input_;
    bool       running_;
} TaxiApp;

void taInit(TaxiApp *const self); // по указателю: Cli хранит адрес dispatcher_
void taRun(TaxiApp *const self);  // до exit, Ctrl+D или Ctrl+C
void taFree(TaxiApp *const self);
