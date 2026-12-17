#include "bsp.h"
#include "delay.h"
#include "dht11.h"
#include "usart.h"

void SystemClock_Config(void);
static void Error_Handler(void);

int main(void)
{
    DHT11_Data_t dht;

    HAL_Init();
    SystemClock_Config();   /* HSE 8MHz -> 72MHz；若板子没有外部晶振见文件末尾说明 */
    Delay_Init();
    USART1_Init();
    DHT11_Init();

    USART1_Printf("\r\n========================================\r\n");
    USART1_Printf(" STM32F103 DHT11 - Classroom Monitor\r\n");
    USART1_Printf(" UART1: 115200 8N1 | DHT11 DATA: PA1\r\n");
    USART1_Printf("========================================\r\n");

    /* 手册要求：上电后至少等待 2s 完成传感器初始化，再发起第一次通信 */
    Delay_ms(2000U);

    while (1)
    {
        DHT11_Status_t st = DHT11_Read(&dht);

        if (st == DHT11_OK)
        {
            USART1_Printf("Classroom: TEMP = %d.%u C, HUMI = %u.%u %%RH\r\n",
                          dht.temp_int, dht.temp_dec,
                          dht.humidity_int, dht.humidity_dec);
        }
        else
        {
            USART1_Printf("DHT11 read failed: %s\r\n",
                          (st == DHT11_ERR_CHECKSUM) ? "checksum error" : "timeout");
        }

        /* 手册规定两次通信最小间隔 2s；若想拿到“当前”环境值，
         * 可连续读 2 次并只保留第 2 次（第一次读的是上一次采样值）。 */
        Delay_ms(2000U);
    }
}

/*
 * 系统时钟：HSE 8MHz -> PLL x9 -> SYSCLK 72MHz
 * PCLK1 = 36MHz, PCLK2 = 72MHz
 * 若你的工程由 CubeMX 生成并已包含 SystemClock_Config()，请删除下面这个函数。
 * 若板子没有外部晶振，请用 CubeMX 生成一份 HSI 8MHz 的 SystemClock_Config()
 * 替换本函数，其余模块代码无需改动。
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState            = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue      = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL          = RCC_PLL_MUL9;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                      RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }
}

static void Error_Handler(void)
{
    while (1)
    {
        /* 时钟配置失败时停在这里，可在此加 LED 闪烁提示 */
    }
}
