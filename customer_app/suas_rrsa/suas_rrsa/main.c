#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

#include "scheduler.h"
#include "temperature.h"

static TaskHandle_t tempHandle;
static TaskHandle_t computeHandle;

static void vTempTask(void *p);
static void vComputeTask(void *p);

#define SLICE_MS 100

/* BL602 SDK entry point */
int bfl_main(void)
{
    printf("\r\n=== SUAS_RRSA Round Robin Demo ===\r\n");

    Temperature_Init();

    xTaskCreate(vTempTask, "temp",
                512, NULL, 1, &tempHandle);

    xTaskCreate(vComputeTask, "comp",
                512, NULL, 1, &computeHandle);

    Scheduler_Init(pdMS_TO_TICKS(SLICE_MS));
    Scheduler_RegisterTask(tempHandle, "temp");
    Scheduler_RegisterTask(computeHandle, "comp");
    Scheduler_Start(2);

    vTaskStartScheduler();

    while (1) { }
    return 0;
}

static void vTempTask(void *p)
{
    (void)p;
    for (;;)
    {
        Temperature_ReadAndProcess();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void vComputeTask(void *p)
{
    (void)p;
    for (;;)
    {
        printf("[COMP] Running computation...\r\n");
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
