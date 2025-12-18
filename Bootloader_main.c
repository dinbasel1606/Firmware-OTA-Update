/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Bootloader main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "string.h"
#include <stdbool.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef void (*pFunction)(void);

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
#if defined ( __ICCARM__ ) /*!< IAR Compiler */
#pragma location=0x2004c000
ETH_DMADescTypeDef  DMARxDscrTab[ETH_RX_DESC_CNT]; /* Ethernet Rx DMA Descriptors */
#pragma location=0x2004c0a0
ETH_DMADescTypeDef  DMATxDscrTab[ETH_TX_DESC_CNT]; /* Ethernet Tx DMA Descriptors */

#elif defined ( __CC_ARM )  /* MDK ARM Compiler */

__attribute__((at(0x2004c000))) ETH_DMADescTypeDef  DMARxDscrTab[ETH_RX_DESC_CNT]; /* Ethernet Rx DMA Descriptors */
__attribute__((at(0x2004c0a0))) ETH_DMADescTypeDef  DMATxDscrTab[ETH_TX_DESC_CNT]; /* Ethernet Tx DMA Descriptors */

#elif defined ( __GNUC__ ) /* GNU Compiler */

ETH_DMADescTypeDef DMARxDscrTab[ETH_RX_DESC_CNT] __attribute__((section(".RxDecripSection"))); /* Ethernet Rx DMA Descriptors */
ETH_DMADescTypeDef DMATxDscrTab[ETH_TX_DESC_CNT] __attribute__((section(".TxDecripSection")));   /* Ethernet Tx DMA Descriptors */
#endif

ETH_TxPacketConfig TxConfig;

ETH_HandleTypeDef heth;

I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart3;

PCD_HandleTypeDef hpcd_USB_OTG_FS;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ETH_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_USB_OTG_FS_PCD_Init(void);
/* USER CODE BEGIN PFP */

static uint32_t calculate_crc32(uint8_t *data, uint32_t len);
static bool     app_is_valid(void);
static void     install_new_firmware(const fw_metadata_t *meta);
void            jump_to_application(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The bootloader entry point.
  * @retval int
  */
int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* Configure the system clock */
  SystemClock_Config();

  /* Initialize GPIO (LEDs, button) */
  MX_GPIO_Init();

  /* --- BOOT INDICATION --- */

  /* Red ON solid = "bootloader is running" */
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_SET);

  /* Make sure green & blue are off initially */
  HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /* Blink blue a few times so you SEE the bootloader, then jump to app */
  for (int i = 0; i < 10; i++)
  {
    HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);   // blue
    HAL_Delay(100);
  }

  /* --- (OPTIONAL) CHECK FOR UPDATE & INSTALL ---
   * You can uncomment this block later when PC-side update is ready.

  fw_metadata_t *meta = (fw_metadata_t *)METADATA_ADDR;

  bool has_update = (meta->magic == FW_MAGIC) &&
                    (meta->update_flag == FW_FLAG_READY) &&
                    (meta->size_bytes > 0U) &&
                    (meta->size_bytes < 0x60000U); // < 384 KB

  if (has_update)
  {
    uint8_t  *image   = (uint8_t *)DOWNLOAD_ADDR;
    uint32_t calc_crc = calculate_crc32(image, meta->size_bytes);

    if (calc_crc == meta->crc32)
    {
      install_new_firmware(meta);
    }
  }
  */

  /* --- TRY TO RUN THE APPLICATION --- */
  jump_to_application();

  /* If we ever come back here (we shouldn't), show an error */
  while (1)
  {
    // Fatal: app returned or jump failed
    HAL_GPIO_TogglePin(LD3_GPIO_Port, LD3_Pin);   // red blink
    HAL_Delay(200);
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  //HAL_PWREx_ConfigVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 200;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, LD1_Pin|LD3_Pin|LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(USB_PowerSwitchOn_GPIO_Port, USB_PowerSwitchOn_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : USER_Btn_Pin */
  GPIO_InitStruct.Pin = USER_Btn_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(USER_Btn_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LD1_Pin LD3_Pin LD2_Pin */
  GPIO_InitStruct.Pin = LD1_Pin|LD3_Pin|LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : USB_PowerSwitchOn_Pin */
  GPIO_InitStruct.Pin = USB_PowerSwitchOn_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(USB_PowerSwitchOn_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : USB_OverCurrent_Pin */
  GPIO_InitStruct.Pin = USB_OverCurrent_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(USB_OverCurrent_GPIO_Port, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void jump_to_application(void)
{
  uint32_t app_sp    = *(__IO uint32_t *)APP_START_ADDR;
  uint32_t app_reset = *(__IO uint32_t *)(APP_START_ADDR + 4U);

  /* --- Check if app looks valid --- */
  if (!app_is_valid())
  {
    /* No valid app: blink blue forever and stay in bootloader */
    while (1)
    {
      HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);  // blue
      HAL_Delay(200);
    }
  }

  __disable_irq();

  /* Optional: De-init HAL & clocks before jumping */
  HAL_DeInit();
  HAL_RCC_DeInit();

  /* Relocate vector table to application region */
  SCB->VTOR = APP_START_ADDR;

  /* Set MSP to app’s initial stack pointer */
  __set_MSP(app_sp);

  /* Jump to app's Reset_Handler */
  pFunction app_reset_handler = (pFunction)app_reset;
  app_reset_handler();  // Should never return
}

static bool app_is_valid(void)
{
  uint32_t app_sp    = *(__IO uint32_t *)APP_START_ADDR;
  uint32_t app_reset = *(__IO uint32_t *)(APP_START_ADDR + 4U);

  /* Stack pointer must be in SRAM range (0x2000_0000 – 0x2004_FFFF for 320 KB) */
  if ((app_sp < 0x20000000U) || (app_sp > (0x20000000U + 320U * 1024U)))
  {
    return false;
  }

  /* Reset handler must be in Flash, after application start */
  if ((app_reset < APP_START_ADDR) || (app_reset > 0x080FFFFFU))
  {
    return false;
  }

  return true;
}

static void install_new_firmware(const fw_metadata_t *meta)
{
  HAL_StatusTypeDef      status;
  FLASH_EraseInitTypeDef erase;
  uint32_t               sector_error = 0U;

  /* 1. Erase application sectors (4 & 5) */
  HAL_FLASH_Unlock();

  erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
  erase.Sector       = FLASH_SECTOR_4;
  erase.NbSectors    = 2U;  /* sectors 4 and 5 */
  erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;

  status = HAL_FLASHEx_Erase(&erase, &sector_error);
  if (status != HAL_OK)
  {
    HAL_FLASH_Lock();
    Error_Handler();
  }

  /* 2. Program application from DOWNLOAD_ADDR to APP_START_ADDR */
  uint32_t remaining = meta->size_bytes;
  uint32_t dest_addr = APP_START_ADDR;
  uint8_t *src       = (uint8_t *)DOWNLOAD_ADDR;

  uint8_t  buf[8];
  uint32_t idx;

  while (remaining > 0U)
  {
    idx = 0U;
    while ((idx < 8U) && (remaining > 0U))
    {
      buf[idx++] = *src++;
      remaining--;
    }
    while (idx < 8U)
    {
      buf[idx++] = 0xFFU;
    }

    uint64_t dw;
    memcpy(&dw, buf, sizeof(dw));

    status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, dest_addr, dw);
    if (status != HAL_OK)
    {
      HAL_FLASH_Lock();
      Error_Handler();
    }

    dest_addr += 8U;
  }

  /* 3. Clear metadata: erase sector 7 */
  erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
  erase.Sector       = FLASH_SECTOR_7;  /* metadata sector */
  erase.NbSectors    = 1U;
  erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;

  status = HAL_FLASHEx_Erase(&erase, &sector_error);
  if (status != HAL_OK)
  {
    HAL_FLASH_Lock();
    Error_Handler();
  }

  HAL_FLASH_Lock();
}

static uint32_t calculate_crc32(uint8_t *data, uint32_t len)
{
  uint32_t crc = 0xFFFFFFFFU;

  for (uint32_t i = 0U; i < len; i++)
  {
    crc ^= data[i];
    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
      if (crc & 1U)
      {
        crc = (crc >> 1) ^ 0xEDB88320U;
      }
      else
      {
        crc >>= 1;
      }
    }
  }

  return ~crc;
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
    HAL_GPIO_TogglePin(LD3_GPIO_Port, LD3_Pin);
    HAL_Delay(200);
  }
  /* USER CODE END Error_Handler_Debug */
}
