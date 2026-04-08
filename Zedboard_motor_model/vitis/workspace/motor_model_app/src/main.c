/******************************************************************************
* @file     xuartps_intr_example.c
* @brief    Zedboard motor plant stub.
*
*  UART0 (MIO14/15) <-> STM32 USART1:
*    RX: 2-byte duty cycle from STM32 (big-endian uint16)
*    TX: 2-byte encoder position to STM32 (big-endian uint16)
*
*  UART1 (MIO48/49) -> PC terminal:
*    TX: periodic debug log at decimated rate (xil_printf)
*
*  TTC0 timer: periodic ISR at plant sample rate (1ms).
*    Motor model not yet implemented  stub only.
******************************************************************************/

/***************************** Include Files **********************************/
#include "xparameters.h"
#include "xuartps.h"
#include "xttcps.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xil_printf.h"
#include <math.h>
#include "xil_mmu.h"
#include "chu_io_map.h"
#include "vga_dma_static_core.h"
#include "graph.h"

/************************** Constant Definitions ******************************/

/* UART0  STM32 link */
#define UART_STM_DEVICE_ID      XPAR_XUARTPS_0_DEVICE_ID
#define UART_STM_INTR_ID        XPAR_XUARTPS_0_INTR


/* TTC0  plant model timer */
#define TTC_DEVICE_ID           XPAR_XTTCPS_0_DEVICE_ID
#define TTC_INTR_ID             XPAR_XTTCPS_0_INTR
#define TTC_FREQ_HZ             1000U   /* 1ms plant sample rate */

/* GIC */
#define GIC_DEVICE_ID           XPAR_SCUGIC_SINGLE_DEVICE_ID

/* UART baud rate  must match STM32 */
#define BAUD_RATE               115200U

/* Log decimation: send PC log every N plant ticks (100ms at 1kHz) */
#define LOG_DECIMATION          100U

/* DC motor position plant model - discrete z-domain, Ts=0.001s (ZOH)
 * Reference: https://ctms.engin.umich.edu/CTMS/?example=MotorPosition&section=ControlDigital
 *
 * Continuous TF: P(s) = K / (s((Js+b)(Ls+R)+K^2))
 * Discrete TF:   P(z) = 0.0010389(z+0.9831) / ((z-1)(z-0.9425))
 *
 * Difference equation:
 * y[k] = 1.9425*y[k-1] - 0.9425*y[k-2] + 0.0010389*u[k-1] + 0.0010212*u[k-2]
 *
 * Parameters: J=3.2284e-6, b=3.5077e-6, K=0.0274, R=4, L=2.75e-6             */
#define MOTOR_V_MAX             12.0f       /* supply voltage (V)        */
#define MOTOR_ENC_SCALE         10430.4f    /* rad -> counts (65535/2pi) */

/************************** Variable Definitions ******************************/

static XUartPs  UartStm;            /* UART0 instance - STM32 link    */
static XTtcPs   Timer;              /* TTC0 instance - plant timer    */
static XScuGic  Gic;                /* GIC instance                      */

/* UART0 RX buffer: 2 bytes duty cycle + 2 bytes setpoint */
static volatile u8  g_uart_stm_rx_buf[4];

/* Latest duty cycle received from STM32 (0-65535) */
static volatile u16 g_duty_cycle = 32768;

/* Latest setpoint received from STM32 (0-65535) */
static volatile u16 g_setpoint = 0;

/* Simulated 16-bit absolute encoder position updated by timer ISR */
static volatile u16 g_encoder_pos = 0;

/* Plant timer tick counter used for log decimation */
static volatile u32 g_plant_tick = 0;

/* DPC flag - set by timer callback, cleared by main loop */
static volatile u8 g_tick_pending = 0;

/* Motor plant state variables - previous two samples */
static float g_y1      = 0.0f;   /* y[k-1] position (rad) */
static float g_y2      = 0.0f;   /* y[k-2] position (rad) */
static float g_u1      = 0.0f;   /* u[k-1] voltage (V)    */
static float g_u2      = 0.0f;   /* u[k-2] voltage (V)    */
static float g_voltage = 0.0f;   /* current input voltage  */
static float g_y       = 0.0f;   /* current output (rad)   */

/************************** Function Prototypes *******************************/

static int  SetupGic(XScuGic *GicPtr);
static int  SetupUartStm(XUartPs *UartPtr, XScuGic *GicPtr);
static int  SetupTimer(XTtcPs *TimerPtr, XScuGic *GicPtr);

static void UartStmHandler(void *CallBackRef, u32 Event, unsigned int EventData);
static void TimerCallback(void *CallBackRef, u32 StatusEvent);

/******************************************************************************/

int main(void)
{
    int Status;
    uint32_t i;
    volatile int d;
    vga_dma_t vga;

    /* -------------------------------------------------------------------
     * Mark frame buffer region as strongly-ordered (non-cacheable,
     * non-bufferable) so CPU writes bypass the D-cache and are
     * immediately visible to the DMA engine on HP0.
     * One Xil_SetTlbAttributes call covers one 1 MB page; the frame
     * buffer is ~3.52 MB so cover 4 consecutive 1 MB pages.
     * ------------------------------------------------------------------- */
    for (i = 0; i < 4; i++)
        Xil_SetTlbAttributes(VGA_DMA_STATIC_FB_BASE + i * 0x100000u, 0xC02u);

    /* Initialise VGA driver */
    vga_dma_init(&vga, VGA_DMA_STATIC_CFG_BASE, VGA_DMA_STATIC_FB_BASE);

    /* DMA mode - fill frame buffer before enabling so first frame is valid */
    vga_dma_fill(&vga, COLOR_GRAY);
    vga_dma_enable(&vga);

    /* Initialise graph overlay */
    graph_init(&vga);

    /* Fall back to red test pattern if AXI error detected */
    if (vga_dma_error(&vga))
        vga_dma_enable_test_pattern(&vga, VGA_DMA_TP_RED);

    xil_printf("Motor plant stub starting\r\n");

    Status = SetupGic(&Gic);
    if (Status != XST_SUCCESS) {
        xil_printf("GIC init failed\r\n");
        return XST_FAILURE;
    }

    Status = SetupUartStm(&UartStm, &Gic);
    if (Status != XST_SUCCESS) {
        xil_printf("UART STM init failed\r\n");
        return XST_FAILURE;
    }

    Status = SetupTimer(&Timer, &Gic);
    if (Status != XST_SUCCESS) {
        xil_printf("Timer init failed\r\n");
        return XST_FAILURE;
    }

    /* Arm first RX for 4-byte frame from STM32 (2 duty cycle + 2 setpoint) */
    XUartPs_Recv(&UartStm, (u8 *)g_uart_stm_rx_buf, 4);

    xil_printf("Running. Waiting for STM32...\r\n");

    float y_prev = 0;

    while (1) {
        if (g_tick_pending) {
            g_tick_pending = 0;

            g_plant_tick++;

            /* DC motor position plant - discrete difference equation, Ts=1ms
             * y[k] = 1.9425*y[k-1] - 0.9425*y[k-2]
             *        + 0.0010389*u[k-1] + 0.0010212*u[k-2]       */
            /* 32768 = 0V, 0 = -Vmax, 65535 = +Vmax */
            g_voltage = (((float)g_duty_cycle - 32768.0f) / 32768.0f) * MOTOR_V_MAX;
            y_prev  = g_y1;   /* y[k-1] before shift, for speed */
            g_y = 1.9425f * g_y1 - 0.9425f * g_y2
                  + 0.0010389f * g_u1 + 0.0010212f * g_u2;

            /* State variables stay unbounded - wrapping before feedback
             * would inject a discontinuity into the difference equation
             * every rollover and corrupt the plant dynamics. */
            g_y2 = g_y1;
            g_y1 = g_y;
            g_u2 = g_u1;
            g_u1 = g_voltage;

            /* Wrap only for encoder output so the STM32 sees [0, 65535] */
            {
                float y_wrapped = fmodf(g_y, 6.2831853f);
                if (y_wrapped < 0.0f) y_wrapped += 6.2831853f;
                g_encoder_pos = (u16)(y_wrapped * MOTOR_ENC_SCALE);
            }

            /* Send encoder position to STM32 every 2ms (every other tick) */
            if ((g_plant_tick % 2) == 0) {
                u8 tx_buf[2];
                tx_buf[0] = (u8)(g_encoder_pos >> 8);
                tx_buf[1] = (u8)(g_encoder_pos & 0xFF);
                XUartPs_Send(&UartStm, tx_buf, 2);
            }

            /* Update strip-chart graphs every 500 ms (500 ticks)
             * giving 400 * 0.5s = 200s total time window */
            if ((g_plant_tick % 20) == 0) {
                float y_wrapped = fmodf(g_y, 6.2831853f);
                float speed     = (g_y - y_prev) / 0.001f;   /* rad/s, unbounded - no rollover spike */
                float err       = (float)g_setpoint - (float)g_encoder_pos;
                if (y_wrapped < 0.0f) y_wrapped += 6.2831853f;
                graph_update(&vga, y_wrapped, speed, err);
            }

            /* Decimated PC log speed in mrad/s (xil_printf has no %f) */
            if ((g_plant_tick % LOG_DECIMATION) == 0) {
                int speed_mrad = (int)(((g_y - y_prev) / 0.001f) * 1000.0f);
                xil_printf("tick=%lu duty=%u enc=%u spd=%d\r\n",
                           g_plant_tick, g_duty_cycle, g_encoder_pos, speed_mrad);
            }
        }
    }

    return XST_SUCCESS;
}

/******************************************************************************/
/**
* @brief  Timer status handler - called from XTtcPs_InterruptHandler.
*         Sets DPC flag for main loop to process.
*/
static void TimerCallback(void *CallBackRef, u32 StatusEvent)
{
    if (StatusEvent & XTTCPS_IXR_INTERVAL_MASK) {
        g_tick_pending = 1;
    }
}

/******************************************************************************/
/**
* @brief  UART0 interrupt handler  called when duty cycle bytes arrive
*         from STM32.
*/
static void UartStmHandler(void *CallBackRef, u32 Event, unsigned int EventData)
{
    if (Event == XUARTPS_EVENT_RECV_DATA || Event == XUARTPS_EVENT_RECV_TOUT) {
        if (EventData == 4) {
            /* Reconstruct 16-bit duty cycle (bytes 0-1, big-endian) */
            g_duty_cycle = ((u16)g_uart_stm_rx_buf[0] << 8)
                           | g_uart_stm_rx_buf[1];
            /* Reconstruct 16-bit setpoint (bytes 2-3, big-endian) */
            g_setpoint   = ((u16)g_uart_stm_rx_buf[2] << 8)
                           | g_uart_stm_rx_buf[3];
        }
        /* Re-arm RX for next 4-byte frame */
        XUartPs_Recv(&UartStm, (u8 *)g_uart_stm_rx_buf, 4);
    }
}

/******************************************************************************/
/**
* @brief  Initialise the GIC and enable exceptions.
*/
static int SetupGic(XScuGic *GicPtr)
{
    XScuGic_Config *GicConfig;
    int Status;

    GicConfig = XScuGic_LookupConfig(GIC_DEVICE_ID);
    if (NULL == GicConfig) {
        return XST_FAILURE;
    }

    Status = XScuGic_CfgInitialize(GicPtr, GicConfig, GicConfig->CpuBaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                                 (Xil_ExceptionHandler)XScuGic_InterruptHandler,
                                 GicPtr);
    Xil_ExceptionEnable();

    return XST_SUCCESS;
}

/******************************************************************************/
/**
* @brief  Initialise UART0 (STM32 link) in interrupt mode at 115200 baud.
*/
static int SetupUartStm(XUartPs *UartPtr, XScuGic *GicPtr)
{
    XUartPs_Config *Config;
    int Status;
    u32 IntrMask;

    Config = XUartPs_LookupConfig(UART_STM_DEVICE_ID);
    if (NULL == Config) {
        return XST_FAILURE;
    }

    Status = XUartPs_CfgInitialize(UartPtr, Config, Config->BaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XUartPs_SetBaudRate(UartPtr, BAUD_RATE);
    XUartPs_SetOperMode(UartPtr, XUARTPS_OPER_MODE_NORMAL);

    /* Timeout after 8 char-times so short frames aren't stuck in the FIFO */
    XUartPs_SetRecvTimeout(UartPtr, 8);

    XUartPs_SetHandler(UartPtr, (XUartPs_Handler)UartStmHandler, UartPtr);

    IntrMask = XUARTPS_IXR_RXOVR | XUARTPS_IXR_RXFULL |
               XUARTPS_IXR_TOUT  | XUARTPS_IXR_TXEMPTY;
    XUartPs_SetInterruptMask(UartPtr, IntrMask);

    Status = XScuGic_Connect(GicPtr, UART_STM_INTR_ID,
                             (Xil_ExceptionHandler)XUartPs_InterruptHandler,
                             UartPtr);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XScuGic_Enable(GicPtr, UART_STM_INTR_ID);

    return XST_SUCCESS;
}

/******************************************************************************/
/**
* @brief  Initialise TTC0 as a periodic interval timer at TTC_FREQ_HZ.
*/
static int SetupTimer(XTtcPs *TimerPtr, XScuGic *GicPtr)
{
    XTtcPs_Config *Config;
    int Status;
    XInterval Interval;
    u8 Prescaler;

    Config = XTtcPs_LookupConfig(TTC_DEVICE_ID);
    if (NULL == Config) {
        return XST_FAILURE;
    }

    Status = XTtcPs_CfgInitialize(TimerPtr, Config, Config->BaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XTtcPs_SetOptions(TimerPtr, XTTCPS_OPTION_INTERVAL_MODE |
                                XTTCPS_OPTION_WAVE_DISABLE);

    /* Calculate interval and prescaler for desired frequency */
    XTtcPs_CalcIntervalFromFreq(TimerPtr, TTC_FREQ_HZ, &Interval, &Prescaler);
    XTtcPs_SetInterval(TimerPtr, Interval);
    XTtcPs_SetPrescaler(TimerPtr, Prescaler);

    XTtcPs_EnableInterrupts(TimerPtr, XTTCPS_IXR_INTERVAL_MASK);

    Status = XScuGic_Connect(GicPtr, TTC_INTR_ID,
                             (Xil_ExceptionHandler)XTtcPs_InterruptHandler,
                             TimerPtr);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }


    XTtcPs_SetStatusHandler(TimerPtr, TimerPtr,
                            (XTtcPs_StatusHandler)TimerCallback);


    XScuGic_Enable(GicPtr, TTC_INTR_ID);

    XTtcPs_Start(TimerPtr);

    return XST_SUCCESS;
}
