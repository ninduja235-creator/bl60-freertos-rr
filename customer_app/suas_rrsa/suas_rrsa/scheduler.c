#include "scheduler.h"

static TaskHandle_t taskList[SCHED_MAX_TASKS];
static const char *taskNames[SCHED_MAX_TASKS];
static int taskCount = 0;
static int indexNow = 0;
static TickType_t slice = 0;

static void vSchedulerTask(void *p);

void Scheduler_Init(TickType_t sliceTicks)
{
    slice = sliceTicks;
    taskCount = 0;
    indexNow = 0;
}

BaseType_t Scheduler_RegisterTask(TaskHandle_t handle, const char *name)
{
    if (taskCount >= SCHED_MAX_TASKS) return pdFAIL;

    taskList[taskCount] = handle;
    taskNames[taskCount] = name;
    taskCount++;

    vTaskSuspend(handle);
    return pdPASS;
}

BaseType_t Scheduler_Start(UBaseType_t prio)
{
    return xTaskCreate(
        vSchedulerTask, "rr_sched",
        configMINIMAL_STACK_SIZE + 256,
        NULL, prio, NULL
    );
}

static void vSchedulerTask(void *p)
{
    TickType_t last = xTaskGetTickCount();
    (void)p;

    if (taskCount > 0)
        vTaskResume(taskList[0]);

    for(;;)
    {
        vTaskDelayUntil(&last, slice);

        vTaskSuspend(taskList[indexNow]);

        indexNow = (indexNow + 1) % taskCount;

        vTaskResume(taskList[indexNow]);
    }
}
