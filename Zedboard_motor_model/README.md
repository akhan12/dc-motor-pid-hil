# Zedboard DC Motor Plant Model

A bare-metal Vitis application running on the Xilinx Zedboard (Zynq-7000). It simulates a DC motor position plant in software and acts as the controlled process in the wider [motor control system](../README.md).

---

## What It Does

- A **TTC0 timer ISR** fires every 1 ms and sets a deferred processing flag.
- The **main loop** checks that flag each iteration and steps the discrete motor model forward by one sample.
- Every 2 ms the simulated encoder position is sent to the STM32 over UART0.
- The STM32 replies with a voltage command; the UART0 interrupt handler receives it and updates the plant input.
- Every 100 ms a decimated debug log is sent to the PC over UART1 (`xil_printf`) via the Zedboard's USB-UART bridge, where motor data can be captured and plotted in MATLAB.

---

## Motor Plant Model

The continuous-time DC motor position transfer function is discretised at Ts = 1 ms using a zero-order hold (ZOH):

```
Continuous:   P(s) = K / ( s · ((Js + b)(Ls + R) + K²) )

Discrete:     P(z) = 0.0010389(z + 0.9831) / ((z - 1)(z - 0.9425))
```

Implemented as a difference equation in the main loop:

```c
y[k] = 1.9425·y[k-1] - 0.9425·y[k-2] + 0.0010389·u[k-1] + 0.0010212·u[k-2]
```

| Parameter | Value |
|-----------|-------|
| Inertia J | 3.2284 × 10⁻⁶ kg·m² |
| Damping b | 3.5077 × 10⁻⁶ N·m·s |
| Back-EMF / torque constant K | 0.0274 |
| Armature resistance R | 4 Ω |
| Armature inductance L | 2.75 × 10⁻⁶ H |
| Supply voltage Vmax | 12 V |
| Encoder scale | 10430.4 counts/rad (= 65535 / 2π) |
| Sample rate | 1 kHz (Ts = 1 ms) |

Motor parameters and the discretisation are taken from the CTMS reference:
> [CTMS - Motor Position: Digital Control](https://ctms.engin.umich.edu/CTMS/?example=MotorPosition&section=ControlDigital)

The PID gains used on the STM32 side were tuned in MATLAB against this model.

---

## Hardware & Peripherals

| Peripheral | Purpose |
|------------|---------|
| TTC0 (1 kHz interval) | Plant sample clock - sets `g_tick_pending` flag each ms |
| UART0 (MIO14/15) | STM32 link - RX: voltage command, TX: encoder position |
| UART1 (MIO48/49) | PC debug terminal via `xil_printf` (USB-UART bridge) |
| GIC (ARM SCU GIC) | Routes TTC0 and UART0 interrupts to the Cortex-A9 |

---

## UART Protocol

Both directions use 2 bytes, big-endian, 115200 baud, 8N1.

| Direction | Content | Rate |
|-----------|---------|------|
| Zedboard → STM32 | Encoder position (uint16) | Every 2 ms |
| STM32 → Zedboard | Voltage command (uint16): 0 = −Vmax, 32768 = 0 V, 65535 = +Vmax | On demand |

A receive timeout of 8 character-times is configured on UART0 so that short 2-byte frames are not left stuck in the hardware FIFO.

---

## Hardware Description (XSA)

`motor.xsa` is the Vivado-exported hardware description for this project. It contains the bitstream and address map for the custom FPGA design, which includes:

- **VGA_DMA_STATIC** - a custom AXI DMA-based VGA controller (720p). This is included for a planned extension to plot motor data directly to a monitor using graph APIs built on top of the driver, eliminating the need for MATLAB. This feature is not yet implemented.

The `vga_dma_static_core` driver files are carried alongside the motor model source in anticipation of this work.

---

## Recreating the Vitis Project

The Vitis workspace can be regenerated from source using XSCT:

```
# From the XSCT console or batch mode:
xsct vitis/create_vitis_project.tcl

# Skip platform creation if it already exists in the workspace:
xsct vitis/create_vitis_project.tcl --skip-platform
```

The script:
1. Creates the `motor_platform` hardware platform from `motor.xsa`
2. Creates the `motor_model_app` application project
3. Builds all projects

Sources in `vitis/workspace/motor_model_app/src/` are tracked in git and will be picked up automatically after project creation.

To remove all Vitis-generated artifacts while preserving tracked source files:

```
# From tclsh or XSCT:
tclsh vitis/clean_vitis.tcl
```

The clean script removes `.metadata`, the generated platform BSP, the system project, IDE logs, and all build artefacts inside the app project folder - everything except `src/`.

---

## Project Structure

```
Zedboard_motor_model/
├── motor.xsa                                   ← Vivado exported hardware + bitstream
└── vitis/workspace/motor_model_app/src/
    ├── main.c                                  ← plant model, timer ISR, UART handler
    ├── drv/
    │   ├── vga_dma_static_core.cpp             ← VGA DMA driver (planned extension)
    │   └── vga_dma_static_core.h
    └── include/
        ├── chu_io_map.h                        ← AXI peripheral address map
        └── chu_io_rw.h
```

---

## Author

Adam Khan - 2026
