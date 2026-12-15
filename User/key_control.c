#include "stm32f10x.h"

/*=============================================================================
 * key_control.c  --  STM32F103 USART1 host control (single-char command)
 *
 * Hardware (FireBear STM32F103ZE):
 *   USART1 : PA9=TX, PA10=RX, 115200-8-N-1
 *   RGB    : PB5=R, PB0=G, PB1=B, active LOW
 *   BEEP   : PA8, active HIGH
 *
 * Command table (ONE character per command, host sends one char only):
 *   '0' -> all off (RGB off + beep off)
 *   '1' -> RED on
 *   '2' -> GREEN on
 *   '3' -> YELLOW on (red + green)
 *   '4' -> BLUE on
 *   '5' -> BEEP on
 *   '6' -> BEEP off
 *   '7' -> RGB auto cycle (7 colors, 500ms each)
 *
 * Timing: SysTick 1ms time base replaces the inaccurate software for-loop delay.
 *===========================================================================*/

/*---------------- hardware pins ----------------*/
#define RGB_PORT   GPIOB
#define RGB_R_PIN  GPIO_Pin_5
#define RGB_G_PIN  GPIO_Pin_0
#define RGB_B_PIN  GPIO_Pin_1
#define RGB_CLK    RCC_APB2Periph_GPIOB

#define BEEP_PORT  GPIOA
#define BEEP_PIN   GPIO_Pin_8
#define BEEP_CLK   RCC_APB2Periph_GPIOA

/* APB2=72MHz, USARTDIV=72000000/(16*115200)=39.0625 -> BRR=0x0271 */
#define USART1_BRR_115200  ((uint16_t)0x0271)

/*---------------- 1ms system tick (SysTick) ----------------*/
static volatile uint32_t g_uwTick = 0;

void SysTick_Handler(void)
{
    g_uwTick++;
}

/*---------------- color table: 1 = light ON (active low) ----------------*/
typedef struct { uint8_t r, g, b; } RGB_Color_TypeDef;
static const RGB_Color_TypeDef ColorTable[] = {
    {1,0,0},  /* 0 Red    */
    {0,1,0},  /* 1 Green  */
    {0,0,1},  /* 2 Blue   */
    {1,1,0},  /* 3 Yellow */
    {1,0,1},  /* 4 Magenta*/
    {0,1,1},  /* 5 Cyan   */
    {1,1,1}   /* 6 White  */
};
#define COLOR_COUNT ((uint8_t)(sizeof(ColorTable)/sizeof(ColorTable[0])))

/*---------------- state ----------------*/
static volatile char  g_cmd       = 0;   /* single char command from host */
static uint8_t        g_cycle     = 0;   /* RGB auto-cycle enable */
static uint8_t        g_color_idx = 0;   /* current color in cycle */
static uint32_t       g_last_cycle = 0;  /* last color-change time (ms) */

/*---------------- RGB / beep drive ----------------*/
static void RGB_Off(void)
{
    GPIO_SetBits(RGB_PORT, RGB_R_PIN | RGB_G_PIN | RGB_B_PIN);
}

static void RGB_Show(uint8_t idx)
{
    RGB_Color_TypeDef c = ColorTable[idx];
    if (c.r) GPIO_ResetBits(RGB_PORT, RGB_R_PIN); else GPIO_SetBits(RGB_PORT, RGB_R_PIN);
    if (c.g) GPIO_ResetBits(RGB_PORT, RGB_G_PIN); else GPIO_SetBits(RGB_PORT, RGB_G_PIN);
    if (c.b) GPIO_ResetBits(RGB_PORT, RGB_B_PIN); else GPIO_SetBits(RGB_PORT, RGB_B_PIN);
}

static void Beep_Set(uint8_t on)
{
    if (on) GPIO_SetBits(BEEP_PORT, BEEP_PIN);
    else    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
}

/*---------------- GPIO init ----------------*/
static void GPIO_Init_All(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RGB_CLK | BEEP_CLK, ENABLE);

    g.GPIO_Pin   = RGB_R_PIN | RGB_G_PIN | RGB_B_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGB_PORT, &g);
    RGB_Off();

    g.GPIO_Pin = BEEP_PIN;
    GPIO_Init(BEEP_PORT, &g);
    Beep_Set(0);
}

/*---------------- USART1 init (register based, no stm32f10x_usart.c) ----------------*/
static void USART1_Init(void)
{
    GPIO_InitTypeDef g;
    NVIC_InitTypeDef n;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* PA9 -> TX */
    g.GPIO_Pin   = GPIO_Pin_9;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* PA10 -> RX */
    g.GPIO_Pin  = GPIO_Pin_10;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &g);

    /* 115200-8-N-1, RXNE interrupt */
    USART1->BRR = USART1_BRR_115200;
    USART1->CR3 = 0x0000;
    USART1->CR2 = 0x0000;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    n.NVIC_IRQChannel                   = USART1_IRQn;
    n.NVIC_IRQChannelPreemptionPriority = 0;
    n.NVIC_IRQChannelSubPriority        = 0;
    n.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&n);

    (void)USART1->SR;
    (void)USART1->DR;
}

/*---------------- USART1 RXNE interrupt: keep only the last received char ----------------*/
void USART1_IRQHandler(void)
{
    if (USART1->SR & USART_SR_RXNE)
    {
        g_cmd = (char)(USART1->DR & 0xFF);   /* read DR clears RXNE */
    }
}

/*---------------- command interpreter ----------------*/
static void Handle_Cmd(char c)
{
    switch (c)
    {
        case '0':                       /* all off */
            g_cycle = 0;
            RGB_Off();
            Beep_Set(0);
            break;
        case '1':                       /* red */
            g_cycle = 0; RGB_Show(0); break;
        case '2':                       /* green */
            g_cycle = 0; RGB_Show(1); break;
        case '3':                       /* yellow = red + green */
            g_cycle = 0; RGB_Show(3); break;
        case '4':                       /* blue */
            g_cycle = 0; RGB_Show(2); break;
        case '5':                       /* beep on */
            Beep_Set(1); break;
        case '6':                       /* beep off */
            Beep_Set(0); break;
        case '7':                       /* RGB auto cycle */
            g_cycle = 1;
            g_color_idx = 0;
            g_last_cycle = g_uwTick;
            RGB_Show(0);
            break;
        default:
            break;
    }
}

/*---------------- main ----------------*/
int main(void)
{
    GPIO_Init_All();
    USART1_Init();

    /* SysTick = 1ms time base: replaces inaccurate software for-loop delay */
    SysTick_Config(SystemCoreClock / 1000);

    while (1)
    {
        if (g_cmd)
        {
            char c = g_cmd;
            g_cmd = 0;
            Handle_Cmd(c);
        }

        /* 7-color cycle timed by SysTick clock (500ms per color) */
        if (g_cycle && (uint32_t)(g_uwTick - g_last_cycle) >= 500)
        {
            g_last_cycle = g_uwTick;
            RGB_Show(g_color_idx++);
            if (g_color_idx >= COLOR_COUNT) g_color_idx = 0;
        }
    }
}
