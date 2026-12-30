# STM32F407 Electronic Lock

A multi-stage embedded security lock implemented on **STM32F407VGTX** using **STM32CubeIDE** and **HAL**. The system combines finite-state machine logic (`lock_fsm`), keypad and button inputs, rhythm verification, SHA-256 hashing, persistent storage, and visual/audio feedback.

## Features
- **Multi-stage authentication** managed via a dedicated Finite State Machine (`lock_fsm.c`).
- **Multiple input methods**: matrix/calculator keypad (`keypad.c`), tactile buttons/switches (`buttons.c`), and button rhythm/timing check (`rhythm.c`).
- **Security**: SHA-256 password hashing (`sha256.c`) and persistent storage handling (`storage.c`).
- **User feedback**: character LCD display output (`display.c`), buzzer audio signals (`buzzer.c`), and status LEDs (`leds.c`).
- **Logging**: event logging support (`log.h`).

## Hardware
- **MCU:** STM32F407VGTX
- **Peripherals:** Keypad, pushbuttons/switches, LCD display, buzzer, LEDs
- **Debugger:** ST-LINK

## Project Structure
```text
ElectronicLock/
├── Core/
│   ├── Inc/              # Header files (config, drivers, FSM, SHA-256, storage)
│   ├── Src/              # Source files (main, lock_fsm, keypad, buttons, rhythm, etc.)
│   └── Startup/          # Startup assembly code
├── Drivers/              # CMSIS and STM32F4xx HAL drivers
├── ElectronicLock.ioc    # STM32CubeMX pinout & peripheral configuration
├── STM32F407VGTX_FLASH.ld
└── STM32F407VGTX_RAM.ld