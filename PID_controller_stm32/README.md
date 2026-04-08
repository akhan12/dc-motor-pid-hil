# PID Motor Position Controller - STM32F446RE

A FreeRTOS-based PID position controller running on an STM32F446RE (Nucleo-64). It is one half of a two-board motor control system: a Xilinx Zedboard runs a Vitis project that simulates a DC motor model, and this STM32 project closes the control loop around it.

---

## System Overview

```
  PC (serial terminal)
        |
        | USART2 - 115200 baud
        | setpoint (2 bytes, big-endian)
        v
  +-----------------+
  |   STM32F446RE   |
  |   PID Controller|
  +-----------------+
        |  ^
        |  | USART1 - 115200 baud
        |  | encoder position (2 bytes, big-endian)
        v  |
  +-----------------+
  |    Zedboard     |
  |  DC Motor Model |
  |  (Vitis/FPGA)   |
  +-----------------+
```

- The **PC** sends a 2-byte desired position setpoint to the STM32 over USART2.
- The **Zedboard** simulates a DC motor and sends back the current encoder position (2 bytes) over USART1.
- The **STM32** runs a PID controller, computes a voltage command, and sends it back to the Zedboard over USART1 as a scaled 16-bit value.

---

## Hardware

| Component | Detail |
|-----------|--------|
| MCU | STM32F446RET6 (Nucleo-64) |
| USART1 | Zedboard link - RX: encoder position, TX: voltage command |
| USART2 | PC link - RX: angle setpoint |
| Baud rate | 115200, 8N1, no flow control |
| Clock | HSI PLL → 86 MHz system clock |

---

## UART Protocol

All transfers are 2 bytes, big-endian (MSB first).

| Channel | Direction | Meaning | Range |
|---------|-----------|---------|-------|
| USART1 RX | Zedboard → STM32 | Encoder position | 0 – 65535 |
| USART1 TX | STM32 → Zedboard | Voltage command | 0 = −Vmax, 32768 = 0 V, 65535 = +Vmax |
| USART2 RX | PC → STM32 | Angle setpoint | 0 – 65535 |

All UART transfers are **interrupt-driven** (`HAL_UART_Receive_IT` / `HAL_UART_Transmit_IT`). The RX complete callback (`HAL_UART_RxCpltCallback`) posts data directly into FreeRTOS primitives using ISR-safe APIs and re-arms the receiver.

---

## FreeRTOS Setup

### RTOS Objects

| Object | Type | Purpose |
|--------|------|---------|
| `ge_new_setpoint_smphr` | Binary semaphore | Given by USART2 ISR when a new setpoint arrives; taken by `sc_task_1` |
| `ge_measured_values_queue` | Queue (depth 7, `uint32_t`) | USART1 ISR posts encoder readings; `sc_task_2` drains it each period. Depth 7 is chosen because the Zedboard sends encoder updates every 2 ms and the control period is 10 ms - up to 5 samples can arrive per cycle, with 2 slots of headroom |

### Tasks

#### `sc_task_1` - Setpoint receiver
- Priority: 1 | Stack: 128 words
- Blocks indefinitely on `ge_new_setpoint_smphr`.
- When unblocked by the USART2 ISR, reads the 2-byte RX buffer via `get_angle_setpoint()`, which also re-arms the USART2 receiver.
- Writes the result to the shared `g_setpoint` variable read by `sc_task_2`.

#### `sc_task_2` - PID control loop
- Priority: 1 | Stack: 128 words
- Blocks until the first encoder measurement is available, then enters a fixed 10 ms period loop using `vTaskDelayUntil`.
- Each period:
  1. Drains the encoder queue, keeping the latest value.
  2. Reads the current setpoint.
  3. Calls `get_pwm_output()` to run the PID computation.
  4. Sends the result to the Zedboard via `motor_send_pwm()`.

> **Design note:** the queue is fully drained each cycle and only the latest encoder value is used for control. The Zedboard sends encoder updates every 2 ms against a 10 ms control period, so up to 5 samples arrive per cycle. Yhe depth-7 queue provides enough headroom to absorb these without dropping samples. In a more complete implementation this queue could also feed a dedicated logging task; consuming each entry to record timestamped encoder data.

### Interrupt → Task signalling

```
USART1 RX ISR  →  xQueueSendToBackFromISR  →  ge_measured_values_queue  →  sc_task_2
USART2 RX ISR  →  xSemaphoreGiveFromISR    →  ge_new_setpoint_smphr     →  sc_task_1
```

`portYIELD_FROM_ISR` is called at the end of every ISR callback so FreeRTOS can immediately context-switch to a newly unblocked task if it has higher priority than whatever was running.

---

## PID Controller

The controller is implemented in `get_pwm_output()` ([Core/Src/utilities.c](Core/Src/utilities.c)) using a **forward Euler** discretisation of a continuous-time PID design.

The DC motor model and parameters are taken from the CTMS reference below. The model was imported into MATLAB and the PID gains were tuned there before being hardcoded into the controller.
> [CTMS - Motor Position: PID Controller Design](https://ctms.engin.umich.edu/CTMS/?example=MotorPosition&section=ControlPID)

| Parameter | Value |
|-----------|-------|
| Kp | 0.027516 |
| Ki | 0.0049955 |
| Kd | 0.00013745 |
| Integrator clamp | [−1.0, +1.0] |
| Control period | 10 ms |

**Anti-windup:** the integrator is clamped to `[integrator_min, integrator_max]` every cycle.

**Output mapping:** the float PID output is offset by 32768 and clamped to `[0, 65535]` before being sent as a 16-bit value, where 32768 represents zero voltage.

---

## Project Structure

```
Core/
├── Inc/
│   ├── steering_command.h   - RTOS task declarations and shared handles
│   └── utilities.h          - PID struct, public function prototypes
└── Src/
    ├── main.c               - Peripheral init, UART RX callback, scheduler start
    ├── steering_command.c   - FreeRTOS tasks and RTOS object creation
    └── utilities.c          - PID computation, UART send/receive helpers
```

---

## Author

Adam Khan - 2026
