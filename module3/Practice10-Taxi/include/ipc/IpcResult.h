#pragma once

typedef enum
{
    IpcResultOk,
    IpcResultClosed, // другая сторона закрыла канал (процесс завершился)
    IpcResultError
} IpcResult;
