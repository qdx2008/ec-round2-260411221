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
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "bsp_uart.h"
#include "bsp_gpio.h"
#include "selfcheck.h"
#include "sys_status.h"
#include "homing.h"
#include "attitude.h"
#include "mpu6050.h"
#include "link.h"
#include "frame.h"
#include "bsp_pwm.h"
#include "servo.h"
#include "interp.h"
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

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/*
 * 链路层传输层：目前走 USART1（可用 CH340 做协议联调）。
 * 正式 T5a 走 USB CDC 时，把这里换成 BSP_USB_CDC_Send 即可，协议层不用改。
 */
static void link_send_uart(const uint8_t *data, uint32_t len)
{
    BSP_UART_Write((const char *)data, len);
}

/* ================= 肩关节扫掠标定开关 =================
 * APP_CALIB_MODE = 1：标定模式（只有肩关节慢速扫掠，串口打印角度）
 * APP_CALIB_MODE = 0：正常演示模式
 */
#define APP_CALIB_MODE   (0)
/* 1 = 演示用直接赋值（与验证过的简单代码一致）；0 = 用插补 */
#define APP_DEMO_STEP_MODE  (0)
#define APP_CALIB_STEP   (10)     /* 每次转多少度 */
#define APP_CALIB_MS     (1500u)  /* 每步间隔 */
/* 要标定的轴：0 底座 / 1 肩 / 2 肘 / 3 夹爪 */
#define APP_CALIB_AXIS   (1)

#if !APP_CALIB_MODE
/* ================= 演示动作序列（任务书 T2 多轴联动） =================
 * 每个位姿是四轴目标角度：底座 / 肩 / 肘 / 夹爪
 * 四轴由插补器统一规划，同起同停；角度超软限位会被自动钳位。
 */
/*
 * 演示位姿：底座 / 肩 / 肘 / 夹爪
 * 肩关节活动范围 0~70°（实测标定），中位 35°，演示时在 25~55° 之间摆动。
 */
static const int16_t app_demo_pose[][4] =
{
    {  30,  55,  90, 135 },   /* 起始：底座 30°                  */
    { 120, 120,  76, 144 },   /* 底座 30->120（90° 行程）        */
    { 120, 120,  76, 132 },   /* 夹爪闭合                        */
    {  30,  55,  90, 135 }    /* 回起点                          */
};

#define APP_DEMO_POSE_NUM   (sizeof(app_demo_pose) / sizeof(app_demo_pose[0]))
#define APP_DEMO_DWELL_MS   (800u)
#endif /* !APP_CALIB_MODE */

#if APP_CALIB_MODE
/* ================= 标定模式状态 ================= */
static int16_t  app_calib_deg  = 0;
static int16_t  app_calib_dir  = 1;
static uint32_t app_calib_tick = 0u;
#endif

#if !APP_CALIB_MODE
/* ================= 演示流程状态（非阻塞） ================= */
static uint32_t app_pose_idx  = 0u;
static uint32_t app_pose_tick = 0u;
static uint8_t  app_demo_run  = 0u;   /* 0 = 待机（回零后不动），1 = 演示中 */
#endif

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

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
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  /* ---------- T0 板级自检 ---------- */
  SelfCheck_Init();          /* 先记录复位原因，必须在清标志之前 */
  BSP_GPIO_Init();           /* LED(PC13) / 按键(PB12) */
  BSP_UART_Init();
  SelfCheck_PrintBootInfo(); /* 打印工程名/时钟/复位原因 */
  /* 舵机与插补器初始化：上电四轴停在中位 */
  SysStatus_Init();
  Servo_Init();
#if APP_CALIB_MODE
  Servo_SetCalibMode(1);   /* 标定模式：绕过软限位 */
#endif
  Interp_Init();

  /* T3：上电自动回零（慢速，约 1500 ms） */
  Homing_Init();
  Homing_Start();

  /* T4：MPU6050 初始化与静止零偏校准（未接模块时降级运行） */
  Attitude_Init();
  SelfCheck_SetLedFast(MPU6050_IsPresent() == 0);   /* MPU 未检测到则 LED 快闪 */

  /* T5a：上位机链路层初始化（传输层暂用 USART1） */
  Link_Init(link_send_uart);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* T0：LED 1 Hz 闪烁（按键功能保留但不影响演示流程） */
    (void)SelfCheck_Task();

    /* T3：回零流程推进 + 状态位同步（bit3 正在运动） */
    Homing_Task();
    SysStatus_SetMoving(Interp_IsBusy());

    /* T4：姿态采样、目标/实测对比、I2C 故障安全态 */
    Attitude_Task();

    /* 待机卸力：2 秒无动作就关闭 PWM，避免舵机长时间受力发热 */
    BSP_PWM_IdleTask();

    /* T5a：串口接收上位机帧（逐字节喂给解析器），再驱动链路层上报 */
    {
        uint8_t rx = 0u;
        while (BSP_UART_ReadByte(&rx) != 0)
        {
            Frame_ParserPush(rx, Link_OnFrame);
        }
    }
    Link_Task();

    /* T3：目标超限被钳位时打印一次（钳位事件计数） */
    static uint32_t last_clamp_count = 0u;
    if (SysStatus_GetLimitClampCount() != last_clamp_count)
    {
        last_clamp_count = SysStatus_GetLimitClampCount();
        BSP_LOG("[LIMIT] 目标超限，已钳位（累计 %lu 次）\r\n",
                (unsigned long)last_clamp_count);
    }

#if APP_CALIB_MODE
    /* ---------------- 标定模式：肩关节慢速扫掠 ---------------- */
    if ((Homing_IsHomed() != 0) && (Interp_IsBusy() == 0) &&
        ((HAL_GetTick() - app_calib_tick) >= APP_CALIB_MS))
    {
        int16_t pose[4];

        pose[0] = 90;
        pose[1] = 35;
        pose[2] = 90;
        pose[3] = 130;
        pose[APP_CALIB_AXIS] = app_calib_deg;   /* 只让指定轴动 */

        (void)Interp_MoveTo(pose);
        BSP_LOG("[CAL] axis%d = %d deg\r\n", (int)APP_CALIB_AXIS, (int)app_calib_deg);
        app_calib_tick = HAL_GetTick();
        app_calib_deg = (int16_t)(app_calib_deg + (APP_CALIB_STEP * app_calib_dir));
        if (app_calib_deg >= 180)
        {
            app_calib_deg = 180;
            app_calib_dir = -1;
        }
        if (app_calib_deg <= 0)
        {
            app_calib_deg = 0;
            app_calib_dir = 1;
        }
    }
#else
    /* 回零完成后延迟 2 秒自动进入演示（不依赖按键） */
    static uint32_t s_demo_start_ms = 0u;
    static uint8_t  s_demo_armed    = 0u;

    if ((s_demo_armed == 0u) && (Homing_IsHomed() != 0))
    {
        s_demo_armed    = 1u;
        s_demo_start_ms = HAL_GetTick();
        BSP_LOG("[MODE] 回零完成，2 秒后自动开始演示\r\n");
    }

    if ((app_demo_run == 0u) && (s_demo_armed != 0u) &&
        ((HAL_GetTick() - s_demo_start_ms) >= 2000u))
    {
        app_demo_run  = 1u;
        app_pose_tick = HAL_GetTick();
        SysStatus_SetAutoMode(1);
        BSP_LOG("[MODE] 自动：开始演示\r\n");
    }

    /* 演示：仅在自动模式下推进；上一个位姿到位后停顿 600 ms 再下一个 */
    if ((app_demo_run != 0u) && (Homing_IsHomed() != 0) && (Interp_IsBusy() == 0) &&
        (Attitude_IsFault() == 0) &&   /* T4 故障时暂停演示 */
        ((HAL_GetTick() - app_pose_tick) >= APP_DEMO_DWELL_MS))
    {
#if APP_DEMO_STEP_MODE
        /* 步进模式：四轴同时直接赋值，然后等待（与已验证的简单控制方式一致） */
        for (int i = 0; i < 4; i++)
        {
            Servo_SetAngle((servo_axis_t)i, app_demo_pose[app_pose_idx][i]);
        }
#else
        (void)Interp_MoveTo(app_demo_pose[app_pose_idx]);
#endif
        app_pose_idx  = (app_pose_idx + 1u) % APP_DEMO_POSE_NUM;
        app_pose_tick = HAL_GetTick();
    }
#endif
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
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
