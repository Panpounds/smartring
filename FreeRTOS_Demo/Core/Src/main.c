/*
 * ??"???" STM32F103VET6 —— FreeRTOS ???????
 *              ????? 5 ????:??? + ??? + ?? + ?? + DHT11
 *
 * ????(main -> App_Task ??? -> 5 ??????):
 *   main()          : ????? + ? RTOS ?? + ????? + ?????
 *   App_Task(???): ???? -> ?? 5 ???? -> ??????,???????
 *     Task_LED      : ???1 —— ??? ?500ms/?500ms ??(vTaskDelay ????)
 *     Task_BEEP     : ???2 —— ?????(TIM1_CH1 PA8 ?? PWM 2kHz)
 *     Task_KEY      : ???3 —— K1(PA0)/K2(PC13) ???????
 *     Task_CMD      : ???4 —— ??????:?? 1/2/3/4/0 ??(??????)
 *     Task_DHT11    : ???5 —— DHT11 ???????(DWT ????)
 *
 * ????:5 ???????????? App_Task ??;????? FreeRTOS ????????
 *
 * ?????:
 *   ?? g_qCmd   —— USART1 ?? ISR ??,Task_CMD ??(????)
 *   ?? g_qKey   —— EXTI ?? ISR ??,Task_KEY ??(????)
 *   ??? g_mtxPrint —— ??????,????????
 *
 * ??:??/???? main ??????????,?? ISR ???????;
 *       5 ??????????,??"????????"??????
 *
 * ?????????:
 *   LED  : PB5=R(TIM3_CH2) PB0=G(TIM3_CH3) PB1=B(TIM3_CH4) ???+CCxP??
 *   BEEP : PA8=TIM1_CH1, 72MHz/36000=2kHz, CCR1=18000 ? 50% ???
 *   KEY  : K1=PA0(EXTI0), K2=PC13(EXTI13), ????(???)
 *   UART : PA9=TX, PA10=RX, USART1 115200-8N1 -> CH340G
 *   DHT11: OUT ??? PE6(JP4 pin6 IO2) ? PE4(E4),??????
 *
 * ??:SystemInit() HSE 8MHz -> PLL 72MHz?FreeRTOS SysTick ?? = 1000Hz?
 *       DHT11 ???????? DWT->CYCCNT(72MHz),? RTOS ???????
 */

#include <stdint.h>
#include <stddef.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

/* ---------------- ???????(??? CMSIS / ?????) ---------------- */
typedef struct { volatile uint32_t CR,CFGR,CIR,APB2RSTR,APB1RSTR,AHBENR,APB2ENR,APB1ENR,BDCR,CSR; } RCC_TypeDef;
typedef struct { volatile uint32_t CRL,CRH,IDR,ODR,BSRR,BRR,LCKR; } GPIO_TypeDef;
typedef struct { volatile uint32_t EVCR,MAPR,EXTICR1,EXTICR2,EXTICR3,EXTICR4; } AFIO_TypeDef;
typedef struct { volatile uint32_t IMR,EMR,RTSR,FTSR,SWIER,PR; } EXTI_TypeDef;
typedef struct { volatile uint32_t ACR,KEY0,KEY1,SR; } FLASH_TypeDef;
typedef struct {
    volatile uint32_t CR1,CR2,SMCR,DIER,SR,EGR,CCMR1,CCMR2,CCER,CNT,PSC,ARR,RCR,
                      CCR1,CCR2,CCR3,CCR4,BDTR,DCR,DMAR;
} TIM_TypeDef;
typedef struct { volatile uint32_t SR,DR,BRR,CR1,CR2,CR3,GTPR; } USART_TypeDef;

#define RCC_BASE        ((uint32_t)0x40021000UL)
#define AFIO_BASE       ((uint32_t)0x40010000UL)
#define EXTI_BASE       ((uint32_t)0x40010400UL)
#define GPIOA_BASE      ((uint32_t)0x40010800UL)
#define GPIOB_BASE      ((uint32_t)0x40010C00UL)
#define GPIOC_BASE      ((uint32_t)0x40011000UL)
#define GPIOE_BASE      ((uint32_t)0x40011800UL)
#define FLASH_BASE      ((uint32_t)0x40022000UL)
#define TIM3_BASE       ((uint32_t)0x40000400UL)
#define TIM1_BASE       ((uint32_t)0x40012C00UL)
#define USART1_BASE     ((uint32_t)0x40013800UL)

#define RCC     ((RCC_TypeDef *)RCC_BASE)
#define AFIO    ((AFIO_TypeDef *)AFIO_BASE)
#define EXTI    ((EXTI_TypeDef *)EXTI_BASE)
#define GPIOA   ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB   ((GPIO_TypeDef *)GPIOB_BASE)
#define GPIOC   ((GPIO_TypeDef *)GPIOC_BASE)
#define GPIOE   ((GPIO_TypeDef *)GPIOE_BASE)
#define FLASH   ((FLASH_TypeDef *)FLASH_BASE)
#define TIM3    ((TIM_TypeDef *)TIM3_BASE)
#define TIM1    ((TIM_TypeDef *)TIM1_BASE)
#define USART1  ((USART_TypeDef *)USART1_BASE)

#define NVIC_ISER0      (*((volatile uint32_t *)0xE000E100UL))
#define NVIC_ISER1      (*((volatile uint32_t *)0xE000E104UL))
#define NVIC_ICER1      (*((volatile uint32_t *)0xE000E180UL))
#define DEMCR           (*((volatile uint32_t *)0xE000EDFCUL))
#define DWT_CTRL        (*((volatile uint32_t *)0xE0001000UL))
#define DWT_CYCCNT      (*((volatile uint32_t *)0xE0001004UL))

/* ?????????? */
typedef char chk_apb2enr[(offsetof(RCC_TypeDef,APB2ENR)==0x18UL)?1:-1];
typedef char chk_apb1enr[(offsetof(RCC_TypeDef,APB1ENR)==0x1CUL)?1:-1];
typedef char chk_exticr4[(offsetof(AFIO_TypeDef,EXTICR4)==0x14UL)?1:-1];
typedef char chk_tim1_bdtr[(offsetof(TIM_TypeDef,BDTR)==0x44UL)?1:-1];
typedef char chk_usart_brr[(offsetof(USART_TypeDef,BRR)==0x08UL)?1:-1];

/* RCC ??? */
#define AFIO_EN         ((uint32_t)(1UL<<0))
#define GPIOA_EN        ((uint32_t)(1UL<<2))
#define GPIOB_EN        ((uint32_t)(1UL<<3))
#define GPIOC_EN        ((uint32_t)(1UL<<4))
#define GPIOE_EN        ((uint32_t)(1UL<<6))
#define TIM1_EN         ((uint32_t)(1UL<<11))
#define USART1_EN       ((uint32_t)(1UL<<14))
#define TIM3_EN         ((uint32_t)(1UL<<1))
#define TIM3_PARTIAL_REMAP ((uint32_t)(2UL<<10))

/* ??/??? */
#define KEY1_PIN        ((uint32_t)(1UL<<0))    /* PA0  / K1 / EXTI0 */
#define KEY2_PIN        ((uint32_t)(1UL<<13))   /* PC13 / K2 / EXTI13 */
#define BEEP_PIN        ((uint32_t)(1UL<<8))    /* PA8 / TIM1_CH1 */
#define LED_R_PIN       ((uint32_t)(1UL<<5))    /* PB5 / TIM3_CH2 */
#define LED_G_PIN       ((uint32_t)(1UL<<0))    /* PB0 / TIM3_CH3 */
#define LED_B_PIN       ((uint32_t)(1UL<<1))    /* PB1 / TIM3_CH4 */
#define PWM_PERIOD      ((uint32_t)256UL)
#define BEEP_TIM_ARR    ((uint32_t)35999UL)
#define BEEP_TIM_CCR    ((uint32_t)18000UL)
#define EXTI0_LINE      ((uint32_t)(1UL<<0))
#define EXTI13_LINE     ((uint32_t)(1UL<<13))
#define EXTI_SRC_PA     ((uint32_t)0x0UL)
#define EXTI_SRC_PC     ((uint32_t)0x2UL)
#define EXTI0_IRQn      ((uint32_t)6UL)
#define USART1_IRQn     ((uint32_t)37UL)
#define EXTI15_10_IRQn  ((uint32_t)40UL)

/* USART1 115200-8N1 @ PCLK2=72MHz */
#define USART_BRR_115200 ((uint32_t)0x271UL)
#define USART_SR_RXNE    ((uint32_t)(1UL<<5))
#define USART_SR_TXE     ((uint32_t)(1UL<<7))
#define USART_CR1_UE     ((uint32_t)(1UL<<13))
#define USART_CR1_TE     ((uint32_t)(1UL<<3))
#define USART_CR1_RE     ((uint32_t)(1UL<<2))
#define USART_CR1_RXNEIE ((uint32_t)(1UL<<5))
#define USART_CR1_TXEIE  ((uint32_t)(1UL<<7))
#define TX_BUF_SIZE      ((uint32_t)512UL)

/* DHT11 ????(DWT ??,72MHz ? 1us=72 ??) */
#define DHT_20MS        ((uint32_t)1440000UL)
#define DHT_200US       ((uint32_t)14400UL)
#define DHT_ONE_MIN     ((uint32_t)3600UL)
#define DHT_RES_LOW_MIN ((uint32_t)3600UL)
#define DHT_RES_LOW_MAX ((uint32_t)9360UL)
#define DHT_RES_HIGH_MIN ((uint32_t)3600UL)
#define DHT_RES_HIGH_MAX ((uint32_t)9360UL)

/* ?? */
#define RAINBOW_COLORS  ((uint32_t)7UL)
static const uint8_t rainbow[RAINBOW_COLORS][3] = {
    {255u,  0u,  0u}, {255u,128u, 0u}, {255u,255u, 0u},
    {  0u,255u,  0u}, {  0u,255u,255u}, {  0u,  0u,255u},
    {128u,  0u,255u}
};

/* ---------------- ????(??/ISR ??,volatile) ---------------- */
static volatile uint8_t  g_ledRun;      /* 1=??????? */
static volatile uint8_t  g_ledIdx;      /* ?????? */
static volatile uint8_t  g_beeperOn;    /* 1=???? */
static volatile uint8_t  g_echoStarted; /* ???????? 1 */

/* ????????(???? + ??????) */
static volatile uint8_t  g_txBuf[TX_BUF_SIZE];
static volatile uint32_t g_txHead;
static volatile uint32_t g_txTail;

/* DHT11 ???????? */
static uint8_t  g_dhtSel;
static uint8_t  g_dhtShownSel;
static uint32_t g_dhtMask;
static uint32_t g_dhtShift;

/* FreeRTOS ?? */
static QueueHandle_t  g_qCmd;      /* ??????,??=uint8_t ?? */
static QueueHandle_t  g_qKey;      /* ??????,??=uint8_t (1=K1,2=K2) */
static SemaphoreHandle_t g_mtxPrint; /* ??????? */

/* 5 ??????:??????,??????(??/??/??) */
static TaskHandle_t g_hLED, g_hBEEP, g_hKEY, g_hCMD, g_hDHT;

/* ---------------- ???? ---------------- */
static void set_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    TIM3->CCR2 = (uint32_t)red;
    TIM3->CCR3 = (uint32_t)green;
    TIM3->CCR4 = (uint32_t)blue;
}

static void beep_hw_set(uint8_t on)
{
    if (on != 0u) { TIM1->CCR1 = BEEP_TIM_CCR; }
    else          { TIM1->CCR1 = 0UL; }
    TIM1->EGR = 1UL;                    /* ????????? */
}

/* ---------------- ???? ---------------- */
static void tx_push(uint8_t c)
{
    uint32_t next = g_txHead + 1UL;
    if (next >= TX_BUF_SIZE) { next = 0UL; }
    if (next != g_txTail) {
        g_txBuf[g_txHead] = c;
        g_txHead = next;
        USART1->CR1 |= USART_CR1_TXEIE;
    }
}

/* ?? 0~99 ???(???,????/??,?? Cortex-M3 UDIV) */
static void uart_put_u8(uint8_t v)
{
    uint32_t x = (uint32_t)v, tens = 0UL;
    while (x >= 10UL) { x -= 10UL; tens++; }
    if (tens > 0UL) { tx_push((uint8_t)('0' + (int)tens)); }
    tx_push((uint8_t)('0' + (int)x));
}

/* ????????:???????? */
static void uart_print(const char *s)
{
    xSemaphoreTake(g_mtxPrint, portMAX_DELAY);
    while (*s != '\0') { tx_push((uint8_t)*s); s++; }
    xSemaphoreGive(g_mtxPrint);
}

static void dht_print_value(const uint8_t *d)
{
    uint8_t humi_int=d[0], humi_dec=d[1], temp_int=d[2];
    uint8_t temp_dec=(uint8_t)(d[3] & 0x7FU);

    /* ???????,????????,???????;
       ??? uart_put_u8 ??(???,????/??) */
    xSemaphoreTake(g_mtxPrint, portMAX_DELAY);
    {
        const char *p;
        p = "[CLASSROOM] TEMP: "; while (*p) { tx_push((uint8_t)*p++); }
        if ((d[3] & 0x80u) != 0u) { tx_push((uint8_t)'-'); }
        uart_put_u8(temp_int);
        tx_push((uint8_t)'.');
        uart_put_u8(temp_dec);
        p = " C   HUMI: "; while (*p) { tx_push((uint8_t)*p++); }
        uart_put_u8(humi_int);
        tx_push((uint8_t)'.');
        uart_put_u8(humi_dec);
        p = " %RH\r\n"; while (*p) { tx_push((uint8_t)*p++); }
    }
    xSemaphoreGive(g_mtxPrint);
}

/* ---------------- DHT11 ?????(DWT ??,?? RTOS ??) ---------------- */
static void dwt_init(void)
{
    DEMCR |= ((uint32_t)1UL << 24);     /* TRCENA */
    DWT_CYCCNT = 0UL;
    DWT_CTRL |= 1UL;                    /* CYCCNTENA: 72MHz */
}

static void dht_select(uint8_t idx)
{
    if (idx == 0u) { g_dhtMask=(1UL<<6);  g_dhtShift=24UL; }  /* PE6 */
    else           { g_dhtMask=(1UL<<4);  g_dhtShift=16UL; }  /* PE4 */
}

static void dht_bus_low(void)
{
    GPIOE->BRR = g_dhtMask;
    GPIOE->CRL &= ~((uint32_t)0xFUL << g_dhtShift);
    GPIOE->CRL |=  ((uint32_t)0x3UL << g_dhtShift);
}

static void dht_delay_cycles(uint32_t cycles)
{
    uint32_t start = DWT_CYCCNT;
    while ((uint32_t)(DWT_CYCCNT - start) < cycles) { }
}

static int dht_wait_level(uint32_t level, uint32_t timeout)
{
    uint32_t start = DWT_CYCCNT;
    while (((GPIOE->IDR & g_dhtMask)!=0UL) != (level!=0UL)) {
        if ((uint32_t)(DWT_CYCCNT-start) >= timeout) { return 0; }
    }
    return 1;
}

static int dht_measure_level(uint32_t level, uint32_t timeout, uint32_t *elapsed)
{
    uint32_t start;
    if (dht_wait_level(level, timeout) == 0) { return 0; }
    start = DWT_CYCCNT;
    while (((GPIOE->IDR & g_dhtMask)!=0UL) == (level!=0UL)) {
        if ((uint32_t)(DWT_CYCCNT-start) >= timeout) { return 0; }
    }
    *elapsed = (uint32_t)(DWT_CYCCNT - start);
    return 1;
}

static int dht11_read(uint8_t *buf)
{
    uint32_t i, dur;
    uint8_t byte=0u, idx=0u;
    uint32_t sum;

    dht_bus_low();
    dht_delay_cycles(DHT_20MS);
    /* ??????? */
    GPIOE->BSRR = g_dhtMask;
    GPIOE->CRL &= ~((uint32_t)0xFUL << g_dhtShift);
    GPIOE->CRL |=  ((uint32_t)0x8UL << g_dhtShift);

    if (dht_measure_level(0UL, DHT_200US, &dur)==0) { return 0; }
    if ((dur<DHT_RES_LOW_MIN)||(dur>DHT_RES_LOW_MAX)) { return 0; }
    if (dht_measure_level(1UL, DHT_200US, &dur)==0) { return 0; }
    if ((dur<DHT_RES_HIGH_MIN)||(dur>DHT_RES_HIGH_MAX)) { return 0; }

    for (i=0UL; i<40UL; i++) {
        if (dht_measure_level(0UL, DHT_200US, &dur)==0) { return 0; }
        if (dht_measure_level(1UL, DHT_200US, &dur)==0) { return 0; }
        byte <<= 1;
        if (dur > DHT_ONE_MIN) { byte |= 1u; }
        if ((i & 7UL)==7UL) { buf[idx++]=byte; byte=0u; }
    }
    sum = ((uint32_t)buf[0]+buf[1]+buf[2]+buf[3]) & 0xFFUL;
    return (sum==(uint32_t)buf[4]) ? 1 : 0;
}

static void classroom_task(void)
{
    uint8_t d[5];
    uint8_t first=g_dhtSel, second=(g_dhtSel==0u)?1u:0u, ok=0u;

    dht_select(first);
    if (dht11_read(d)!=0) { ok=1u; }
    else {
        dht_select(second);
        if (dht11_read(d)!=0) { g_dhtSel=second; ok=1u; }
        else { dht_select(first); }
    }
    if (ok==0u) { uart_print("DHT11 ERROR: no valid data\r\n"); return; }

    if (g_dhtSel != g_dhtShownSel) {
        if (g_dhtSel==0u) { uart_print("DHT11 OK: OUT = PE6 (JP4 IO2)\r\n"); }
        else              { uart_print("DHT11 OK: OUT = PE4 (E4)\r\n"); }
        g_dhtShownSel = g_dhtSel;
    }
    dht_print_value(d);
}

/* ---------------- ????? ---------------- */
static void gpio_init(void)
{
    RCC->APB2ENR |= AFIO_EN|GPIOA_EN|GPIOB_EN|GPIOC_EN|GPIOE_EN;
    GPIOA->CRL &= ~((uint32_t)0xFUL);           GPIOA->CRL |= 0x4UL;             /* PA0 ???? */
    GPIOA->CRH &= ~((uint32_t)0xFUL);           GPIOA->CRH |= 0xBUL;             /* PA8 ???? */
    GPIOC->CRH &= ~((uint32_t)0xFUL<<20);       GPIOC->CRH |= ((uint32_t)0x4UL<<20); /* PC13 ???? */
    GPIOB->BSRR = LED_R_PIN|LED_G_PIN|LED_B_PIN;
    GPIOB->CRL &= ~(((uint32_t)0xFUL<<0)|((uint32_t)0xFUL<<4)|((uint32_t)0xFUL<<20));
    GPIOB->CRL |=  (((uint32_t)0x2UL<<0)|((uint32_t)0x2UL<<4)|((uint32_t)0x2UL<<20));
}

static void tim1_beep_init(void)
{
    RCC->APB2ENR |= TIM1_EN;
    TIM1->CR1=0UL; TIM1->PSC=0UL; TIM1->ARR=BEEP_TIM_ARR; TIM1->CCR1=0UL;
    TIM1->CCMR1 = ((uint32_t)6UL<<4)|((uint32_t)1UL<<3);
    TIM1->CCER  = ((uint32_t)1UL<<0);
    TIM1->BDTR  = ((uint32_t)1UL<<15);            /* MOE=1 */
    TIM1->EGR   = 1UL;
    TIM1->CR1   = ((uint32_t)1UL<<7)|((uint32_t)1UL<<0);
}

static void tim3_pwm_init(void)
{
    RCC->APB2ENR|=AFIO_EN; RCC->APB1ENR|=TIM3_EN;
    AFIO->MAPR &= ~((uint32_t)(0x3UL<<10));
    AFIO->MAPR |= TIM3_PARTIAL_REMAP;
    TIM3->PSC=0UL; TIM3->ARR=PWM_PERIOD-1UL;
    TIM3->CCR2=0UL; TIM3->CCR3=0UL; TIM3->CCR4=0UL;
    TIM3->CCMR1 = ((uint32_t)6UL<<12)|((uint32_t)1UL<<11);
    TIM3->CCMR2 = ((uint32_t)6UL<<12)|((uint32_t)1UL<<11)|((uint32_t)6UL<<4)|((uint32_t)1UL<<3);
    TIM3->CCER  = ((uint32_t)1UL<<4)|((uint32_t)1UL<<5)|
                  ((uint32_t)1UL<<8)|((uint32_t)1UL<<9)|
                  ((uint32_t)1UL<<12)|((uint32_t)1UL<<13);
    TIM3->EGR=1UL;
    TIM3->CR1 = ((uint32_t)1UL<<7)|((uint32_t)1UL<<0);
}

static void rgb_gpio_to_af(void)
{
    GPIOB->CRL &= ~(((uint32_t)0xFUL<<0)|((uint32_t)0xFUL<<4)|((uint32_t)0xFUL<<20));
    GPIOB->CRL |=  (((uint32_t)0xBUL<<0)|((uint32_t)0xBUL<<4)|((uint32_t)0xBUL<<20));
}

/* ???? IRQ ??????(4 ?,? 4 ???);?? >=5 ??? ISR ? FreeRTOS API */
static void nvic_set_priority(uint32_t irqn, uint32_t prio)
{
    volatile uint8_t *ip = (volatile uint8_t *)0xE000E400UL;
    ip[irqn] = (uint8_t)(prio << 4);
}

static void exti_key_init(void)
{
    RCC->APB2ENR |= AFIO_EN;
    AFIO->EXTICR1 &= ~((uint32_t)0xFUL);        AFIO->EXTICR1 |= (EXTI_SRC_PA<<0);
    AFIO->EXTICR4 &= ~((uint32_t)0xFUL<<4);     AFIO->EXTICR4 |= (EXTI_SRC_PC<<4);
    EXTI->RTSR |= EXTI0_LINE|EXTI13_LINE;
    EXTI->FTSR &= ~(EXTI0_LINE|EXTI13_LINE);
    EXTI->IMR  |= EXTI0_LINE|EXTI13_LINE;
    EXTI->PR    = EXTI0_LINE|EXTI13_LINE;

    nvic_set_priority(EXTI0_IRQn, 6);
    nvic_set_priority(EXTI15_10_IRQn, 6);
    NVIC_ISER0 = (1UL<<(EXTI0_IRQn & 0x1FUL));
    NVIC_ISER1 = (1UL<<((EXTI15_10_IRQn-32UL)&0x1FUL));
}

static void usart1_init(void)
{
    RCC->APB2ENR |= USART1_EN;
    GPIOA->CRH &= ~(((uint32_t)0xFUL<<4)|((uint32_t)0xFUL<<8));
    GPIOA->CRH |=  (((uint32_t)0xBUL<<4)|((uint32_t)0x4UL<<8));
    g_txHead=0UL; g_txTail=0UL;
    USART1->BRR = USART_BRR_115200;
    USART1->CR1 = USART_CR1_UE|USART_CR1_TE|USART_CR1_RE|USART_CR1_RXNEIE;
    nvic_set_priority(USART1_IRQn, 6);          /* >=5,?? ISR ? FromISR API */
    NVIC_ISER1 = (1UL<<(USART1_IRQn-32UL));
}

/* ---------------- ????:???????? ---------------- */
void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    uint8_t c;

    if ((sr & USART_SR_RXNE) != 0UL) {
        c = (uint8_t)USART1->DR;
        tx_push(c);                                       /* ?? */
        xQueueSendFromISR(g_qCmd, &c, &xHigherPriorityTaskWoken);
        g_echoStarted = 1u;
    }
    if ((sr & USART_SR_TXE) != 0UL) {
        if (g_txTail != g_txHead) {
            USART1->DR = (uint32_t)g_txBuf[g_txTail];
            g_txTail++;
            if (g_txTail >= TX_BUF_SIZE) { g_txTail = 0UL; }
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void EXTI0_IRQHandler(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    uint8_t ev = 1u;
    if ((EXTI->PR & EXTI0_LINE)!=0UL) {
        EXTI->PR = EXTI0_LINE;
        EXTI->IMR &= ~EXTI0_LINE;
        xQueueSendFromISR(g_qKey, &ev, &xHigherPriorityTaskWoken);
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void EXTI15_10_IRQHandler(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    uint8_t ev = 2u;
    if ((EXTI->PR & EXTI13_LINE)!=0UL) {
        EXTI->PR = EXTI13_LINE;
        EXTI->IMR &= ~EXTI13_LINE;
        xQueueSendFromISR(g_qKey, &ev, &xHigherPriorityTaskWoken);
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/* ================= ???????(???? App_Task ??)================= */

/* ???1:LED —— ? 500ms / ? 500ms ??,???? */
static void Task_LED(void *arg)
{
    TickType_t xLastWake = xTaskGetTickCount();
    (void)arg;
    for (;;) {
        if (g_ledRun != 0u) {
            uint8_t r,g,b;
            taskENTER_CRITICAL();
            g_ledIdx++;
            if (g_ledIdx >= RAINBOW_COLORS) { g_ledIdx = 0u; }
            r = rainbow[g_ledIdx][0]; g = rainbow[g_ledIdx][1]; b = rainbow[g_ledIdx][2];
            set_rgb(r,g,b);
            taskEXIT_CRITICAL();
            vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(500));

            set_rgb(0u,0u,0u);
            vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(500));
        } else {
            xLastWake = xTaskGetTickCount();
            set_rgb(0u,0u,0u);
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
}

/* ???2:BEEP —— ??????????????? */
static void Task_BEEP(void *arg)
{
    (void)arg;
    for (;;) {
        beep_hw_set(g_beeperOn);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/* ???4:CMD(??????)—— ?? 1 ??/2 ??/3 ??/4 ?/0 ?? */
static void Task_CMD(void *arg)
{
    uint8_t c;
    (void)arg;
    for (;;) {
        if (xQueueReceive(g_qCmd, &c, portMAX_DELAY) == pdTRUE) {
            switch (c) {
                case '1': g_ledRun=1u; g_ledIdx=(uint8_t)(RAINBOW_COLORS-1u); break;
                case '2': g_ledRun=0u; set_rgb(0u,0u,0u); break;
                case '3': g_beeperOn=1u; break;
                case '4': g_beeperOn=0u; break;
                case '0': g_ledRun=0u; g_beeperOn=0u; set_rgb(0u,0u,0u); break;
                default: break;
            }
        }
    }
}

/* ???3:KEY —— 20ms ?????,??????? */
static void Task_KEY(void *arg)
{
    uint8_t ev;
    (void)arg;
    for (;;) {
        if (xQueueReceive(g_qKey, &ev, portMAX_DELAY) == pdTRUE) {
            vTaskDelay(pdMS_TO_TICKS(20));
            if (ev == 1u) {
                if ((GPIOA->IDR & KEY1_PIN)!=0UL) {
                    if (g_ledRun!=0u) { g_ledRun=0u; set_rgb(0u,0u,0u); }
                    else              { g_ledRun=1u; g_ledIdx=(uint8_t)(RAINBOW_COLORS-1u); }
                }
                EXTI->PR=EXTI0_LINE; EXTI->IMR|=EXTI0_LINE;
            } else if (ev == 2u) {
                if ((GPIOC->IDR & KEY2_PIN)!=0UL) {
                    g_beeperOn = (g_beeperOn!=0u) ? 0u : 1u;
                }
                EXTI->PR=EXTI13_LINE; EXTI->IMR|=EXTI13_LINE;
            }
        }
    }
}

/* ???5:DHT11 —— ? 2s ????????? */
static void Task_DHT11(void *arg)
{
    TickType_t xLastWake = xTaskGetTickCount();
    (void)arg;
    vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(2000));
    for (;;) {
        taskENTER_CRITICAL();
        classroom_task();
        taskEXIT_CRITICAL();
        vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(2000));
    }
}

/* ================= ??? App_Task:????? 5 ???? ================= */
static void App_Task(void *arg)
{
    (void)arg;

    uart_print("\r\n================================\r\n");
    uart_print(" STM32F103VET6  FreeRTOS  MAIN -> 5 CHILDREN\r\n");
    uart_print(" 1=LED ON  2=LED OFF  3=BEEP ON  4=BEEP OFF  0=ALL OFF\r\n");
    uart_print(" DHT11 TEMP/HUMI every 2s (PE6/JP4 or PE4/E4)\r\n");
    uart_print("================================\r\n");

    /* ????????? 5 ?????? —— ??"????????" */
    xTaskCreate(Task_LED,    "LED",    128, NULL, 3, &g_hLED);
    xTaskCreate(Task_BEEP,   "BEEP",   128, NULL, 2, &g_hBEEP);
    xTaskCreate(Task_KEY,    "KEY",    128, NULL, 3, &g_hKEY);
    xTaskCreate(Task_CMD,    "CMD",    128, NULL, 4, &g_hCMD);
    xTaskCreate(Task_DHT11,  "DHT",    256, NULL, 2, &g_hDHT);

    /* ????:?????,????? READY;????????????
       ????????????? vTaskSuspend/vTaskResume/vTaskDelete? */
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (g_echoStarted == 0u) {
            static uint8_t readyCnt = 0u;
            if (readyCnt < 3u) {
                uart_print("READY - send 1/2/3/4/0 to control\r\n");
                readyCnt++;
            }
        }
    }
}

/* ---------------- main:????? + ? RTOS ?? + ????? + ????? ---------------- */
int main(void)
{
    /* ????:????? USART1/EXTI ??????,?? ISR ????? */
    g_qCmd  = xQueueCreate(16, sizeof(uint8_t));
    g_qKey  = xQueueCreate(8,  sizeof(uint8_t));
    g_mtxPrint = xSemaphoreCreateMutex();

    gpio_init();
    tim3_pwm_init();
    tim1_beep_init();
    rgb_gpio_to_af();
    exti_key_init();
    usart1_init();
    dwt_init();

    g_ledRun=0u; g_ledIdx=(uint8_t)(RAINBOW_COLORS-1u); g_beeperOn=0u; g_echoStarted=0u;
    set_rgb(0u,0u,0u);
    beep_hw_set(0u);

    g_dhtSel=0u; g_dhtShownSel=0xFFu;
    dht_select(0u); GPIOE->BSRR=g_dhtMask; GPIOE->CRL &= ~((uint32_t)0xFUL<<g_dhtShift); GPIOE->CRL |= ((uint32_t)0x8UL<<g_dhtShift);
    dht_select(1u); GPIOE->BSRR=g_dhtMask; GPIOE->CRL &= ~((uint32_t)0xFUL<<g_dhtShift); GPIOE->CRL |= ((uint32_t)0x8UL<<g_dhtShift);

    /* ????????;5 ?????????? */
    xTaskCreate(App_Task, "APP", 256, NULL, 5, NULL);

    vTaskStartScheduler();

    for (;;) { }
}
