/* #include <stdio.h>
#include <string.h>

#include <FreeRTOS.h>
#include <task.h>

#include <bl_uart.h>
#include <bl_gpio.h>   // GPIO functions: bl_gpio_enable_input/output, bl_gpio_input_get, ...
#include <bl_timer.h>  // for bl_timer_delay_us (microsecond delay)

// Use GPIO14 for DHT22 DATA (matches our wiring)
#define DHT22_GPIO   14

// Convenience: microsecond delay wrapper
static void dht_delay_us(uint32_t us)
{
    // If this line doesn't compile, search in the SDK for "bl_timer_delay_us"
    // and include the correct header or function.
    bl_timer_delay_us(us);
}

// --- Low-level GPIO helpers for DHT22 ---

static void dht_set_output(void)
{
    // output, no pull-up, no pull-down
    bl_gpio_enable_output(DHT22_GPIO, 0, 0);
}

static void dht_set_input(void)
{
    // input, no internal pull-up / pull-down (we already have external 10k pull-up)
    bl_gpio_enable_input(DHT22_GPIO, 0, 0);
}

static void dht_write(int level)
{
    bl_gpio_output_set(DHT22_GPIO, level ? 1 : 0);
}

static int dht_read(void)
{
    uint8_t val = 0;
bl_gpio_input_get(DHT22_GPIO, &val);
return val ? 1 : 0;
}

// Wait until pin becomes `expected` or timeout_us expires.
// Returns 0 on success, -1 on timeout.
static int dht_wait_level(int expected, uint32_t timeout_us)
{
    uint32_t elapsed = 0;

    while (dht_read() != expected) {
        dht_delay_us(1);
        if (++elapsed >= timeout_us) {
            return -1; // timeout
        }
    }
    return 0;
}

// Read one measurement from DHT22.
// Returns 0 on success, <0 on error.
// On success, *humidity and *temperature contain values in °C and %RH.
static int dht22_read(float *humidity, float *temperature)
{
    uint8_t data[5] = {0};
    int i, j;

    // --- 1. Send start signal ---

    dht_set_output();
    dht_write(0);            // pull line low
    dht_delay_us(1000);      // at least 1 ms
    dht_write(1);            // release the line (goes high via pull-up)
    dht_delay_us(30);        // wait 20–40 µs
    dht_set_input();         // now sensor will respond

    // --- 2. Wait for sensor response: 80µs LOW then 80µs HIGH ---

    if (dht_wait_level(0, 100))  return -1; // expected LOW
    if (dht_wait_level(1, 100))  return -2; // expected HIGH

    // --- 3. Read 40 bits (5 bytes) ---

    for (i = 0; i < 5; i++) {
        for (j = 0; j < 8; j++) {

            // Each bit starts with a ~50µs LOW
            if (dht_wait_level(0, 70))  return -3;

            // Then line goes HIGH; length of HIGH = 0 or 1
            if (dht_wait_level(1, 70))  return -4;

            // Wait 40µs into the HIGH pulse, then sample
            dht_delay_us(40);
            int bit = dht_read();

            data[i] <<= 1;
            if (bit) {
                data[i] |= 1;
            }

            // Wait for line to go LOW again (end of this bit)
            if (dht_wait_level(0, 80))  return -5;
        }
    }

    // --- 4. Verify checksum ---

    uint8_t sum = data[0] + data[1] + data[2] + data[3];
    if ((sum & 0xFF) != data[4]) {
        return -6;   // checksum error
    }

    // --- 5. Convert to physical values ---

    // Humidity: 16-bit value, divide by 10
    uint16_t raw_hum  = ((uint16_t)data[0] << 8) | data[1];
    uint16_t raw_temp = ((uint16_t)data[2] << 8) | data[3];

    *humidity = raw_hum / 10.0f;

    // Temperature can be negative (bit 15 is sign)
    if (raw_temp & 0x8000) {
        raw_temp &= 0x7FFF;
        *temperature = -(raw_temp / 10.0f);
    } else {
        *temperature = raw_temp / 10.0f;
    }

    return 0;   // success
}

// --- Main test loop ---
// This just checks if the sensor responds and prints the result.

void bfl_main(void)
{
    // Same UART init as your HelloWorld
    bl_uart_init(0, 16, 7, 255, 255, 2 * 1000 * 1000);

    printf("\r\n=== DHT22 sensor test on GPIO%d ===\r\n", DHT22_GPIO);
    printf("If wiring and sensor are OK, you should see 'DHT22 OK' lines.\r\n");
    printf("If you only see 'DHT22 ERROR', check wiring, resistor, and VCC.\r\n\r\n");

    while (1) {
        float hum = 0.0f, temp = 0.0f;
        int rc = dht22_read(&hum, &temp);

        if (rc == 0) {
            printf("[DHT22] OK  |  Temp = %.1f C   Humidity = %.1f %%\r\n", temp, hum);
        } else {
            printf("[DHT22] ERROR  rc = %d\r\n", rc);
        }

        // Wait 2 seconds before next try
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
*/

extern "C" {
#include <FreeRTOS.h>
#include <task.h>
#include <stdio.h>

// BL602 system init
void vInitializeBL602(void);

// From idle_hook.c (CPU utilization metric)
extern volatile uint32_t idle_ticks;
}

#include <stdint.h>

// ---------- Config ----------
#define APP_STACK_SIZE     256
#define TIME_SLICE_MS      100
#define TIME_SLICE_TICKS   pdMS_TO_TICKS(TIME_SLICE_MS)
#define RR_MAX_TASKS       4

// ---------- Priorities ----------
#define PRIO_NORM      1   // RR-managed normal tasks
#define PRIO_RR        2   // RR scheduler task
#define PRIO_COMM      3   // WiFi / BLE communication tasks

// ---------- RR Scheduler Globals ----------
static TaskHandle_t rr_tasks[RR_MAX_TASKS];
static int          rr_task_count       = 0;
static int          rr_current_index    = 0;
static uint32_t     rr_switch_count     = 0;   // metric

// ---------- Metric Globals ----------
static TickType_t temp_last_start_tick   = 0;
static TickType_t temp_max_gap_tick      = 0;
static uint32_t   temp_activations       = 0;

static TickType_t wifi_last_isr_tick     = 0;
static TickType_t wifi_max_latency_tick  = 0;

static uint32_t   last_rr_switch_count   = 0;
static uint32_t   last_idle_ticks        = 0;

// Communication task handles
static TaskHandle_t wifiTaskHandle = NULL;
static TaskHandle_t bleTaskHandle  = NULL;

// ---------- RR Scheduler Task ----------
static void RRSchedulerTask(void *pvParameters)
{
    (void) pvParameters;

    if (rr_task_count == 0) {
        printf("[DBG] RR scheduler: no tasks, deleting\n");
        vTaskDelete(NULL);
    }

    TickType_t last = xTaskGetTickCount();

    rr_current_index = 0;
    vTaskResume(rr_tasks[0]);

    printf("[DBG] RR scheduler started, tasks=%d, slice=%d ms\n",
           rr_task_count, TIME_SLICE_MS);

    for (;;)
    {
        vTaskDelayUntil(&last, TIME_SLICE_TICKS);

        rr_switch_count++;

        int old_index  = rr_current_index;
        int next_index = (rr_current_index + 1) % rr_task_count;

        // Debug print so we can see switching
        printf("[DBG] RR switch %d -> %d\n", old_index, next_index);

        // Resume next, suspend old
        vTaskResume(rr_tasks[next_index]);
        vTaskSuspend(rr_tasks[old_index]);

        rr_current_index = next_index;
    }
}

// ---------- Temperature Task ----------
static void TemperatureTask(void *pvParameters)
{
    (void) pvParameters;

    printf("[DBG] TemperatureTask created\n");

    for (;;)
    {
        TickType_t now = xTaskGetTickCount();

        if (temp_activations > 0) {
            TickType_t gap = now - temp_last_start_tick;
            if (gap > temp_max_gap_tick) {
                temp_max_gap_tick = gap;
            }
        }

        temp_last_start_tick = now;
        temp_activations++;

        // TODO: Replace with real DHT22 reading
        printf("[TEMP] reading sensor (stub)\r\n");

        vTaskDelay(1);
    }
}

// ---------- Compute Task ----------
static void ComputeTask(void *pvParameters)
{
    (void) pvParameters;
    uint32_t counter = 0;

    printf("[DBG] ComputeTask created\n");

    for (;;)
    {
        counter++;
        printf("[COMP] iteration %lu\r\n", (unsigned long)counter);

        vTaskDelay(1);
    }
}

// ---------- Monitor Task (prints all metrics) ----------
static void MonitorTask(void *pvParameters)
{
    (void) pvParameters;

    printf("[DBG] MonitorTask created\n");

    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(2000));  // every 2 seconds

        // CPU utilization from idle hook
        uint32_t idle_now   = idle_ticks;
        uint32_t idle_delta = idle_now - last_idle_ticks;
        last_idle_ticks     = idle_now;

        float idle_ratio  = (float)idle_delta / 2000.0f;
        if (idle_ratio > 1.0f) idle_ratio = 1.0f;
        if (idle_ratio < 0.0f) idle_ratio = 0.0f;
        float cpu_percent = (1.0f - idle_ratio) * 100.0f;

        // RR switch rate
        uint32_t rr_now   = rr_switch_count;
        uint32_t rr_delta = rr_now - last_rr_switch_count;
        last_rr_switch_count = rr_now;

        float rr_rate = (float)rr_delta / 2.0f;

        // TEMP gap (ms)
        float temp_gap_ms = temp_max_gap_tick * portTICK_PERIOD_MS;

        // WiFi latency (ms)
        float wifi_lat_ms = wifi_max_latency_tick * portTICK_PERIOD_MS;

        printf("[METRICS] CPU=%.1f%% | RR=%.1f sw/s | TEMPgap=%.1f ms | WIFIlat=%.1f ms\r\n",
               cpu_percent, rr_rate, temp_gap_ms, wifi_lat_ms);
    }
}

// ---------- WiFi Task ----------
static void WifiTask(void *pvParameters)
{
    (void) pvParameters;
    printf("[DBG] WifiTask created\n");

    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        TickType_t now = xTaskGetTickCount();
        TickType_t lat = now - wifi_last_isr_tick;

        if (lat > wifi_max_latency_tick) {
            wifi_max_latency_tick = lat;
        }

        printf("[WIFI] Event handled, latency=%lu ms\r\n",
               (unsigned long)(lat * portTICK_PERIOD_MS));
    }
}

// ---------- BLE Task ----------
static void BleTask(void *pvParameters)
{
    (void) pvParameters;
    printf("[DBG] BleTask created\n");

    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        printf("[BLE] Event handled\r\n");
    }
}

// ---------- Entry Point ----------
extern "C" void bfl_main(void)
{
    vInitializeBL602();

    printf("\r\n=== SUAS Round-Robin Scheduler with Metrics ===\r\n");
    printf("[DBG] bfl_main started\n");

    TaskHandle_t tempHandle    = NULL;
    TaskHandle_t computeHandle = NULL;
    TaskHandle_t monitorHandle = NULL;

    // Create RR-managed tasks
    xTaskCreate(TemperatureTask, "temp",
                APP_STACK_SIZE, NULL, PRIO_NORM, &tempHandle);

    xTaskCreate(ComputeTask, "comp",
                APP_STACK_SIZE, NULL, PRIO_NORM, &computeHandle);

    xTaskCreate(MonitorTask, "mon",
                APP_STACK_SIZE, NULL, PRIO_NORM, &monitorHandle);

    // Register them in RR table
    rr_tasks[rr_task_count++] = tempHandle;
    rr_tasks[rr_task_count++] = computeHandle;
    rr_tasks[rr_task_count++] = monitorHandle;

    // Create RR scheduler task
    xTaskCreate(RRSchedulerTask, "rr_sched",
                APP_STACK_SIZE, NULL, PRIO_RR, NULL);

    // Event-first communication tasks
    xTaskCreate(WifiTask, "wifi",
                APP_STACK_SIZE, NULL, PRIO_COMM, &wifiTaskHandle);

    xTaskCreate(BleTask, "ble",
                APP_STACK_SIZE, NULL, PRIO_COMM, &bleTaskHandle);

    vTaskStartScheduler();

    for (;;)
    {
    }
}
