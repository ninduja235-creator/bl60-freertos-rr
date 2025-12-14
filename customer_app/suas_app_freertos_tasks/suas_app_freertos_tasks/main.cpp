extern "C" {
#include <FreeRTOS.h>
#include <task.h>
#include <timers.h>
#include <stdio.h>

#include "bl_wdt.h"
#include "bl_gpio.h"     // PineCone GPIO API (BL602 SDK)

void vInitializeBL602(void);
}

/* ---------- Static allocation hooks (Idle + Timer) ---------- */
extern "C" {

/* Idle task memory */
static StaticTask_t idleTCB;
static StackType_t  idleStack[configMINIMAL_STACK_SIZE];

void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer,
                                    StackType_t  **ppxIdleTaskStackBuffer,
                                    uint32_t     *pulIdleTaskStackSize )
{
    *ppxIdleTaskTCBBuffer   = &idleTCB;
    *ppxIdleTaskStackBuffer = idleStack;
    *pulIdleTaskStackSize   = configMINIMAL_STACK_SIZE;
}

/* Timer task memory */
#if ( configUSE_TIMERS == 1 )
static StaticTask_t timerTCB;
static StackType_t  timerStack[configTIMER_TASK_STACK_DEPTH];

void vApplicationGetTimerTaskMemory( StaticTask_t **ppxTimerTaskTCBBuffer,
                                     StackType_t  **ppxTimerTaskStackBuffer,
                                     uint32_t     *pulTimerTaskStackSize )
{
    *ppxTimerTaskTCBBuffer   = &timerTCB;
    *ppxTimerTaskStackBuffer = timerStack;
    *pulTimerTaskStackSize   = configTIMER_TASK_STACK_DEPTH;
}
#endif

} // extern "C"

/* ---------- Hooks ---------- */
extern "C" void vApplicationMallocFailedHook(void)
{
    printf("\n[HOOK] MALLOC FAILED\n");
    taskDISABLE_INTERRUPTS();
    for(;;) {}
}

extern "C" void vApplicationStackOverflowHook(TaskHandle_t, char *pcTaskName)
{
    printf("\n[HOOK] STACK OVERFLOW: %s\n", pcTaskName ? pcTaskName : "NULL");
    taskDISABLE_INTERRUPTS();
    for(;;) {}
}

/* Optional extended assert for your own code (configASSERT_EXT) */
extern "C" void vAssertCalledExt(const char *file, int line)
{
    printf("\n[ASSERT_EXT] %s:%d\n", file ? file : "NULL", line);
    taskDISABLE_INTERRUPTS();
    for(;;) {}
}

extern "C" void vApplicationIdleHook(void)
{
    bl_wdt_feed();
}

/* ---------- Tasks ---------- */
static void HeartbeatTask(void*)
{
    // UART-based heartbeat (may fail if UART/log backend breaks after scheduler start)
    printf("[HB] task started!\n");
    TickType_t last = xTaskGetTickCount();
    for (;;)
    {
        bl_wdt_feed();
        printf("[HB] tick=%lu\n", (unsigned long)xTaskGetTickCount());
        vTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

static void LedTask(void*)
{
    const uint8_t pin = 11;

    // Configure pin as output
    bl_gpio_enable_output(pin, 0, 0);

    // PineCone LED is often active-low. Start OFF.
    uint8_t level = 1;
    bl_gpio_output_set(pin, level);

    TickType_t last = xTaskGetTickCount();
    for (;;)
    {
        level = (level == 0) ? 1 : 0;
        bl_gpio_output_set(pin, level);

        vTaskDelayUntil(&last, pdMS_TO_TICKS(500));
    }
}


/* ---------- Entry ---------- */
extern "C" void bfl_main(void)
{
    vInitializeBL602();

    printf("[DBG] calling bl_wdt_disable...\n");
    bl_wdt_disable();
    printf("[DBG] returned from bl_wdt_disable\n");

    bl_wdt_init(8000);
    bl_wdt_feed();
    printf("[DBG] wdt init+feed done\n");

    printf("=== SCHEDULER SANITY ===\n");

    BaseType_t ok;

    ok = xTaskCreate(LedTask, "led", 256, nullptr, 1, nullptr);
    printf("led create=%ld\n", (long)ok);

    ok = xTaskCreate(HeartbeatTask, "hb", 512, nullptr, 1, nullptr);
    printf("hb create=%ld\n", (long)ok);

    printf("before vTaskStartScheduler\n");
    vTaskStartScheduler();

    printf("ERROR: scheduler returned\n");
    for(;;) {}
}
