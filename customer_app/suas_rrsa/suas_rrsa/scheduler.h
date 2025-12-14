#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "FreeRTOS.h"
#include "task.h"

#define SCHED_MAX_TASKS 8

void Scheduler_Init(TickType_t sliceTicks);
BaseType_t Scheduler_RegisterTask(TaskHandle_t taskHandle, const char *name);
BaseType_t Scheduler_Start(UBaseType_t prio);

#endif
