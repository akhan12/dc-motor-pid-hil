/*============================= (c) 2026 Adam Khan ============================
** File Name   :  steering_command.c                                         **
** Author      :  Adam Khan                                                  **
** Created on  :  2026                                                       **
**---------------------------------------------------------------------------**
** Description : Manage steering wheel control                               **
=============================================================================*/
/*=============================================================================
**                                 Includes                                  **
=============================================================================*/
#include "steering_command.h"
#include "utilities.h"
 
/*=============================================================================
**                               Local Defines                               **
=============================================================================*/
// Tasks properties
#define SC_TASK_STACK_SIZE          128
#define SC_TASK_PRIORITY            1
 
// Control loop period in ms
#define SC_CONTROL_PERIOD_MS        10U
 
/*=============================================================================
**                                  Macros                                   **
=============================================================================*/

/*=============================================================================
**                             Public Variables                              **
=============================================================================*/
SemaphoreHandle_t ge_new_setpoint_smphr = NULL;
 
QueueHandle_t  ge_measured_values_queue = NULL;
 
/* PID gains from continuous-time design - forward Euler, no gain transformation needed
 * Reference: https://ctms.engin.umich.edu/CTMS/?example=MotorPosition&section=ControlPID */
pid_handle_t   ge_pid_controller        = {0.027516f, 0.0049955f, 0.00013745f, 0.0f, 1.0f, -1.0f, 0.0f};
pid_handle_t  *ge_p_pid_controller      = &ge_pid_controller;
 
/*=============================================================================
**                             Global Variables                              **
=============================================================================*/
static volatile uint16_t g_setpoint = 0U;
 
/*=============================================================================
**                       Private Functions Prototypes                        **
=============================================================================*/
static void sc_task_1(void *pvParameters);
static void sc_task_2(void *pvParameters);
 
/*=============================================================================
**                             Public Functions                              **
=============================================================================*/
/******************************************************************************
** Function Name  : sc_init_task                                             **
** Description    : Launched at startup. Init the Task                       **
** Input          : None                                                     **
** Output         : None                                                     **
** Return         : None                                                     **
******************************************************************************/
void sc_init_task(void)
{
    ge_new_setpoint_smphr = xSemaphoreCreateBinary();
    configASSERT(ge_new_setpoint_smphr != NULL);
 
    ge_measured_values_queue = xQueueCreate(7, sizeof(uint32_t));
    configASSERT(ge_measured_values_queue != NULL);
 
    // Create tasks
    xTaskCreate(sc_task_1, "sc_task_1", SC_TASK_STACK_SIZE, NULL, SC_TASK_PRIORITY,
                NULL);
    xTaskCreate(sc_task_2, "sc_task_2", SC_TASK_STACK_SIZE, NULL, SC_TASK_PRIORITY,
                NULL);
}
 
/*=============================================================================
**                             Private Functions                             **
=============================================================================*/
/******************************************************************************
** Function Name  : sc_task_1                                                **
** Description    : Task which manages steering wheel control                **
** Input          : None                                                     **
** Output         : None                                                     **
** Return         : None                                                     **
******************************************************************************/
static void sc_task_1(void *pvParameters)
{
    (void)pvParameters;
 
    // Infinite loop
    while(1)
    {
        // Block until setpoint ISR signals new value is available
        if(xSemaphoreTake(ge_new_setpoint_smphr, portMAX_DELAY) == pdTRUE)
        {
            g_setpoint = get_angle_setpoint();
        }
    }
}
 
/******************************************************************************
** Function Name  : sc_task_2                                                **
** Description    : Task which manages steering wheel control                **
** Input          : None                                                     **
** Output         : None                                                     **
** Return         : None                                                     **
******************************************************************************/
static void sc_task_2(void *pvParameters)
{
    (void)pvParameters;
 
    TickType_t       last_wake_time;
    const TickType_t period         = pdMS_TO_TICKS(SC_CONTROL_PERIOD_MS);
    uint32_t         measure        = 0U;
    uint32_t         latest_measure = 0U;
    uint32_t         pwm_output     = 0U;
    uint16_t         sp             = 0U;

    // block until first valid measurement arrives before starting control loop
    // no point running PID with no encoder feedback
    xQueueReceive(ge_measured_values_queue, &latest_measure, portMAX_DELAY);
 
    last_wake_time = xTaskGetTickCount();
 
    // Infinite loop
    while(1)
    {
        // Fixed period -- execution time absorbed, no drift
        vTaskDelayUntil(&last_wake_time, period);
 
        // Drain encoder queue and keep latest value
        while(xQueueReceive(ge_measured_values_queue,
                            &measure, 0) == pdTRUE)
        {
            latest_measure = measure;
        }
 
        // Read latest setpoint
        sp = g_setpoint;
 
        // Run PID calculation
        pwm_output = get_pwm_output(ge_p_pid_controller,
                                    (uint32_t)SC_CONTROL_PERIOD_MS,
                                    (uint32_t)sp,
                                    latest_measure);
 
        // Scale 32-bit PID output to 16-bit ESC range and send
        motor_send_pwm((uint16_t)pwm_output);
    }
}