/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    subghz_phy_app.c
  * @author  MCD Application Team
  * @brief   Application of the SubGHz_Phy Middleware
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2021 STMicroelectronics.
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
#include "platform.h"
#include "sys_app.h"
#include "subghz_phy_app.h"
#include "radio.h"

/* USER CODE BEGIN Includes */
#include "stm32_timer.h"
#include "utilities_def.h"
#include "app_version.h"
#include "mbmuxif_sys.h"
#include "stm32wlxx_hal.h"
/* USER CODE END Includes */

/* External variables ---------------------------------------------------------*/
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* REYAX frame constants */
#define REYAX_DST_ADDR                51     /* Destination address (RYLR896) */
#define REYAX_SRC_ADDR                1      /* Source address (STM32) */
#define REYAX_HEADER_SIZE             5      /* DST(2) + SRC(2) + LEN(1) */

/* Transmission timing */
#define TX_TIMEOUT_VALUE              3000   /* TX timeout in ms */
#define TX_PERIOD_MS                  2000  /* Periodic transmission interval (2 seconds) */

/* Buffer sizes */
#define MAX_APP_BUFFER_SIZE          255
#if (PAYLOAD_LEN > MAX_APP_BUFFER_SIZE)
#error PAYLOAD_LEN must be less or equal than MAX_APP_BUFFER_SIZE
#endif /* (PAYLOAD_LEN > MAX_APP_BUFFER_SIZE) */

/* ADC Configuration */
#define ADC_RESOLUTION                4095    /* 12-bit ADC: 0-4095 */
#define ADC_VREF_MV                  3300    /* Reference voltage in mV (VDD) */
#define ADC_SAMPLES                   4       /* Number of samples for averaging */

/* Calibration parameters for Wheatstone Bridge + Op-Amp setup
 * 
 * Your setup: Wheatstone bridge (Rsense) -> Op-Amp -> ADC
 * 
 * The ADC reads a voltage that's proportional to the change in Rsense.
 * We use a two-point linear calibration:
 *   R = (ADC_value - ADC_OFFSET) * SCALE_FACTOR
 * 
 * To calibrate:
 * 1. Measure ADC value at a known resistance (e.g., R_min)
 * 2. Measure ADC value at another known resistance (e.g., R_max)
 * 3. Calculate:
 *    SCALE_FACTOR = (R_max - R_min) / (ADC_max - ADC_min)
 *    ADC_OFFSET = ADC_min - (R_min / SCALE_FACTOR)
 * 
 * Example: If ADC=500 at R=1000Ω and ADC=3000 at R=5000Ω:
 *    SCALE_FACTOR = (5000-1000)/(3000-500) = 1.6 Ω/ADC_count
 *    ADC_OFFSET = 500 - (1000/1.6) = -125 (or adjust to 0 if bridge balanced at min)
 */
#define RESISTANCE_SCALE_FACTOR       1.6f   /* Ω per ADC count (calibrate this!) */
#define ADC_OFFSET                   0      /* ADC offset (calibrate this!) */
#define RESISTANCE_MIN_OHMS          0      /* Minimum expected resistance */
#define RESISTANCE_MAX_OHMS          99999   /* Maximum expected resistance */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* Radio events function pointer */
static RadioEvents_t RadioEvents;
static uint16_t TxBufferSize = 0;

/* USER CODE BEGIN PV */
/* App Tx Buffer*/
static uint8_t BufferTx[MAX_APP_BUFFER_SIZE];

/* Timer for periodic transmission */
static UTIL_TIMER_Object_t timerTx;

/* Transmission ready flag */
static bool txReady = true;

/* ADC handle */
static ADC_HandleTypeDef hadc1;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/*!
 * @brief Function to be executed on Radio Tx Done event
 */
static void OnTxDone(void);

/**
  * @brief Function executed on Radio Tx Timeout event
  */
static void OnTxTimeout(void);

/* USER CODE BEGIN PFP */
/**
  * @brief Build REYAX frame format: [DST(2)][SRC(2)][LEN(1)][PAYLOAD(N)]
  * @param dst Destination address (16-bit)
  * @param src Source address (16-bit)
  * @param payload Pointer to payload data
  * @param payload_len Payload length in bytes
  * @return Total frame size (header + payload)
  */
static uint16_t build_reyax_frame(uint16_t dst, uint16_t src, const uint8_t *payload, uint8_t payload_len);

/**
  * @brief Configure and send radio transmission
  */
static void RadioSend(void);

/**
  * @brief Timer callback for periodic transmission
  * @param context Timer context (unused)
  */
static void OnTxTimerEvent(void *context);

/**
  * @brief Transmit sensor data (reads ADC and converts to resistance)
  */
static void TransmitSensorData(void);

/**
  * @brief Initialize ADC peripheral
  * @return HAL status
  */
static HAL_StatusTypeDef ADC_Init_Sensor(void);

/**
  * @brief Read ADC value with averaging
  * @return Averaged ADC value (0-4095)
  */
static uint16_t ADC_Read_Averaged(void);

/**
  * @brief Convert ADC value to resistance in ohms
  * @param adcValue Raw ADC reading (0-4095)
  * @return Resistance in ohms
  */
static uint16_t ADC_To_Resistance(uint16_t adcValue);

/* USER CODE END PFP */

/* Exported functions ---------------------------------------------------------*/
void SubghzApp_Init(void)
{
  /* USER CODE BEGIN SubghzApp_Init_1 */
  FEAT_INFO_Param_t *p_cm0plus_specific_features_info;
  uint32_t feature_version = 0UL;

  APP_LOG(TS_OFF, VLEVEL_M, "\n\rREYAX Transmitter\n\r");
  /* Get CM4 SubGHY_Phy APP version*/
  APP_LOG(TS_OFF, VLEVEL_M, "M4 APP_VERSION:      V%X.%X.%X\r\n",
          (uint8_t)(APP_VERSION_MAIN),
          (uint8_t)(APP_VERSION_SUB1),
          (uint8_t)(APP_VERSION_SUB2));

  /* Get CM0 SubGHY_Phy APP version*/
  p_cm0plus_specific_features_info = MBMUXIF_SystemGetFeatCapabInfoPtr(FEAT_INFO_SYSTEM_ID);
  feature_version = p_cm0plus_specific_features_info->Feat_Info_Feature_Version;
  APP_LOG(TS_OFF, VLEVEL_M, "M0PLUS_APP_VERSION:  V%X.%X.%X\r\n",
          (uint8_t)(feature_version >> 24),
          (uint8_t)(feature_version >> 16),
          (uint8_t)(feature_version >> 8));

  /* Get MW SubGhz_Phy info */
  p_cm0plus_specific_features_info = MBMUXIF_SystemGetFeatCapabInfoPtr(FEAT_INFO_RADIO_ID);
  feature_version = p_cm0plus_specific_features_info->Feat_Info_Feature_Version;
  APP_LOG(TS_OFF, VLEVEL_M, "MW_RADIO_VERSION:    V%X.%X.%X\r\n",
          (uint8_t)(feature_version >> 24),
          (uint8_t)(feature_version >> 16),
          (uint8_t)(feature_version >> 8));

  /* USER CODE END SubghzApp_Init_1 */

  /* Radio initialization */
  RadioEvents.TxDone = OnTxDone;
  RadioEvents.TxTimeout = OnTxTimeout;
  RadioEvents.RxDone = NULL;  /* Not used - TX only */
  RadioEvents.RxTimeout = NULL;  /* Not used - TX only */
  RadioEvents.RxError = NULL;  /* Not used - TX only */

  Radio.Init(&RadioEvents);

  /* USER CODE BEGIN SubghzApp_Init_2 */
  /* Radio Set frequency */
  Radio.SetChannel(RF_FREQUENCY);

  /* Radio configuration */
#if ((USE_MODEM_LORA == 1) && (USE_MODEM_FSK == 0))
  APP_LOG(TS_OFF, VLEVEL_M, "---------------\n\r");
  APP_LOG(TS_OFF, VLEVEL_M, "LORA_MODULATION\n\r");
  APP_LOG(TS_OFF, VLEVEL_M, "LORA_BW=%d kHz\n\r", (1 << LORA_BANDWIDTH) * 125);
  APP_LOG(TS_OFF, VLEVEL_M, "LORA_SF=%d\n\r", LORA_SPREADING_FACTOR);
#elif ((USE_MODEM_LORA == 0) && (USE_MODEM_FSK == 1))
  APP_LOG(TS_OFF, VLEVEL_M, "---------------\n\r");
  APP_LOG(TS_OFF, VLEVEL_M, "FSK_MODULATION\n\r");
  APP_LOG(TS_OFF, VLEVEL_M, "FSK_BW=%d Hz\n\r", FSK_BANDWIDTH);
  APP_LOG(TS_OFF, VLEVEL_M, "FSK_DR=%d bits/s\n\r", FSK_DATARATE);
#else
#error "Please define a modulation in the subghz_phy_app.h file."
#endif /* USE_MODEM_LORA | USE_MODEM_FSK */

  /* Initialize TX buffer */
  memset(BufferTx, 0x0, MAX_APP_BUFFER_SIZE);

  /* Initialize ADC for sensor reading */
  if (ADC_Init_Sensor() != HAL_OK)
  {
    APP_LOG(TS_OFF, VLEVEL_M, "ADC initialization failed!\n\r");
  }
  else
  {
    APP_LOG(TS_OFF, VLEVEL_M, "ADC initialized successfully\n\r");
  }

  /* Create periodic transmission timer */
  UTIL_TIMER_Create(&timerTx, TX_PERIOD_MS, UTIL_TIMER_PERIODIC, OnTxTimerEvent, NULL);
  
  /* Start periodic transmission */
  UTIL_TIMER_Start(&timerTx);
  
  /* Send first transmission immediately */
  HAL_Delay(100); /* Small delay for radio to be ready */
  TransmitSensorData();
  
  APP_LOG(TS_OFF, VLEVEL_M, "Transmitter started - sending every %d ms\n\r", TX_PERIOD_MS);
  /* USER CODE END SubghzApp_Init_2 */
}

/* USER CODE BEGIN EF */

/* USER CODE END EF */

/* Private functions ---------------------------------------------------------*/
static void OnTxDone(void)
{
  /* USER CODE BEGIN OnTxDone */
  APP_LOG(TS_ON, VLEVEL_L, "OnTxDone\n\r");
  txReady = true;
  /* USER CODE END OnTxDone */
}

static void OnTxTimeout(void)
{
  /* USER CODE BEGIN OnTxTimeout */
  APP_LOG(TS_ON, VLEVEL_L, "OnTxTimeout\n\r");
  txReady = true;
  /* USER CODE END OnTxTimeout */
}

/* USER CODE BEGIN PrFD */
/**
  * @brief Build REYAX frame format: [DST(2)][SRC(2)][LEN(1)][PAYLOAD(N)]
  * @param dst Destination address (16-bit)
  * @param src Source address (16-bit)
  * @param payload Pointer to payload data
  * @param payload_len Payload length in bytes
  * @return Total frame size (header + payload)
  */
static uint16_t build_reyax_frame(uint16_t dst, uint16_t src, const uint8_t *payload, uint8_t payload_len)
{
  /* REYAX frame format:
   * byte0: DST_LSB
   * byte1: DST_MSB
   * byte2: SRC_LSB
   * byte3: SRC_MSB
   * byte4: PAYLOAD_LEN
   * byte5..byte(5+N-1): PAYLOAD bytes
   */
  BufferTx[0] = (uint8_t)(dst & 0xFF);        /* DST_LSB */
  BufferTx[1] = (uint8_t)((dst >> 8) & 0xFF); /* DST_MSB */
  BufferTx[2] = (uint8_t)(src & 0xFF);        /* SRC_LSB */
  BufferTx[3] = (uint8_t)((src >> 8) & 0xFF); /* SRC_MSB */
  BufferTx[4] = payload_len;                  /* PAYLOAD_LEN */
  
  if (payload != NULL && payload_len > 0)
  {
    memcpy(&BufferTx[REYAX_HEADER_SIZE], payload, payload_len);
  }
  
  TxBufferSize = REYAX_HEADER_SIZE + payload_len;
  return TxBufferSize;
}

/**
  * @brief Configure and send radio transmission
  */
static void RadioSend(void)
{
#if ((USE_MODEM_LORA == 1) && (USE_MODEM_FSK == 0))
  Radio.Sleep();
  Radio.SetChannel(RF_FREQUENCY);
  Radio.SetTxConfig(MODEM_LORA, TX_OUTPUT_POWER, 0, LORA_BANDWIDTH,
                    LORA_SPREADING_FACTOR, LORA_CODINGRATE,
                    LORA_PREAMBLE_LENGTH, LORA_FIX_LENGTH_PAYLOAD_ON,
                    true, 0, 0, LORA_IQ_INVERSION_ON, TX_TIMEOUT_VALUE);
  Radio.SetMaxPayloadLength(MODEM_LORA, MAX_APP_BUFFER_SIZE);
#elif ((USE_MODEM_LORA == 0) && (USE_MODEM_FSK == 1))
  Radio.SetTxConfig(MODEM_FSK, TX_OUTPUT_POWER, FSK_FDEV, 0,
                    FSK_DATARATE, 0,
                    FSK_PREAMBLE_LENGTH, FSK_FIX_LENGTH_PAYLOAD_ON,
                    true, 0, 0, 0, TX_TIMEOUT_VALUE);
  Radio.SetMaxPayloadLength(MODEM_FSK, MAX_APP_BUFFER_SIZE);
#else
#error "Please define a modulation in the subghz_phy_app.h file."
#endif /* USE_MODEM_LORA | USE_MODEM_FSK */

  Radio.Send(BufferTx, TxBufferSize);
}

/**
  * @brief Timer callback for periodic transmission
  * @param context Timer context (unused)
  */
static void OnTxTimerEvent(void *context)
{
  (void)context; /* Unused parameter */
  
  if (txReady)
  {
    TransmitSensorData();
  }
}

/**
  * @brief Initialize ADC peripheral
  * @return HAL status
  */
static HAL_StatusTypeDef ADC_Init_Sensor(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};
  
  /* Configure ADC */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    return HAL_ERROR;
  }
  
  /* Configure ADC channel */
  /* Using ADC1_IN0 (PA0) - change if using different pin */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = ADC_RANK_CHANNEL_NUMBER;
  sConfig.SamplingTime = ADC_SAMPLETIME_247CYCLES_5;
  
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    return HAL_ERROR;
  }
  
  /* Calibrate ADC */
  if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK)
  {
    return HAL_ERROR;
  }
  
  return HAL_OK;
}

/**
  * @brief Read ADC value with averaging
  * @return Averaged ADC value (0-4095)
  */
static uint16_t ADC_Read_Averaged(void)
{
  uint32_t sum = 0;
  uint16_t i;
  
  for (i = 0; i < ADC_SAMPLES; i++)
  {
    /* Start conversion */
    if (HAL_ADC_Start(&hadc1) != HAL_OK)
    {
      return 0;
    }
    
    /* Wait for conversion */
    if (HAL_ADC_PollForConversion(&hadc1, 100) != HAL_OK)
    {
      HAL_ADC_Stop(&hadc1);
      return 0;
    }
    
    /* Read value */
    sum += HAL_ADC_GetValue(&hadc1);
    
    /* Stop conversion */
    HAL_ADC_Stop(&hadc1);
    
    /* Small delay between samples */
    HAL_Delay(1);
  }
  
  /* Return average */
  return (uint16_t)(sum / ADC_SAMPLES);
}

/**
  * @brief Convert ADC value to resistance in ohms
  * 
  * For Wheatstone Bridge + Op-Amp setup:
  * - ADC reads amplified voltage from bridge
  * - Voltage is proportional to change in Rsense
  * - Linear relationship: R = (ADC - ADC_OFFSET) * SCALE_FACTOR
  * 
  * @param adcValue Raw ADC reading (0-4095)
  * @return Resistance in ohms
  */
static uint16_t ADC_To_Resistance(uint16_t adcValue)
{
  int32_t resistance;
  
  /* Linear calibration: R = (ADC - OFFSET) * SCALE_FACTOR
   * This accounts for:
   * - Bridge imbalance at zero (offset)
   * - Op-amp gain (affects scale factor)
   * - Bridge resistor values (affect scale factor)
   */
  resistance = (int32_t)((adcValue - ADC_OFFSET) * RESISTANCE_SCALE_FACTOR);
  
  /* Clamp to valid range */
  if (resistance < RESISTANCE_MIN_OHMS)
  {
    resistance = RESISTANCE_MIN_OHMS;
  }
  else if (resistance > RESISTANCE_MAX_OHMS)
  {
    resistance = RESISTANCE_MAX_OHMS;
  }
  
  return (uint16_t)resistance;
}

/**
  * @brief Transmit sensor data (reads ADC and converts to resistance)
  */
static void TransmitSensorData(void)
{
  uint16_t adcValue;
  uint16_t resistance;
  uint8_t payload[16];
  uint8_t payloadLen = 0;
  
  /* Read ADC value */
  adcValue = ADC_Read_Averaged();
  
  /* Convert to resistance using calibrated formula */
  /* Formula: R = (ADC - ADC_OFFSET) * SCALE_FACTOR
   * This accounts for:
   * - Wheatstone bridge output voltage
   * - Op-amp gain
   * - Bridge resistor values
   */
  resistance = ADC_To_Resistance(adcValue);
  
  /* Format payload as readable string: "R#####" (up to 5 digits) */
  payload[payloadLen++] = 'R';
  
  /* Convert resistance value to ASCII */
  uint16_t val = resistance;
  uint8_t digits[5];
  uint8_t numDigits = 0;
  uint8_t i;
  
  /* Extract digits */
  if (val == 0)
  {
    digits[numDigits++] = 0;
  }
  else
  {
    while (val > 0 && numDigits < 5)
    {
      digits[numDigits++] = val % 10;
      val /= 10;
    }
  }
  
  /* Pad with zeros if less than 4 digits, then reverse */
  while (numDigits < 4)
  {
    digits[numDigits++] = 0;
  }
  
  /* Write digits in reverse order (most significant first) */
  for (i = numDigits; i > 0; i--)
  {
    payload[payloadLen++] = '0' + digits[i - 1];
  }
  
  APP_LOG(TS_ON, VLEVEL_L, "ADC: %d, Resistance: %d ohms, Tx: ", adcValue, resistance);
  for (i = 0; i < payloadLen; i++)
  {
    APP_LOG(TS_OFF, VLEVEL_L, "%c", payload[i]);
  }
  APP_LOG(TS_OFF, VLEVEL_L, "\n\r");
  
  /* Build REYAX frame */
  build_reyax_frame(REYAX_DST_ADDR, REYAX_SRC_ADDR, payload, payloadLen);
  
  /* Mark as not ready to prevent overlapping transmissions */
  txReady = false;
  
  /* Send */
  RadioSend();
}

/* USER CODE END PrFD */
