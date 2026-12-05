/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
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
#include "usb_host.h"
#include <string.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

#define CLI_COMMAND_SIZE 64U

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
UART_HandleTypeDef handle;

typedef struct
{
    uint8_t buffer[128];
    volatile uint16_t head;
    volatile uint16_t tail;
    volatile uint32_t overflow_count;
} circular_buffer_t;

typedef enum
{
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARNING,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG
} LogLevel_t;

/*
 * Change this to control which messages are printed.
 *
 * LOG_LEVEL_ERROR   : Only errors
 * LOG_LEVEL_WARNING : Errors and warnings
 * LOG_LEVEL_INFO    : Errors, warnings and information
 * LOG_LEVEL_DEBUG   : All messages
 */
#define LOG_ACTIVE_LEVEL LOG_LEVEL_DEBUG

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
void MX_USB_HOST_Process(void);
static void UART_Init(void);
void Circular_Buffer_Init(circular_buffer_t *cb);

static HAL_StatusTypeDef UART_SendString(const char *message);
static void CLI_PrintPrompt(void);
static void CLI_ProcessCommand(char *command);
static const char *Logger_GetPrefix(LogLevel_t level);
static void Logger_Write(LogLevel_t level, const char *message);

static uint8_t uart_rx_byte;

static uint8_t uart_process_byte;
/*
 * Last ring-buffer overflow count reported by the logger.
 *
 * This prevents the same overflow condition from being printed
 * continuously during every main-loop iteration.
 */
static uint32_t last_reported_overflow_count = 0U;

/*
 * UART interrupt reception error flag.
 *
 * Set inside interrupt/callback context and processed in the main loop.
 */
static volatile uint8_t uart_rx_rearm_error = 0U;

circular_buffer_t cb_buffer;

/*
 * CLI command storage.
 *
 * Maximum command length is 63 characters because the last location
 * is reserved for the terminating null character.
 */
static char cli_command[CLI_COMMAND_SIZE];

/*
 * Number of characters currently stored in cli_command.
 */
static uint16_t cli_command_length = 0U;

/*
 * Set when the user enters more characters than the command buffer can hold.
 * Additional characters are discarded until Enter is pressed.
 */
static uint8_t cli_overflow = 0U;

/*
 * Prevents a CRLF sequence from being interpreted as two commands.
 */
static uint8_t cli_ignore_next_lf = 0U;

void Circular_Buffer_Init(circular_buffer_t *cb)
{
    cb->head = 0;
    cb->tail = 0;
    cb->overflow_count = 0;
}

static HAL_StatusTypeDef UART_SendString(const char *message)
{
    size_t length;

    if (message == NULL)
    {
        return HAL_ERROR;
    }

    length = strlen(message);

    if (length == 0U)
    {
        return HAL_OK;
    }

    if (length > UINT16_MAX)
    {
        return HAL_ERROR;
    }

    return HAL_UART_Transmit(
        &handle,
        (const uint8_t *)message,
        (uint16_t)length,
        1000U);
}

static void CLI_PrintPrompt(void)
{
    if (UART_SendString("SMARTWATCH> ") != HAL_OK)
    {
        Error_Handler();
    }
}

static void CLI_ProcessCommand(char *command)
{
    if (strcmp(command, "help") == 0)
    {
        Logger_Write(LOG_LEVEL_INFO, "Executing help command");
        if (UART_SendString(
                "\r\n"
                "Available commands:\r\n"
                "  help        - Display available commands\r\n"
                "  status      - Display system status\r\n"
                "  led on      - Turn green LED on\r\n"
                "  led off     - Turn green LED off\r\n"
                "  led toggle  - Toggle green LED\r\n"
                "  info        - Display project information\r\n"
                "\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if (strcmp(command, "status") == 0)
    {
        if (UART_SendString(
                "\r\n"
                "System status: OK\r\n"
                "UART mode: Interrupt RX with ring buffer\r\n"
                "USB Host: Enabled\r\n"
                "\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if (strcmp(command, "led on") == 0)
    {
        /*
         * STM32F4 Discovery green LED is normally LD4 on PD12.
         * Use your existing LD4_Pin definition.
         */
        HAL_GPIO_WritePin(GPIOD, LD4_Pin, GPIO_PIN_SET);
        Logger_Write(LOG_LEVEL_INFO, "Green LED turned on");

        if (UART_SendString("\r\nLED: ON\r\n\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if (strcmp(command, "led off") == 0)
    {
        HAL_GPIO_WritePin(GPIOD, LD4_Pin, GPIO_PIN_RESET);
        Logger_Write(LOG_LEVEL_INFO, "Green LED turned off");

        if (UART_SendString("\r\nLED: OFF\r\n\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if (strcmp(command, "led toggle") == 0)
    {
        HAL_GPIO_TogglePin(GPIOD, LD4_Pin);
        Logger_Write(LOG_LEVEL_INFO, "Green LED toggled");

        if (UART_SendString("\r\nLED: TOGGLED\r\n\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if (strcmp(command, "info") == 0)
    {
        if (UART_SendString(
                "\r\n"
                "Project: STM32F407VG Smartwatch\r\n"
                "MCU: STM32F407VG\r\n"
                "CPU: Arm Cortex-M4F\r\n"
                "UART: USART2 at 115200 baud\r\n"
                "UART RX: Interrupt with 128-byte ring buffer\r\n"
                "Build system: GNU Make\r\n"
                "\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if (strcmp(command, "log test") == 0)
    {
        Logger_Write(LOG_LEVEL_ERROR, "Logger error test");
        Logger_Write(LOG_LEVEL_WARNING, "Logger warning test");
        Logger_Write(LOG_LEVEL_INFO, "Logger information test");
        Logger_Write(LOG_LEVEL_DEBUG, "Logger debug test");
    }
    else
    {
        Logger_Write(LOG_LEVEL_WARNING, "Unknown CLI command");
        if (UART_SendString("\r\nUnknown command: ") != HAL_OK)
        {
            Error_Handler();
        }

        if (UART_SendString(command) != HAL_OK)
        {
            Error_Handler();
        }

        if (UART_SendString(
                "\r\n"
                "Enter 'help' to display available commands.\r\n"
                "\r\n") != HAL_OK)
        {
            Error_Handler();
        }
    }
}

static const char *Logger_GetPrefix(LogLevel_t level)
{
    switch (level)
    {
    case LOG_LEVEL_ERROR:
        return "[ERROR] ";

    case LOG_LEVEL_WARNING:
        return "[WARNING] ";

    case LOG_LEVEL_INFO:
        return "[INFO] ";

    case LOG_LEVEL_DEBUG:
        return "[DEBUG] ";

    default:
        return "[UNKNOWN] ";
    }
}

static void Logger_Write(LogLevel_t level, const char *message)
{
    /*
     * A numerically higher level is less important.
     *
     * Example:
     * LOG_ACTIVE_LEVEL = LOG_LEVEL_INFO
     *
     * ERROR, WARNING and INFO are printed.
     * DEBUG is ignored.
     */
    if (level > LOG_ACTIVE_LEVEL)
    {
        return;
    }

    if (message == NULL)
    {
        return;
    }

    if (UART_SendString(Logger_GetPrefix(level)) != HAL_OK)
    {
        Error_Handler();
    }

    if (UART_SendString(message) != HAL_OK)
    {
        Error_Handler();
    }

    if (UART_SendString("\r\n") != HAL_OK)
    {
        Error_Handler();
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{

    if (huart->Instance == USART2)
    {
        uint16_t next_head;
        next_head = (cb_buffer.head + 1) % 128;

        if (next_head != cb_buffer.tail)
        {
            cb_buffer.buffer[cb_buffer.head] = uart_rx_byte;
            cb_buffer.head = (cb_buffer.head + 1) % 128;
        }
        else
        {
            cb_buffer.overflow_count++;
        }

        if (HAL_UART_Receive_IT(&handle, &uart_rx_byte, (uint16_t)1U) != HAL_OK)
        {
            /*
             * Do not call Logger_Write() here because it uses
             * blocking UART transmission.
             */
            uart_rx_rearm_error = 1U;
        }
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        /*
         * Clear overrun condition if it occurred.
         */
        if ((HAL_UART_GetError(huart) & HAL_UART_ERROR_ORE) != 0U)
        {
            __HAL_UART_CLEAR_OREFLAG(huart);
        }

        /*
         * The HAL may terminate interrupt reception after an overrun.
         * Try to arm the next one-byte reception.
         */
        if (HAL_UART_Receive_IT(&handle,
                                &uart_rx_byte,
                                1U) != HAL_OK)
        {
            uart_rx_rearm_error = 1U;
        }
    }
}

static void UART_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /*
     * Enable peripheral clocks.
     *
     * USART2 is connected to APB1.
     * PA2 and PA3 belong to GPIOA.
     */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    /*
     * PA2 = USART2_TX
     * PA3 = USART2_RX
     * AF7 = USART2 alternate function
     */
    GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;

    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = LD4_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;

    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /*
     * Configure USART2 as 115200, 8-N-1.
     */
    handle.Instance = USART2;
    handle.Init.BaudRate = 115200U;
    handle.Init.WordLength = UART_WORDLENGTH_8B;
    handle.Init.StopBits = UART_STOPBITS_1;
    handle.Init.Parity = UART_PARITY_NONE;
    handle.Init.Mode = UART_MODE_TX_RX;
    handle.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    handle.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&handle) != HAL_OK)
    {
        Error_Handler();
    }

    HAL_NVIC_SetPriority(USART2_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

    HAL_StatusTypeDef rx_it_ret = HAL_ERROR;
    HAL_StatusTypeDef reg_cback_ret = HAL_ERROR;

    /* MCU Configuration--------------------------------------------------------*/

    /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
    HAL_Init();

    /* USER CODE BEGIN Init */

    /* USER CODE END Init */

    /* Configure the system clock */
    SystemClock_Config();

    /* USER CODE BEGIN SysInit */

    /* USER CODE END SysInit */

    /* Initialize all configured peripherals */
    MX_GPIO_Init();
    MX_I2C1_Init();
    MX_USB_HOST_Init();
    /* USER CODE BEGIN 2 */

    UART_Init();

    Circular_Buffer_Init(&cb_buffer);

    reg_cback_ret = HAL_UART_RegisterCallback(&handle, HAL_UART_RX_COMPLETE_CB_ID, &HAL_UART_RxCpltCallback);
    if (reg_cback_ret != HAL_OK)
    {
        Error_Handler();
    }

    rx_it_ret = HAL_UART_Receive_IT(&handle, &uart_rx_byte, (uint16_t)1U);
    if (rx_it_ret != HAL_OK)
    {
        Error_Handler();
    }

    if (UART_SendString("\r\n"
                        "================================\r\n"
                        " STM32F407VG SMARTWATCH\r\n"
                        " UART Command Interface Ready\r\n"
                        "================================\r\n") != HAL_OK)
    {
        Error_Handler();
    }

    Logger_Write(LOG_LEVEL_INFO, "System initialized");
    Logger_Write(LOG_LEVEL_INFO, "USART2 interrupt reception enabled");
    Logger_Write(LOG_LEVEL_INFO, "UART RX ring buffer initialized");
    Logger_Write(LOG_LEVEL_INFO, "USB Host enabled");

    UART_SendString("\r\n");
    CLI_PrintPrompt();

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */

    /* USER CODE END WHILE */
    while (1)
    {
        /* USER CODE END WHILE */

        MX_USB_HOST_Process();

        /*
         * Report a reception re-arm failure from main-loop context.
         */
        if (uart_rx_rearm_error != 0U)
        {
            uart_rx_rearm_error = 0U;

            Logger_Write(
                LOG_LEVEL_ERROR,
                "USART2 interrupt reception could not be re-armed");

            /*
             * Attempt recovery again from normal application context.
             */
            if (HAL_UART_Receive_IT(&handle,
                                    &uart_rx_byte,
                                    1U) != HAL_OK)
            {
                /*
                 * Leave the flag set so recovery is retried.
                 */
                uart_rx_rearm_error = 1U;
            }

            CLI_PrintPrompt();
        }

        if (cb_buffer.overflow_count !=
            last_reported_overflow_count)
        {
            last_reported_overflow_count =
                cb_buffer.overflow_count;

            Logger_Write(
                LOG_LEVEL_WARNING,
                "UART RX ring buffer overflow; newest byte dropped");

            CLI_PrintPrompt();
        }

        /* USER CODE BEGIN 3 */

        /*
         * Process at most eight received bytes per iteration so USB Host
         * processing receives regular CPU time.
         */
        for (uint32_t count = 0U; count < 8U; count++)
        {
            /*
             * Ring buffer empty.
             */
            if (cb_buffer.head == cb_buffer.tail)
            {
                break;
            }

            /*
             * Remove one byte from the ring buffer.
             */
            uart_process_byte = cb_buffer.buffer[cb_buffer.tail];

            cb_buffer.tail =
                (uint16_t)((cb_buffer.tail + 1U) %
                           128);

            /*
             * Ignore LF immediately following CR.
             */
            if ((uart_process_byte == '\n') &&
                (cli_ignore_next_lf != 0U))
            {
                cli_ignore_next_lf = 0U;
                continue;
            }

            /*
             * A normal character means the previous CRLF sequence has ended.
             */
            if (uart_process_byte != '\n')
            {
                cli_ignore_next_lf = 0U;
            }

            /*
             * Enter handling.
             */
            if ((uart_process_byte == '\r') ||
                (uart_process_byte == '\n'))
            {
                if (uart_process_byte == '\r')
                {
                    cli_ignore_next_lf = 1U;
                }

                if (UART_SendString("\r\n") != HAL_OK)
                {
                    Error_Handler();
                }

                if (cli_overflow != 0U)
                {
                    if (UART_SendString(
                            "Command too long. Maximum length is 63 characters."
                            "\r\n\r\n") != HAL_OK)
                    {
                        Error_Handler();
                    }

                    cli_overflow = 0U;
                    cli_command_length = 0U;
                    cli_command[0] = '\0';

                    CLI_PrintPrompt();
                }
                else if (cli_command_length == 0U)
                {
                    /*
                     * Empty command. Print a new prompt.
                     */
                    CLI_PrintPrompt();
                }
                else
                {
                    /*
                     * Complete the C string and execute the command.
                     */
                    cli_command[cli_command_length] = '\0';

                    CLI_ProcessCommand(cli_command);

                    /*
                     * Prepare for the next command.
                     */
                    cli_command_length = 0U;
                    cli_command[0] = '\0';

                    CLI_PrintPrompt();
                }
            }
            /*
             * Handle Backspace and Delete.
             */
            else if ((uart_process_byte == 0x08U) ||
                     (uart_process_byte == 0x7FU))
            {
                if ((cli_command_length > 0U) &&
                    (cli_overflow == 0U))
                {
                    cli_command_length--;

                    /*
                     * Backspace, space, backspace:
                     * erase one displayed terminal character.
                     */
                    if (UART_SendString("\b \b") != HAL_OK)
                    {
                        Error_Handler();
                    }
                }
            }
            /*
             * Accept printable ASCII characters.
             */
            else if ((uart_process_byte >= 0x20U) &&
                     (uart_process_byte <= 0x7EU))
            {
                if (cli_overflow == 0U)
                {
                    if (cli_command_length <
                        (CLI_COMMAND_SIZE - 1U))
                    {
                        cli_command[cli_command_length] =
                            (char)uart_process_byte;

                        cli_command_length++;

                        /*
                         * Echo the received character.
                         */
                        if (HAL_UART_Transmit(
                                &handle,
                                &uart_process_byte,
                                1U,
                                100U) != HAL_OK)
                        {
                            Error_Handler();
                        }
                    }
                    else
                    {
                        /*
                         * Discard additional characters until Enter.
                         */
                        cli_overflow = 1U;
                    }
                }
            }
            else
            {
                /*
                 * Ignore non-printable control characters.
                 */
            }
        }

        /* USER CODE END 3 */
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

    /** Configure the main internal regulator output voltage
     */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /** Initializes the RCC Oscillators according to the specified parameters
     * in the RCC_OscInitTypeDef structure.
     */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 7;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    /** Initializes the CPU, AHB and APB buses clocks
     */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
 * @brief I2C1 Initialization Function
 * @param None
 * @retval None
 */
static void MX_I2C1_Init(void)
{

    /* USER CODE BEGIN I2C1_Init 0 */

    /* USER CODE END I2C1_Init 0 */

    /* USER CODE BEGIN I2C1_Init 1 */

    /* USER CODE END I2C1_Init 1 */
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 100000;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK)
    {
        Error_Handler();
    }
    /* USER CODE BEGIN I2C1_Init 2 */

    /* USER CODE END I2C1_Init 2 */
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
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    /*Configure GPIO pin Output Level */
    HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);

    /*Configure GPIO pin Output Level */
    HAL_GPIO_WritePin(OTG_FS_PowerSwitchOn_GPIO_Port, OTG_FS_PowerSwitchOn_Pin, GPIO_PIN_SET);

    /*Configure GPIO pin Output Level */
    HAL_GPIO_WritePin(GPIOD, LD4_Pin | LD3_Pin | LD5_Pin | LD6_Pin | Audio_RST_Pin, GPIO_PIN_RESET);

    /*Configure GPIO pin : CS_I2C_SPI_Pin */
    GPIO_InitStruct.Pin = CS_I2C_SPI_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(CS_I2C_SPI_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : OTG_FS_PowerSwitchOn_Pin */
    GPIO_InitStruct.Pin = OTG_FS_PowerSwitchOn_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(OTG_FS_PowerSwitchOn_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : PDM_OUT_Pin */
    GPIO_InitStruct.Pin = PDM_OUT_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(PDM_OUT_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : B1_Pin */
    GPIO_InitStruct.Pin = B1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_EVT_RISING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : BOOT1_Pin */
    GPIO_InitStruct.Pin = BOOT1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(BOOT1_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : CLK_IN_Pin */
    GPIO_InitStruct.Pin = CLK_IN_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(CLK_IN_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pins : LD4_Pin LD3_Pin LD5_Pin LD6_Pin
                             Audio_RST_Pin */
    GPIO_InitStruct.Pin = LD4_Pin | LD3_Pin | LD5_Pin | LD6_Pin | Audio_RST_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /*Configure GPIO pin : OTG_FS_OverCurrent_Pin */
    GPIO_InitStruct.Pin = OTG_FS_OverCurrent_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(OTG_FS_OverCurrent_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : MEMS_INT2_Pin */
    GPIO_InitStruct.Pin = MEMS_INT2_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_EVT_RISING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(MEMS_INT2_GPIO_Port, &GPIO_InitStruct);

    /* USER CODE BEGIN MX_GPIO_Init_2 */

    /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
    /* USER CODE BEGIN Error_Handler_Debug */
    /* User can add his own implementation to report the HAL error return state */
    __disable_irq();
    while (1)
    {
    }
    /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
    /* USER CODE BEGIN 6 */
    /* User can add his own implementation to report the file name and line number,
       ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
    /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
