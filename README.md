# DC Motor PID - Hardware-in-the-Loop

A hardware-in-the-loop (HIL) PID position controller for a simulated DC motor, split across two boards:

- **STM32F446RE** - runs the PID controller under FreeRTOS
- **Xilinx Zedboard** - runs a bare-metal discrete DC motor plant model (Vitis) with real-time VGA strip-chart display of position, speed, and error

The two boards communicate over UART. The STM32 closes the loop: it receives encoder position from the Zedboard, computes a voltage command via PID, and sends it back alongside the current setpoint. A PC provides the position setpoint to the STM32 over a separate UART link.

---

## System Diagram

```
  PC (serial terminal)
        |
        | USART2 - 115200 baud
        | setpoint (2 bytes, big-endian)
        v
+------------------+
|   STM32F446RE    |  FreeRTOS PID controller
+------------------+
        |  ^
        |  |  UART0 - 115200 baud
        |  |  TX: voltage command + setpoint (4 bytes, big-endian)
        |  |  RX: encoder position (2 bytes, big-endian, every 2 ms)
        v  |
+------------------+
|    Zedboard      |  Bare-metal DC motor plant model (Vitis)
+------------------+
```

---

## Repository Structure

```
Motor_Control/
├── README.md                        ← this file
├── PID_controller_stm32/            ← STM32 FreeRTOS PID controller
│   ├── README.md
│   └── Core/
│       ├── Inc/
│       │   ├── steering_command.h
│       │   └── utilities.h
│       └── Src/
│           ├── main.c
│           ├── steering_command.c
│           └── utilities.c
└── Zedboard_motor_model/            ← Zedboard DC motor plant (Vitis)
    ├── README.md
    ├── motor.xsa                    ← exported Vivado hardware description
    └── vitis/workspace/motor_model_app/src/
        └── main.c
```

---

## UART Protocol

All transfers are big-endian (MSB first), at 115200 baud, 8N1.

| Link | Direction | Bytes | Content | Encoding |
|------|-----------|-------|---------|----------|
| STM32 USART1 ↔ Zedboard UART0 | STM32 → Zedboard | 4 | Bytes 0-1: voltage command, Bytes 2-3: setpoint | 0 = −Vmax, 32768 = 0 V, 65535 = +Vmax |
| STM32 USART1 ↔ Zedboard UART0 | Zedboard → STM32 | 2 | Encoder position | 0 – 65535 counts |
| STM32 USART2 ↔ PC | PC → STM32 | 2 | Angle setpoint | 0 – 65535 counts |

---

## Sub-project READMEs

- [STM32 PID Controller](PID_controller_stm32/README.md) - FreeRTOS task design, UART interrupt setup, PID implementation
- [Zedboard Motor Model](Zedboard_motor_model/README.md) - plant model, timer ISR, UART handler

---

## Author

Adam Khan - 2026
