#include "temperature.h"
#include <stdio.h>

void Temperature_Init(void)
{
    // TODO: Real sensor init (DHT22)
}

void Temperature_ReadAndProcess(void)
{
    static int fake = 25;
    fake++;
    printf("[TEMP] %d C\r\n", fake);
}
