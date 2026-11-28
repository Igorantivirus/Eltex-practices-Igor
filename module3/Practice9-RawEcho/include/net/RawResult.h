#pragma once

typedef enum
{
    RawResultOk,          // всё норм
    RawResultTimeout,     // за отведённое время подходящих датаграмм не было
    RawResultInterrupted, // прервано сигналом
    RawResultTooLong,     // данные не помещаются в датаграмму
    RawResultError        // ошибка
} RawResult;
