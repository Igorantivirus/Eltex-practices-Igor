#pragma once

typedef enum
{
    CliResultOk,
    CliResultEmpty,     // пустая строка
    CliResultUnknown,   // нет такой команды
    CliResultWrongArgs, // неверное число аргументов
    CliResultExit       // пользователь ввёл exit
} CliResult;
