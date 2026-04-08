/*============================= (c) 2026 Adam Khan ============================
** File Name   :  utilities.h                                                **
** Author      :  Adam Khan                                                  **
** Created on  :  2026                                                       **
**---------------------------------------------------------------------------**
** Description : Usefull functions and variables...                          **
=============================================================================*/
#ifndef _UTILITIES_H_
#define _UTILITIES_H_

/*=============================================================================
**                                 Includes                                  **
=============================================================================*/
#include "main.h"
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"

/*=============================================================================
**                                  Defines                                  **
=============================================================================*/

/*=============================================================================
**                                   Types                                   **
=============================================================================*/
// PID controller handle
typedef struct
{
    float    kp;
    float    ki;
    float    kd;
    float    integrator;
    float    integrator_max;
    float    integrator_min;
    float    prev_error;
} pid_handle_t;

/*=============================================================================
**                             Public Variables                              **
=============================================================================*/
// Semaphore given through 'xSemaphoreGiveFromISR' when new angular setpoint
// is available
extern SemaphoreHandle_t ge_new_setpoint_smphr;

// Each time a new angular measurement is taken, it is posted through this
// QueueHandle_t through 'xQueueSendToBackFromISR'
extern QueueHandle_t ge_measured_values_queue;

// Contains PID controller structure, which holds all control law.
extern pid_handle_t *ge_p_pid_controller;

/*=============================================================================
**                             Public Functions                              **
=============================================================================*/
/******************************************************************************
** Function Name  : motor_send_pwm                                           **
** Description    : Send given PWM value to steering motor's ESC             **
** Input          : (uint16_t) pwm_value : 0 for 0%, 65535 for 100%          **
** Output         : None                                                     **
** Return         : None                                                     **
******************************************************************************/
void motor_send_pwm(uint16_t pwm_value);

/******************************************************************************
** Function Name  : get_angle_setpoint                                       **
** Description    : Return latest known steering setpoint                    **
** Input          : None                                                     **
** Output         : None                                                     **
** Return         : (uint16_t) : Latest known angle setpoint                 **
******************************************************************************/
uint16_t get_angle_setpoint(void);

/******************************************************************************
** Function Name  : get_pwm_output                                           **
** Description    : Steering control law. Based on a PID structure, computes **
**                : the PWM command associated to measured and desired       **
**                : angles.                                                  **
** Input          : (pid_handle_t*) control law : PID parameters and var.    **
**                : (uint32_t) Dt : Time diff. since last function call, for **
**                : I and D terms computation                                **
**                : (uint32_t) sp : Desired angle setpoint                   **
**                : (uint32_t) measure : current system angle value          **
** Output         : None                                                     **
** Return         : (uint32_t) : Output value : 0 for 0%, (2^32 - 1) for 100%**
******************************************************************************/
uint32_t get_pwm_output(pid_handle_t *control_law, uint32_t Dt,
                        uint32_t sp, uint32_t measure);

#endif /* _UTILITIES_H_ */
