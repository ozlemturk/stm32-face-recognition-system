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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ssd1306.h"
#include "ssd1306_fonts.h"
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// UART protocol response codes
#define ACK  0x00  // Packet accepted successfully
#define NACK 0x01  // Packet rejected due to invalid data or CRC

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
// UART receive buffer for a single byte
uint8_t rx_data;

// Latest valid face recognition status received from the host
// '1': Access granted
// '0': Access denied
// '2': No face detected
volatile uint8_t faceStatus = '2';

// Timestamp of the last valid packet in milliseconds
volatile uint32_t lastRxTime = 0;

// Previously displayed status
// Initialized to 255 to force the initial display update
uint8_t previousStatus = 255;

// UART packet reception state machine
// 0: Wait for header
// 1: Receive payload
// 2: Verify CRC
uint8_t packetState = 0;

// Temporary storage for the received packet payload
uint8_t packetData;

// Counter for detected CRC errors
uint32_t crcErrorCount = 0;

// ACK or NACK response to be transmitted to the host
volatile uint8_t response = 0;

// Flag indicating that a response is ready for transmission
volatile uint8_t responseReady = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief Calculates the CRC-8 checksum of a single data byte.
 *
 * Polynomial: 0x07 (x^8 + x^2 + x + 1)
 * Initial value: 0x00

 */

uint8_t CRC8(uint8_t data) {
	uint8_t crc = 0x00;

	// Combine the input byte with the initial CRC value
	crc ^= data;

	// Process each bit of the input byte
	for (int i = 0; i < 8; i++) {
		// Check the most significant bit
		if (crc & 0x80) {
			// Shift left and apply the CRC polynomial
			crc = (crc << 1) ^ 0x07;
		} else {
			// Shift left without applying the polynomial
			crc = crc << 1;
		}
	}

	return crc;
}
/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {

	/* USER CODE BEGIN 1 */

	/* USER CODE END 1 */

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
	MX_USART2_UART_Init();
	/* USER CODE BEGIN 2 */

	ssd1306_Init();

	HAL_NVIC_SetPriority(USART2_IRQn, 0, 0);
	HAL_NVIC_EnableIRQ(USART2_IRQn);

	HAL_UART_Receive_IT(&huart2, &rx_data, 1);

	/* USER CODE END 2 */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1) {
		/* USER CODE END WHILE */

		/* USER CODE BEGIN 3 */

		uint8_t currentStatus;
		uint32_t rxTime;

		// Transmit pending ACK/NACK responses outside the ISR
		// to avoid blocking operations inside the interrupt.
		if (responseReady == 1) {
			uint8_t tx_data;

			// Critical section: protect shared response variables
			__disable_irq();

			tx_data = response;
			responseReady = 0;

			__enable_irq();

			// Send a one-byte response to the host
			HAL_UART_Transmit(&huart2, &tx_data, 1, 100);
		}

		// Critical section: obtain a consistent snapshot of
		// the status and timestamp shared with the UART ISR
		__disable_irq();

		currentStatus = faceStatus;
		rxTime = lastRxTime;

		__enable_irq();

		// Communication timeout mechanism
		// Return to the idle state if no valid packet is
		// received within 5 seconds.
		if (HAL_GetTick() - rxTime >= 5000) {
			currentStatus = '2';
		}

		// Update the display and LEDs only when the status changes.
		// This avoids unnecessary I2C communication.
		if (currentStatus != previousStatus) {
			previousStatus = currentStatus;

			// Clear the OLED display buffer
			ssd1306_Fill(Black);

			// Draw the application title
			ssd1306_SetCursor(8, 0);
			ssd1306_WriteString("FACE RECOGNITION", Font_7x10, White);

			// Draw a horizontal separator
			ssd1306_Line(0, 15, 127, 15, White);

			if (currentStatus == '1') {
				// Access granted: enable the green LED
				// and disable the red LED
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_RESET);

				// Display the access granted message
				ssd1306_SetCursor(15, 25);
				ssd1306_WriteString("ACCESS GRANTED", Font_7x10, White);

				ssd1306_SetCursor(35, 45);
				ssd1306_WriteString("WELCOME", Font_7x10, White);
			} else if (currentStatus == '0') {
				// Access denied: enable the red LED
				// and disable the green LED
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET);

				// Display the access denied message
				ssd1306_SetCursor(15, 25);
				ssd1306_WriteString("ACCESS DENIED", Font_7x10, White);

				ssd1306_SetCursor(15, 45);
				ssd1306_WriteString("UNKNOWN PERSON", Font_7x10, White);
			} else {
				// Idle state: disable both LEDs
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_RESET);

				// Display the waiting message
				ssd1306_SetCursor(8, 25);
				ssd1306_WriteString("NO FACE DETECTED", Font_7x10, White);

				ssd1306_SetCursor(30, 45);
				ssd1306_WriteString("WAITING...", Font_7x10, White);
			}

			// Transfer the display buffer to the OLED via I2C
			ssd1306_UpdateScreen();
		}
	}

	/* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

	/** Configure the main internal regulator output voltage
	 */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK) {
		Error_Handler();
	}
}

/**
 * @brief I2C1 Initialization Function
 * @param None
 * @retval None
 */
static void MX_I2C1_Init(void) {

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
	if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
		Error_Handler();
	}
	/* USER CODE BEGIN I2C1_Init 2 */

	/* USER CODE END I2C1_Init 2 */

}

/**
 * @brief USART2 Initialization Function
 * @param None
 * @retval None
 */
static void MX_USART2_UART_Init(void) {

	/* USER CODE BEGIN USART2_Init 0 */

	/* USER CODE END USART2_Init 0 */

	/* USER CODE BEGIN USART2_Init 1 */

	/* USER CODE END USART2_Init 1 */
	huart2.Instance = USART2;
	huart2.Init.BaudRate = 9600;
	huart2.Init.WordLength = UART_WORDLENGTH_8B;
	huart2.Init.StopBits = UART_STOPBITS_1;
	huart2.Init.Parity = UART_PARITY_NONE;
	huart2.Init.Mode = UART_MODE_TX_RX;
	huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
	huart2.Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(&huart2) != HAL_OK) {
		Error_Handler();
	}
	/* USER CODE BEGIN USART2_Init 2 */

	/* USER CODE END USART2_Init 2 */

}

/**
 * @brief GPIO Initialization Function
 * @param None
 * @retval None
 */
static void MX_GPIO_Init(void) {
	GPIO_InitTypeDef GPIO_InitStruct = { 0 };
	/* USER CODE BEGIN MX_GPIO_Init_1 */

	/* USER CODE END MX_GPIO_Init_1 */

	/* GPIO Ports Clock Enable */
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOD_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();

	/*Configure GPIO pin Output Level */
	HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12 | GPIO_PIN_14, GPIO_PIN_RESET);

	/*Configure GPIO pins : PD12 PD14 */
	GPIO_InitStruct.Pin = GPIO_PIN_12 | GPIO_PIN_14;
	GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

	/* USER CODE BEGIN MX_GPIO_Init_2 */

	/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/**
 * @brief UART receive completion callback.
 *
 * Implements a finite state machine (FSM) to receive
 * and validate incoming UART packets.
 *
 * Packet structure:
 * [HEADER: 1 byte] [DATA: 1 byte] [CRC-8: 1 byte]
 *
 * Valid packets update the application status and generate ACK.
 * Invalid packets generate NACK.
 *
 * @param huart Pointer to the UART handle.
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
	// Ensure that the interrupt originates from USART2
	if (huart->Instance == USART2) {
		switch (packetState) {
		case 0:
			// Wait for the packet synchronization header
			if (rx_data == 0xAA) {
				packetState = 1;
			}
			break;

		case 1:
			// Store the received payload byte
			packetData = rx_data;
			packetState = 2;
			break;

		case 2:
			// Compare the calculated CRC with the received CRC
			if (CRC8(packetData) == rx_data) {
				// Validate the received application status
				if (packetData == '1' || packetData == '0'
						|| packetData == '2') {
					// Update the application status
					faceStatus = packetData;
					// Refresh the communication timeout timestamp
					lastRxTime = HAL_GetTick();
					// Prepare a positive acknowledgment
					response = ACK;
				} else {
					// Reject unsupported status values
					response = NACK;
				}
			} else {
				// Increment the CRC error counter
				crcErrorCount++;
				// Prepare a negative acknowledgment
				response = NACK;
			}

			// Notify the main loop that a response is ready
			responseReady = 1;
			// Reset the FSM to receive the next packet
			packetState = 0;
			break;

		default:
			// Recover from an unexpected FSM state
			packetState = 0;
			break;
		}

		// Re-enable interrupt-driven reception for the next byte
		HAL_UART_Receive_IT(&huart2, &rx_data, 1);
	}
}

/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void) {
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1) {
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
