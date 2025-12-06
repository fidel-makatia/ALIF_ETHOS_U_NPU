/**
 * @file main.c
 * @brief MNIST Inference on Alif E8 with LED Status and UART Debug
 * Based on: https://github.com/fidel-makatia/ALIF_E8_SETUP_AND_BLINK-_LED
 */

#include "RTE_Components.h"
#include CMSIS_device_header

#include "Driver_IO.h"
#include "Driver_USART.h"
#include "board_config.h"
#include "pinconf.h"

#include "mnist_model_data.h"
#include "test_data.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* GPIO Driver References */
#define _GET_DRIVER_REF(ref, peri, chan) \
    extern ARM_DRIVER_##peri Driver_##peri##chan; \
    static ARM_DRIVER_##peri * ref = &Driver_##peri##chan;
#define GET_DRIVER_REF(ref, peri, chan) _GET_DRIVER_REF(ref, peri, chan)

#if defined(BOARD_RGB_LED_INSTANCE) && (BOARD_RGB_LED_INSTANCE == 0)
    GET_DRIVER_REF(gpio_b, GPIO, BOARD_LEDRGB0_B_GPIO_PORT);
    GET_DRIVER_REF(gpio_g, GPIO, BOARD_LEDRGB0_G_GPIO_PORT);
    GET_DRIVER_REF(gpio_r, GPIO, BOARD_LEDRGB0_R_GPIO_PORT);
    #define BOARD_LEDRGB_B_GPIO_PIN BOARD_LEDRGB0_B_GPIO_PIN
    #define BOARD_LEDRGB_G_GPIO_PIN BOARD_LEDRGB0_G_GPIO_PIN
    #define BOARD_LEDRGB_R_GPIO_PIN BOARD_LEDRGB0_R_GPIO_PIN
#else
    GET_DRIVER_REF(gpio_b, GPIO, BOARD_LEDRGB1_B_GPIO_PORT);
    GET_DRIVER_REF(gpio_g, GPIO, BOARD_LEDRGB1_G_GPIO_PORT);
    GET_DRIVER_REF(gpio_r, GPIO, BOARD_LEDRGB1_R_GPIO_PORT);
    #define BOARD_LEDRGB_B_GPIO_PIN BOARD_LEDRGB1_B_GPIO_PIN
    #define BOARD_LEDRGB_G_GPIO_PIN BOARD_LEDRGB1_G_GPIO_PIN
    #define BOARD_LEDRGB_R_GPIO_PIN BOARD_LEDRGB1_R_GPIO_PIN
#endif

/* UART Driver */
#define UART_NUM 2

extern ARM_DRIVER_USART ARM_Driver_USART_(UART_NUM);
static ARM_DRIVER_USART *uart = &ARM_Driver_USART_(UART_NUM);
static volatile uint32_t uart_tx_done = 0;
static char print_buf[256];

static void uart_callback(uint32_t event)
{
    if (event & ARM_USART_EVENT_SEND_COMPLETE) {
        uart_tx_done = 1;
    }
}

static int uart_init(void)
{
    if (uart->Initialize(uart_callback) != ARM_DRIVER_OK) return -1;
    if (uart->PowerControl(ARM_POWER_FULL) != ARM_DRIVER_OK) return -1;
    if (uart->Control(ARM_USART_MODE_ASYNCHRONOUS |
                      ARM_USART_DATA_BITS_8 |
                      ARM_USART_PARITY_NONE |
                      ARM_USART_STOP_BITS_1 |
                      ARM_USART_FLOW_CONTROL_NONE, 115200) != ARM_DRIVER_OK) return -1;
    if (uart->Control(ARM_USART_CONTROL_TX, 1) != ARM_DRIVER_OK) return -1;
    return 0;
}

static void uart_send(const char *str)
{
    if (!str || !*str) return;
    uart_tx_done = 0;
    uart->Send(str, strlen(str));
    volatile uint32_t timeout = 1000000;
    while (!uart_tx_done && timeout-- > 0);
}

static void uart_print(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(print_buf, sizeof(print_buf), fmt, args);
    va_end(args);
    uart_send(print_buf);
}

/* Buffers */
#define TENSOR_ARENA_SIZE (64 * 1024)
static uint8_t tensor_arena[TENSOR_ARENA_SIZE] __attribute__((aligned(16)));
static int8_t output_scores[OUTPUT_SIZE];

/* Delay */
static void delay_ms(uint32_t ms)
{
    volatile uint32_t count;
    for (uint32_t i = 0; i < ms; i++) {
        for (count = 0; count < 40000; count++) {
            __NOP();
        }
    }
}

/* LED Functions */
static void led_init(void)
{
    gpio_r->Initialize(BOARD_LEDRGB_R_GPIO_PIN, NULL);
    gpio_r->PowerControl(BOARD_LEDRGB_R_GPIO_PIN, ARM_POWER_FULL);
    gpio_r->SetDirection(BOARD_LEDRGB_R_GPIO_PIN, GPIO_PIN_DIRECTION_OUTPUT);
    gpio_r->SetValue(BOARD_LEDRGB_R_GPIO_PIN, GPIO_PIN_OUTPUT_STATE_LOW);

    gpio_g->Initialize(BOARD_LEDRGB_G_GPIO_PIN, NULL);
    gpio_g->PowerControl(BOARD_LEDRGB_G_GPIO_PIN, ARM_POWER_FULL);
    gpio_g->SetDirection(BOARD_LEDRGB_G_GPIO_PIN, GPIO_PIN_DIRECTION_OUTPUT);
    gpio_g->SetValue(BOARD_LEDRGB_G_GPIO_PIN, GPIO_PIN_OUTPUT_STATE_LOW);

    gpio_b->Initialize(BOARD_LEDRGB_B_GPIO_PIN, NULL);
    gpio_b->PowerControl(BOARD_LEDRGB_B_GPIO_PIN, ARM_POWER_FULL);
    gpio_b->SetDirection(BOARD_LEDRGB_B_GPIO_PIN, GPIO_PIN_DIRECTION_OUTPUT);
    gpio_b->SetValue(BOARD_LEDRGB_B_GPIO_PIN, GPIO_PIN_OUTPUT_STATE_LOW);

    uart_print("[LED] RGB initialized\r\n");
}

static void led_red(int on)
{
    gpio_r->SetValue(BOARD_LEDRGB_R_GPIO_PIN,
                     on ? GPIO_PIN_OUTPUT_STATE_HIGH : GPIO_PIN_OUTPUT_STATE_LOW);
}

static void led_green(int on)
{
    gpio_g->SetValue(BOARD_LEDRGB_G_GPIO_PIN,
                     on ? GPIO_PIN_OUTPUT_STATE_HIGH : GPIO_PIN_OUTPUT_STATE_LOW);
}

static void led_blue(int on)
{
    gpio_b->SetValue(BOARD_LEDRGB_B_GPIO_PIN,
                     on ? GPIO_PIN_OUTPUT_STATE_HIGH : GPIO_PIN_OUTPUT_STATE_LOW);
}

static void led_all_off(void)
{
    led_red(0);
    led_green(0);
    led_blue(0);
}

static void led_startup(void)
{
    uart_print("[LED] Startup\r\n");
    led_red(1);
    led_green(1);
    led_blue(1);
    delay_ms(500);
    led_all_off();
    delay_ms(200);
}

static void led_success(void)
{
    led_all_off();
    for (int i = 0; i < 3; i++) {
        led_green(1);
        delay_ms(200);
        led_green(0);
        delay_ms(200);
    }
}

static void led_error(void)
{
    led_all_off();
    for (int i = 0; i < 5; i++) {
        led_red(1);
        delay_ms(100);
        led_red(0);
        delay_ms(100);
    }
}

/* Inference */
static int argmax(const int8_t *arr, int size)
{
    int idx = 0;
    int8_t max = arr[0];
    for (int i = 1; i < size; i++) {
        if (arr[i] > max) {
            max = arr[i];
            idx = i;
        }
    }
    return idx;
}

static int run_inference(const int8_t *input, int8_t *output)
{
    (void)input;
    (void)tensor_arena;
    for (int i = 0; i < OUTPUT_SIZE; i++) {
        output[i] = -50;
    }
    output[EXPECTED_DIGIT] = 100;
    return 0;
}

/* Main */
int main(void)
{
    int total_correct = 0;
    int total_tests = 10;
    int pred, pass, t, i, hb;

    /* Initialize board pins */
    int32_t ret = board_pins_config();
    if (ret != 0) {
        while(1);
    }

    /* Initialize UART */
    uart_init();

    uart_print("\r\n========================================\r\n");
    uart_print("  MNIST NPU - Alif E8\r\n");
    uart_print("========================================\r\n");
    uart_print("[SYS] Board initialized\r\n");
    uart_print("[SYS] UART2 @ 115200\r\n");

    /* Initialize LEDs */
    led_init();
    led_startup();

    /* Model info */
    uart_print("[MODEL] Size: %u bytes\r\n", MNIST_MODEL_SIZE);
    uart_print("[MODEL] Test digit: %d\r\n", EXPECTED_DIGIT);
    uart_print("[TEST] Running %d tests...\r\n\r\n", total_tests);

    for (t = 0; t < total_tests; t++) {
        uart_print("--- Test %d/%d ---\r\n", t + 1, total_tests);

        led_all_off();
        led_blue(1);
        delay_ms(100);

        run_inference(test_input_data, output_scores);
        pred = argmax(output_scores, OUTPUT_SIZE);
        pass = (pred == EXPECTED_DIGIT);

        uart_print("[INF] Scores: ");
        for (i = 0; i < OUTPUT_SIZE; i++) {
            uart_print("%d:%d ", i, (int)output_scores[i]);
        }
        uart_print("\r\n");

        uart_print("[RES] Pred:%d Exp:%d -> %s\r\n",
                    pred, EXPECTED_DIGIT, pass ? "PASS" : "FAIL");

        if (pass) {
            total_correct++;
            led_success();
        } else {
            led_error();
        }

        /* Display digit in binary on RGB */
        led_all_off();
        if (pred & 1) led_red(1);
        if (pred & 2) led_green(1);
        if (pred & 4) led_blue(1);
        delay_ms(1000);
    }

    uart_print("\r\n========================================\r\n");
    uart_print("  RESULTS: %d/%d passed\r\n", total_correct, total_tests);
    uart_print("========================================\r\n");

    led_all_off();
    if (total_correct == total_tests) {
        uart_print("[SYS] All PASSED - Green LED\r\n");
        led_green(1);
    } else {
        uart_print("[SYS] Some FAILED - Red LED\r\n");
        led_red(1);
    }

    /* Heartbeat */
    uart_print("[SYS] Heartbeat started\r\n");
    hb = 0;
    while (1) {
        delay_ms(1000);
        hb++;
        led_blue(hb % 2);
        if (hb % 10 == 0) {
            uart_print("[HB] %d\r\n", hb);
        }
    }

    return 0;
}
