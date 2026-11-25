#include <stdio.h>
#include <time.h>
#include <unistd.h>

#include <numbers/Consumer.h>
#include <numbers/IpcNames.h>
#include <utils/DynamicArray.h>
#include <utils/StopSignal.h>

// private:

#define CONSUMER_RETRY_MS 200

static void sleepMs(const unsigned ms)
{
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static void printMinMax(const DynamicArray *const numbers, const uint32_t blockNumber)
{
    int32_t min = *(int32_t *)daGetAt(numbers, 0);
    int32_t max = min;
    for (size_t i = 1; i < numbers->size; ++i)
    {
        int32_t value = *(int32_t *)daGetAt(numbers, i);
        min = value < min ? value : min;
        max = value > max ? value : max;
    }
    printf("Потребитель %d: набор #%u (%zu чисел): min = %d, max = %d\n",
           (int)getpid(), blockNumber, numbers->size, min, max);
}

typedef enum
{
    ConsumeResultProcessed,     // обработан набор
    ConsumeResultNothing,       // пока нечего обрабатывать
    ConsumeResultFinished,      // генерация закончена и всё обработано
    ConsumeResultError,         // семафор недоступен
    ConsumeResultProducerExited // производитель завершился досрочно
} ConsumeResult;

static ConsumeResult cnConsumeOne(Consumer *const self, DynamicArray *const numbers)
{
    uint32_t blockNumber = 0;
    if (!semLock(&self->semaphore_))
        return ConsumeResultError;
    if (blIsProducerExited(&self->list_))
    {
        semUnlock(&self->semaphore_);
        return ConsumeResultProducerExited;
    }
    bool found = blTakeUnprocessed(&self->list_, numbers, &blockNumber);
    bool finished = !found && blIsGenerationDone(&self->list_) && blIsAllProcessed(&self->list_);
    semUnlock(&self->semaphore_);

    if (found) // анализ и вывод - уже без блокировки
    {
        printMinMax(numbers, blockNumber);
        return ConsumeResultProcessed;
    }
    return finished ? ConsumeResultFinished : ConsumeResultNothing;
}

// public:

Consumer cnInit(const ConsumerConfig config)
{
    Consumer res;
    res.config = config;
    res.memory_ = shmInit();
    res.semaphore_ = semInit();
    res.list_ = blInit(NULL, 0);
    res.processed = 0;
    return res;
}

bool cnStart(Consumer *const self)
{
    unsigned waited = 0;
    while (!semOpen(&self->semaphore_, IPC_SEM_NAME) || !shmOpen(&self->memory_, IPC_SHM_NAME))
    {
        semClose(&self->semaphore_);
        if (ssIsRequested() || waited >= self->config.waitStartSec * 1000)
        {
            fprintf(stderr, "Потребитель: производитель не запущен\n");
            return false;
        }
        sleepMs(CONSUMER_RETRY_MS);
        waited += CONSUMER_RETRY_MS;
    }
    self->list_ = blInit(shmBase(&self->memory_), shmSize(&self->memory_));

    bool registered = semLock(&self->semaphore_) && blRegisterConsumer(&self->list_, getpid());
    semUnlock(&self->semaphore_);
    if (!registered)
    {
        fprintf(stderr, "Потребитель: слишком много потребителей (максимум %d)\n", BL_MAX_CONSUMERS);
        cnStop(self);
        return false;
    }
    printf("Потребитель %d: подключён к разделяемой памяти\n", (int)getpid());
    return true;
}

void cnRun(Consumer *const self)
{
    DynamicArray  numbers = daInitType(int32_t, NULL);
    ConsumeResult result = ConsumeResultNothing;
    while (!ssIsRequested())
    {
        result = cnConsumeOne(self, &numbers);
        if (result == ConsumeResultFinished || result == ConsumeResultError || result == ConsumeResultProducerExited)
            break;
        if (result == ConsumeResultProcessed)
            ++self->processed;
        sleepMs(result == ConsumeResultProcessed ? self->config.intervalMs : CONSUMER_RETRY_MS);
    }
    daFree(&numbers);

    if (result == ConsumeResultFinished)
        printf("Потребитель %d: все наборы обработаны\n", (int)getpid());
    else if (result == ConsumeResultProducerExited)
        printf("Потребитель %d: производитель завершил работу\n", (int)getpid());
    else if (result == ConsumeResultError)
        printf("Потребитель %d: семафор недоступен\n", (int)getpid());
    else
        printf("Потребитель %d: получен сигнал\n", (int)getpid());
}

void cnStop(Consumer *const self)
{
    if (shmBase(&self->memory_) && semLock(&self->semaphore_))
    {
        blUnregisterConsumer(&self->list_, getpid());
        semUnlock(&self->semaphore_);
    }
    shmDetach(&self->memory_);
    semClose(&self->semaphore_);
    printf("Потребитель %d: обработано наборов: %u, память отключена\n", (int)getpid(), self->processed);
}
