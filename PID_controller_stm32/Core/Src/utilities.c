/*============================= (c) 2026 Adam Khan ============================
** File Name   :  utilities.c                                                **
** Author      :  Adam Khan                                                  **
** Created on  :  2026                                                       **
**---------------------------------------------------------------------------**
** Description : Usefull functions and variables...                          **
=============================================================================*/
/*=============================================================================
**                                 Includes                                  **
=============================================================================*/
#include "utilities.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern uint8_t g_uart2_rx_buf[2];
extern uint16_t g_setpoint;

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
void motor_send_pwm(uint16_t pwm_value) {
  static uint8_t tx_buf[4];
  tx_buf[0] = (uint8_t)(pwm_value >> 8);
  tx_buf[1] = (uint8_t)(pwm_value & 0xFF);
  tx_buf[2] = (uint8_t)(g_setpoint >> 8);
  tx_buf[3] = (uint8_t)(g_setpoint & 0xFF);
  HAL_UART_Transmit_IT(&huart1, tx_buf, 4);
}

/******************************************************************************
** Function Name  : get_angle_setpoint                                       **
** Description    : Return latest known steering setpoint                    **
** Input          : None                                                     **
** Output         : None                                                     **
** Return         : (uint16_t) : Latest known angle setpoint                 **
******************************************************************************/
uint16_t get_angle_setpoint(void) {
  /* Read buffer while RX is disarmed - no interrupt can overwrite it here */
  uint16_t sp = ((uint16_t)g_uart2_rx_buf[0] << 8) | g_uart2_rx_buf[1];
  /* Re-arm RX now that the read is complete */
  HAL_UART_Receive_IT(&huart2, g_uart2_rx_buf, 2);
  return sp;
}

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
                        uint32_t sp, uint32_t measure)
{
    float    Dt_s;
    float    error;
    float    p_term;
    float    i_term;
    float    d_term;
    float    output;

    if(control_law == NULL || Dt == 0)
    {
        return 0U;
    }

    // Convert Dt from milliseconds to seconds
    Dt_s = (float)Dt / 1000.0f;

    // Compute error with wrap-around correction
    int32_t raw_error = (int32_t)sp - (int32_t)measure;
    if(raw_error > 32768)
        raw_error -= 65536;
    else if(raw_error < -32768)
        raw_error += 65536;
    error = (float)raw_error;

    // Proportional term
    p_term = control_law->kp * error;

    // Integral term -- accumulate error over time in seconds
    control_law->integrator += error * Dt_s;

    // Anti-windup clamp
    if(control_law->integrator > control_law->integrator_max)
    {
        control_law->integrator = control_law->integrator_max;
    }
    else if(control_law->integrator < control_law->integrator_min)
    {
        control_law->integrator = control_law->integrator_min;
    }

    i_term = control_law->ki * control_law->integrator;

    // Derivative term -- rate of change of error per second
    d_term = control_law->kd
                * ((error - control_law->prev_error) / Dt_s);

    control_law->prev_error = error;

    // Sum PID terms
    output = p_term + i_term + d_term;

    // Clamp and offset: 32768 = 0V, 0 = -Vmax, 65535 = +Vmax
    if(output < -32768.0f)
    {
        return 0;
    }

    if(output > 32767.0f)
    {
        return 65535;
    }

    return (uint32_t)(output + 32768.0f);
}
