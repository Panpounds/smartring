#include "bsp_rgb.h"
#include "FreeRTOS.h"
#include "task.h"

/* 七色顺序: 红 黄 绿 青 蓝 紫 白 (1 = 该通道点亮, 0 = 熄灭) */
static const RGB_TypeDef RGB_Table[] =
{
    {1, 0, 0},   /* 0 红 */
    {1, 1, 0},   /* 1 黄 = 红 + 绿 */
    {0, 1, 0},   /* 2 绿 */
    {0, 1, 1},   /* 3 青 = 绿 + 蓝 */
    {0, 0, 1},   /* 4 蓝 */
    {1, 0, 1},   /* 5 紫 = 红 + 蓝 */
    {1, 1, 1}    /* 6 白 = 红 + 绿 + 蓝 */
};

/* s_on 是唯一的开关状态, 只由 RGB_SetOn/RGB_Toggle 在临界区内修改。
   换色(RGB_Tick)绝不写 s_on, 否则灯任务每 500ms 会把"关"重新改成"开",
   导致 K2 按第二下关不掉。 */
static volatile uint8_t s_on = 0U;
static uint8_t s_idx = 0;

void RGB_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* 低电平点亮, 上电输出高电平 = 全灭 */
    GPIO_SetBits(GPIOB, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5);
}

/* r/g/b: 1=点亮, 0=熄灭；硬件低电平有效。只写 IO, 不碰开关状态。 */
void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) GPIO_ResetBits(GPIOB, GPIO_Pin_5); else GPIO_SetBits(GPIOB, GPIO_Pin_5);
    if (g) GPIO_ResetBits(GPIOB, GPIO_Pin_0); else GPIO_SetBits(GPIOB, GPIO_Pin_0);
    if (b) GPIO_ResetBits(GPIOB, GPIO_Pin_1); else GPIO_SetBits(GPIOB, GPIO_Pin_1);
}

void RGB_ShowColor(uint8_t index)
{
    if (index >= RGB_GetColorCount()) return;   /* 防数组越界 */
    s_idx = index;
    RGB_Set(RGB_Table[index].r, RGB_Table[index].g, RGB_Table[index].b);
}

uint8_t RGB_GetColorCount(void)
{
    return (uint8_t)(sizeof(RGB_Table) / sizeof(RGB_Table[0]));
}

/* 切到下一个颜色, 到尾回到红 (关灯时绝不自行点亮) */
void RGB_NextColor(void)
{
    taskENTER_CRITICAL();
    if (s_on) {
        s_idx++;
        if (s_idx >= RGB_GetColorCount()) s_idx = 0;
        RGB_Set(RGB_Table[s_idx].r, RGB_Table[s_idx].g, RGB_Table[s_idx].b);
    }
    taskEXIT_CRITICAL();
}

/* 灯任务每 500ms 调一次: 开着才换色; 返回当前开关状态。
   判断+换色整体在临界区内, 与 K2 的开关动作互斥, 不会抢状态。 */
uint8_t RGB_Tick(void)
{
    uint8_t on;
    taskENTER_CRITICAL();
    on = s_on;
    if (s_on) {
        s_idx++;
        if (s_idx >= RGB_GetColorCount()) s_idx = 0;
        RGB_Set(RGB_Table[s_idx].r, RGB_Table[s_idx].g, RGB_Table[s_idx].b);
    }
    taskEXIT_CRITICAL();
    return on;
}

/* 七色灯全灭 */
void RGB_AllOff(void)
{
    taskENTER_CRITICAL();
    s_on = 0U;
    RGB_Set(0, 0, 0);
    taskEXIT_CRITICAL();
}

/* 开/关: 开时从红色起步, 关时全灭 */
void RGB_SetOn(uint8_t on)
{
    taskENTER_CRITICAL();
    s_on = on ? 1U : 0U;
    if (s_on) { s_idx = 0; RGB_Set(RGB_Table[0].r, RGB_Table[0].g, RGB_Table[0].b); }
    else      { RGB_Set(0, 0, 0); }
    taskEXIT_CRITICAL();
}

/* 按一次开、再按一次关 (K2 直接调用, 读-改-写整体在临界区内) */
void RGB_Toggle(void)
{
    taskENTER_CRITICAL();
    s_on = s_on ? 0U : 1U;
    if (s_on) { s_idx = 0; RGB_Set(RGB_Table[0].r, RGB_Table[0].g, RGB_Table[0].b); }
    else      { RGB_Set(0, 0, 0); }
    taskEXIT_CRITICAL();
}

uint8_t RGB_IsOn(void)
{
    return s_on;
}

/* 当前颜色编号 (0=红 1=黄 2=绿 3=青 4=蓝 5=紫 6=白)。
   只读 s_idx, 不改开关状态; UI 用它画白框高亮。 */
uint8_t RGB_GetColorIndex(void)
{
    return s_idx;
}
