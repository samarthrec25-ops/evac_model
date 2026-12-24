/* evac.c - two zones: LM35, MQ-2 and LEDs, no display. main.c calls App_Init() once, then App_Loop() in while(1). */
#include "main.h"
#include <stdio.h>
#include <string.h>

extern ADC_HandleTypeDef hadc1;
extern UART_HandleTypeDef huart2;

#define TEMP_WARN  400           /* 40.0 C */
#define TEMP_CRIT  550           /* 55.0 C */
#define SMOKE_WARN 1200          /* raw ADC: tune with your sensors */
#define SMOKE_CRIT 2500
#define RISE_TEMP  30            /* 3.0 C in 10 s */
#define RISE_SMOKE 300
#define WARMUP_MS  0      /* MQ-2 warm-up: was 60000 */
#define N          10

typedef enum { NORMAL, PREWARN, WARNING, EMERGENCY, FAULT } State;
static const char *NAME[] = { "NORMAL", "PRE-WARNING", "WARNING", "EMERGENCY", "FAULT" };

typedef struct {
    uint32_t tch, sch;                     /* ADC channels */
    uint32_t tbuf[N], sbuf[N], smoke;
    int temp, thist[N], shist[N], riseT, riseS;
    State state;
} Zone;

static Zone z[2] = {
    { .tch = ADC_CHANNEL_0, .sch = ADC_CHANNEL_1 },   /* A: PA0, PA1 */
    { .tch = ADC_CHANNEL_4, .sch = ADC_CHANNEL_8 },   /* B: PA4, PB0 */
};
static uint32_t tick;

/* ---------- Sensors ---------- */
static uint32_t readADC(uint32_t ch) {
    ADC_ChannelConfTypeDef c = {0};
    c.Channel = ch;
    c.Rank = ADC_REGULAR_RANK_1;
    c.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    HAL_ADC_ConfigChannel(&hadc1, &c);
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 10);
    return HAL_ADC_GetValue(&hadc1);
}
static uint32_t average(const uint32_t *b) {
    uint32_t s = 0;
    for (int i = 0; i < N; i++) s += b[i];
    return s / N;
}
static void pin(uint16_t p, int on) {
    HAL_GPIO_WritePin(GPIOB, p, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
void App_Init(void) {
    HAL_ADCEx_Calibration_Start(&hadc1);
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < N; i++) {
            z[k].tbuf[i] = readADC(z[k].tch);
            z[k].sbuf[i] = readADC(z[k].sch);
        }
}

static void updateZone(Zone *p, int btn, int rst, int warm) {
    p->tbuf[tick % N] = readADC(p->tch);
    p->sbuf[tick % N] = readADC(p->sch);
    p->temp  = (int)(average(p->tbuf) * 3300 / 4095);   /* LM35: 1 mV = 0.1 C */
    p->smoke = average(p->sbuf);

    if (tick % 10 == 0) {                               /* change over 10 s */
        int i = (tick / 10) % N;
        if (tick >= 100) { p->riseT = p->temp - p->thist[i]; p->riseS = (int)p->smoke - p->shist[i]; }
        p->thist[i] = p->temp;
        p->shist[i] = (int)p->smoke;
    }

    int tOK = p->temp >= 20 && p->temp <= 1200, sOK = p->smoke >= 20;
    int fault = !tOK || !sOK;
    int tW = warm && tOK && p->temp >= TEMP_WARN;
    int sW = warm && sOK && p->smoke >= SMOKE_WARN;
    int crit = warm && ((tOK && p->temp >= TEMP_CRIT) || (sOK && p->smoke >= SMOKE_CRIT));
    int danger = btn || crit || (tW && sW);

    if (p->state != EMERGENCY) {
        if (danger)        p->state = EMERGENCY;        /* latched */
        else if (fault)    p->state = FAULT;
        else if (tW || sW) p->state = WARNING;
        else if (warm && (p->riseT >= RISE_TEMP || p->riseS >= RISE_SMOKE)) p->state = PREWARN;
        else               p->state = NORMAL;
    } else if (rst && !danger && !tW && !sW && !fault) {
        p->state = NORMAL;
    }
}

void App_Loop(void) {
    int warm = HAL_GetTick() > WARMUP_MS;
    int btn  = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_RESET;
    int rst  = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_4) == GPIO_PIN_RESET;
    uint8_t rx;
    if (HAL_UART_Receive(&huart2, &rx, 1, 0) == HAL_OK && rx == 'R') rst = 1;  /* dashboard RESET */

    updateZone(&z[0], btn, rst, warm);                  /* call button counts as Zone A */
    updateZone(&z[1], 0, rst, warm);

    int a = z[0].state == EMERGENCY, b = z[1].state == EMERGENCY;
    int blink = (tick / 2) & 1;
    pin(GPIO_PIN_14, (a || b) ? blink : (z[0].state != NORMAL || z[1].state != NORMAL));
    pin(GPIO_PIN_13, a && !b);                          /* Exit 2 arrow */
    pin(GPIO_PIN_12, b && !a);                          /* Exit 1 arrow */
    pin(GPIO_PIN_1,  a || b);                           /* door release */

    if (tick % 5 == 0) {
        char msg[80];
        for (int k = 0; k < 2; k++) {
            Zone *p = &z[k];
            /* zone,smoke,temp,flame,vib,mcp,state,exit,relay,fault */
            int em = p->state == EMERGENCY;
            snprintf(msg, sizeof msg, "%c,%lu,%d.%d,0,0,%d,%s,%s,%d,%d\r\n",
                     'A' + k, (unsigned long)p->smoke, p->temp / 10, p->temp % 10, k == 0 && btn,
                     p->state == PREWARN ? "WARNING" : NAME[p->state],
                     !em ? "" : (a && b) ? "FALLBACK" : k == 0 ? "EXIT2" : "EXIT1",
                     em, p->state == FAULT);
            HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), 50);
        }
    }

    tick++;
    HAL_Delay(70);
}
