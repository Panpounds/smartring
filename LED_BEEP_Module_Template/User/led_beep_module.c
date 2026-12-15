#include "led_beep_module.h"

/*=============================================================================
 * led_beep_module.c  --  七色灯 + 蜂鸣器 单文件模块
 *
 * 原 5 个文件（main / bsp_tick / bsp_rgb / bsp_beep / bsp_usart）已合并至此。
 * 功能不变：SysTick 精准 500ms 替代 delay；串口数字命令控制灯与蜂鸣器。
 *
 *  1) SysTick 系统时基   2) 七色灯驱动   3) 蜂鸣器驱动
 *  4) USART1 中断接收    5) 命令解析 + 精准定时    6) main
 *===========================================================================*/

/*========== 1) SysTick 1ms 系统时基 ==========*/
static volatile uint32_t g_uwTick = 0;   /* 每 1ms 自增一次 */

void Tick_Init(void)
{
    /* LOAD = SystemCoreClock/1000-1，每 1ms 一次 SysTick 异常，硬件自动重装 */
    SysTick_Config(SystemCoreClock / 1000);
}

uint32_t Tick_Get(void)
{
    return g_uwTick;
}

void SysTick_Handler(void)
{
    g_uwTick++;
}

/*========== 2) 七色灯驱动 ==========*/
/* 1=该通道点亮，0=熄灭（底层低电平有效） */
static const struct { uint8_t r, g, b; } RGB_Table[] =
{
    {1,0,0},  /* 红 */
    {0,1,0},  /* 绿 */
    {0,0,1},  /* 蓝 */
    {1,1,0},  /* 黄 */
    {1,0,1},  /* 紫 */
    {0,1,1},  /* 青 */
    {1,1,1}   /* 白 */
};

void RGB_GPIO_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    gpio.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);
    GPIO_SetBits(GPIOB, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5);  /* 全灭 */
}

void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) GPIO_ResetBits(GPIOB, GPIO_Pin_5); else GPIO_SetBits(GPIOB, GPIO_Pin_5);
    if (g) GPIO_ResetBits(GPIOB, GPIO_Pin_0); else GPIO_SetBits(GPIOB, GPIO_Pin_0);
    if (b) GPIO_ResetBits(GPIOB, GPIO_Pin_1); else GPIO_SetBits(GPIOB, GPIO_Pin_1);
}

void RGB_ShowColor(uint8_t index)
{
    if (index >= RGB_GetColorCount()) return;
    RGB_Set(RGB_Table[index].r, RGB_Table[index].g, RGB_Table[index].b);
}

uint8_t RGB_GetColorCount(void)
{
    return (uint8_t)(sizeof(RGB_Table) / sizeof(RGB_Table[0]));
}

/*========== 3) 蜂鸣器驱动 ==========*/
void BEEP_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    gpio.GPIO_Pin   = GPIO_Pin_8;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);
    GPIO_ResetBits(GPIOA, GPIO_Pin_8);   /* 上电不响 */
}

void BEEP_Set(uint8_t on)
{
    if (on) GPIO_SetBits(GPIOA, GPIO_Pin_8);
    else    GPIO_ResetBits(GPIOA, GPIO_Pin_8);
}

/*========== 4) USART1 中断接收 ==========*/
/* 波特率 BRR 按 SystemCoreClock 运行时计算，兼容 72MHz / 8MHz */
static uint16_t Calc_BRR_115200(void)
{
    uint32_t baud     = 115200;
    uint32_t pclk2    = SystemCoreClock;                    /* APB2 不分频时 PCLK2=SYSCLK */
    uint32_t div_x16  = (pclk2 + baud / 2) / baud;          /* USARTDIV*16（四舍五入） */
    uint16_t mantissa = (uint16_t)(div_x16 >> 4);
    uint16_t fraction = (uint16_t)(div_x16 & 0x0F);
    return (uint16_t)((mantissa << 4) | fraction);          /* 72MHz -> 0x271 */
}

static volatile char    s_last_cmd = 0;
static volatile uint8_t s_has_cmd  = 0;
static volatile char    s_cmd      = 0;

void USART1_Init(void)
{
    GPIO_InitTypeDef g;
    NVIC_InitTypeDef n;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    g.GPIO_Pin   = GPIO_Pin_9;                 /* PA9 -> TX */
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin  = GPIO_Pin_10;                 /* PA10 -> RX */
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &g);

    USART1->BRR = Calc_BRR_115200();
    USART1->CR3 = 0x0000;
    USART1->CR2 = 0x0000;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE |
                  USART_CR1_RXNEIE | USART_CR1_IDLEIE;

    n.NVIC_IRQChannel                   = USART1_IRQn;
    n.NVIC_IRQChannelPreemptionPriority = 0;
    n.NVIC_IRQChannelSubPriority        = 0;
    n.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&n);

    (void)USART1->SR;
    (void)USART1->DR;
}

/* RXNE 收字符（最后一个胜出），IDLE 表示一串发完 -> 回显 + 提交命令 */
void USART1_IRQHandler(void)
{
    uint16_t sr = USART1->SR;

    if (sr & USART_SR_RXNE)
    {
        char c = (char)(USART1->DR & 0xFF);
        if ((c >= '0') && (c <= '9'))
        {
            s_last_cmd = c;
            s_has_cmd  = 1;
        }
    }

    if (sr & USART_SR_IDLE)
    {
        volatile uint16_t tmp;
        tmp = USART1->SR;
        tmp = USART1->DR;
        (void)tmp;

        if (s_has_cmd)
        {
            while (!(USART1->SR & USART_SR_TXE));
            USART1->DR = (uint16_t)s_last_cmd;   /* 回显便于确认 */
            s_cmd      = s_last_cmd;
            s_last_cmd = 0;
            s_has_cmd  = 0;
        }
    }
}

char USART1_GetCmd(void)
{
    char c;
    __disable_irq();
    c = s_cmd;
    s_cmd = 0;
    __enable_irq();
    return c;
}

/*========== 5) 命令解析 + 精准定时 ==========*/
typedef enum
{
    WORK_IDLE = 0,
    WORK_CYCLE_RGB,
    WORK_BLINK_BEEP
} WorkMode_t;

static WorkMode_t s_mode      = WORK_IDLE;
static uint8_t    s_color_idx = 0;
static uint8_t    s_beep_on   = 0;
static uint32_t   s_last_act  = 0;   /* 上次动作时刻(ms)，+=500 零漂移 */

static void All_Off(void)
{
    s_mode = WORK_IDLE;
    RGB_Set(0, 0, 0);
    BEEP_Set(0);
}

void LEDBEEP_HandleCmd(char c)
{
    switch (c)
    {
        case '0': All_Off(); break;                         /* 全部关闭 */
        case '1': s_mode=WORK_IDLE; RGB_Set(1,0,0); break;  /* 红 */
        case '2': s_mode=WORK_IDLE; RGB_Set(0,1,0); break;  /* 绿 */
        case '3': s_mode=WORK_IDLE; RGB_Set(0,0,1); break;  /* 蓝 */
        case '4': s_mode=WORK_IDLE; RGB_Set(1,1,0); break;  /* 黄 */
        case '5': s_mode=WORK_IDLE; BEEP_Set(1); break;     /* 蜂鸣器响 */
        case '6': s_mode=WORK_IDLE; BEEP_Set(0); break;     /* 蜂鸣器停 */
        case '7':                                            /* 七色循环 精准500ms */
            s_mode = WORK_CYCLE_RGB;
            s_color_idx = 0;
            s_last_act = Tick_Get();
            RGB_ShowColor(s_color_idx++);
            break;
        case '8':                                           /* 蜂鸣器 精准500ms 交替 */
            s_mode = WORK_BLINK_BEEP;
            s_last_act = Tick_Get();
            s_beep_on = 1;
            BEEP_Set(1);
            break;
        default: break;
    }
}

void LEDBEEP_Init(void)
{
    RGB_GPIO_Init();
    BEEP_Init();
    Tick_Init();
    USART1_Init();
}

void LEDBEEP_Process(void)
{
    char c = USART1_GetCmd();          /* 随时响应串口，非阻塞 */
    if (c) LEDBEEP_HandleCmd(c);
    if (s_mode == WORK_IDLE) return;

    /* 基于 SysTick 时间戳的精准 500ms；+=500 保证长期零累积漂移 */
    if ((uint32_t)(Tick_Get() - s_last_act) >= 500)
    {
        s_last_act += 500;
        if (s_mode == WORK_CYCLE_RGB)
        {
            RGB_ShowColor(s_color_idx);
            if (++s_color_idx >= RGB_GetColorCount()) s_color_idx = 0;
        }
        else if (s_mode == WORK_BLINK_BEEP)
        {
            s_beep_on = !s_beep_on;
            BEEP_Set(s_beep_on);
        }
    }
}

/*========== 6) main ==========*/
int main(void)
{
    LEDBEEP_Init();
    while (1)
    {
        LEDBEEP_Process();
    }
}
