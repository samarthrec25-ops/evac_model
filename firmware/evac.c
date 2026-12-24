/* evac.c - put in Core/Src. In main.c call App_Init() once, then App_Loop() in while(1). */
#include "main.h"
#include <stdio.h>
#include <string.h>

extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c1;
extern UART_HandleTypeDef huart2;

#define LCD_ADDR   (0x27 << 1)   /* try 0x3F if the screen stays blank */
#define TEMP_WARN  400           /* 40.0 C */
#define TEMP_CRIT  550           /* 55.0 C */
#define SMOKE_WARN 1200          /* raw ADC: tune with your sensor */
#define SMOKE_CRIT 2500
#define RISE_TEMP  30            /* 3.0 C in 10 s */
#define RISE_SMOKE 300
#define WARMUP_MS  60000
#define N          10

typedef enum { NORMAL, PREWARN, WARNING, EMERGENCY, FAULT } State;
static const char *NAME[] = { "NORMAL", "PRE-WARNING", "WARNING", "EMERGENCY", "FAULT" };

static State state = NORMAL;
static uint32_t tbuf[N], sbuf[N], tick;
static int thist[N], shist[N];

/* ---------- LCD (HD44780 + PCF8574) ---------- */
static void lcdNibble(uint8_t v, uint8_t rs) {
    uint8_t d[2] = { (uint8_t)(v | rs | 0x0C), (uint8_t)(v | rs | 0x08) };
    HAL_I2C_Master_Transmit(&hi2c1, LCD_ADDR, d, 2, 10);
}
static void lcdByte(uint8_t b, uint8_t rs) {
    lcdNibble(b & 0xF0, rs);
    lcdNibble((uint8_t)(b << 4), rs);
    HAL_Delay(2);
}
static void lcdInit(void) {
    HAL_Delay(50);
    lcdNibble(0x30, 0); HAL_Delay(5);
    lcdNibble(0x30, 0); HAL_Delay(1);
    lcdNibble(0x30, 0); lcdNibble(0x20, 0);
    lcdByte(0x28, 0); lcdByte(0x0C, 0); lcdByte(0x06, 0); lcdByte(0x01, 0);
}
static void lcdLine(uint8_t row, const char *s) {
    char line[17];
    snprintf(line, sizeof line, "%-16s", s);
    lcdByte(row ? 0xC0 : 0x80, 0);
    for (int i = 0; i < 16; i++) lcdByte((uint8_t)line[i], 1);
}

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
    lcdInit();
    for (int i = 0; i < N; i++) {
        tbuf[i] = readADC(ADC_CHANNEL_0);
        sbuf[i] = readADC(ADC_CHANNEL_1);
    }
}

void App_Loop(void) {
    tbuf[tick % N] = readADC(ADC_CHANNEL_0);
    sbuf[tick % N] = readADC(ADC_CHANNEL_1);
    uint32_t traw = average(tbuf), smoke = average(sbuf);
    int temp = (int)(traw * 3300 / 4095);          /* LM35: 1 mV = 0.1 C */

    int warm = HAL_GetTick() > WARMUP_MS;
    int btn  = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_RESET;
    int rst  = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_4) == GPIO_PIN_RESET;
    int fault = temp < 20 || temp > 1200 || smoke < 20;

    int simB = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_5) == GPIO_PIN_RESET;
    uint8_t rx;
    if (HAL_UART_Receive(&huart2, &rx, 1, 0) == HAL_OK && rx == 'R') rst = 1;  /* dashboard RESET */

    /* rate of rise: compare with the value 10 s ago */
    static int riseT = 0, riseS = 0;
    if (tick % 10 == 0) {
        int i = (tick / 10) % N;
        if (tick >= 100) { riseT = temp - thist[i]; riseS = (int)smoke - shist[i]; }
        thist[i] = temp;
        shist[i] = (int)smoke;
    }

    int tOK = temp >= 20 && temp <= 1200, sOK = smoke >= 20;
    int tW = warm && tOK && temp >= TEMP_WARN;
    int sW = warm && sOK && smoke >= SMOKE_WARN;
    int crit = warm && ((tOK && temp >= TEMP_CRIT) || (sOK && smoke >= SMOKE_CRIT));
    int danger = btn || crit || (tW && sW);

    if (state != EMERGENCY) {
        if (danger)     state = EMERGENCY;         /* latched */
        else if (fault) state = FAULT;
        else if (tW || sW) state = WARNING;
        else if (warm && (riseT >= RISE_TEMP || riseS >= RISE_SMOKE)) state = PREWARN;
        else            state = NORMAL;
    } else if (rst && !danger && !tW && !sW && !fault) {
        state = NORMAL;
    }

    int zoneA = state == EMERGENCY;
    int blink = (tick / 2) & 1;
    pin(GPIO_PIN_14, zoneA ? blink : (state != NORMAL));   /* red LED */
    pin(GPIO_PIN_13, zoneA && !simB);                      /* Exit 2 arrow */
    pin(GPIO_PIN_12, !zoneA && simB);                      /* Exit 1 arrow */
    pin(GPIO_PIN_1,  zoneA || simB);                       /* door release */

    if (tick % 5 == 0) {
        char a[24], b[24];
        if (zoneA && simB)   snprintf(a, sizeof a, "BOTH ZONES");
        else if (zoneA)      snprintf(a, sizeof a, "FIRE A: EXIT 2");
        else if (simB)       snprintf(a, sizeof a, "SIM B: EXIT 1");
        else if (!warm)      snprintf(a, sizeof a, "WARMING UP");
        else                 snprintf(a, sizeof a, "%s", NAME[state]);
        if (zoneA && simB)   snprintf(b, sizeof b, "FOLLOW STAFF");
        else                 snprintf(b, sizeof b, "T:%d.%dC S:%lu", temp / 10, temp % 10, (unsigned long)smoke);
        lcdLine(0, a);
        lcdLine(1, b);

        /* dashboard format: zone,smoke,temp,flame,vib,mcp,state,exit,relay,fault */
        char msg[80];
        const char *st = state == PREWARN ? "WARNING" : NAME[state];
        snprintf(msg, sizeof msg, "A,%lu,%d.%d,0,0,%d,%s,%s,%d,%d\r\n",
                 (unsigned long)smoke, temp / 10, temp % 10, btn, st,
                 zoneA ? "EXIT2" : "", zoneA, state == FAULT);
        HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), 50);
        /* simulated Zone B: placeholder values */
        snprintf(msg, sizeof msg, "B,200,27.0,0,0,0,%s,%s,%d,0\r\n",
                 simB ? "EMERGENCY" : "NORMAL", simB ? "EXIT1" : "", simB);
        HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), 50);
    }

    tick++;
    HAL_Delay(70);
}
