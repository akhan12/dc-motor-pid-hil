# DC Motor Position Control System

A closed-loop PID position controller split across two boards:

- **STM32F446RE** - runs the PID controller under FreeRTOS
- **Xilinx Zedboard** - simulates a DC motor plant model in software (Vitis/bare-metal)

The two boards communicate over UART. The STM32 closes the loop: it receives encoder position from the Zedboard, computes a voltage command via PID, and sends it back. A PC provides the position setpoint to the STM32 over a separate UART link.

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
        |  |  TX: voltage command (2 bytes, big-endian)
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

All transfers are 2 bytes, big-endian (MSB first), at 115200 baud, 8N1.

| Link | Direction | Content | Encoding |
|------|-----------|---------|----------|
| STM32 USART1 ↔ Zedboard UART0 | STM32 → Zedboard | Voltage command | 0 = −Vmax, 32768 = 0 V, 65535 = +Vmax |
| STM32 USART1 ↔ Zedboard UART0 | Zedboard → STM32 | Encoder position | 0 – 65535 counts |
| STM32 USART2 ↔ PC | PC → STM32 | Angle setpoint | 0 – 65535 counts |

---

## Sub-project READMEs

- [STM32 PID Controller](PID_controller_stm32/README.md) - FreeRTOS task design, UART interrupt setup, PID implementation
- [Zedboard Motor Model](Zedboard_motor_model/README.md) - plant model, timer ISR, UART handler

---

## Author

Adam Khan - 2026
