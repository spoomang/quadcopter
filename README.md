# quadcopter

Bare-metal (register-level, no HAL) firmware for the **STM32F411RE** (NUCLEO-F411RE), built with CMake for the **STM32Cube for VS Code** extension.

Ported from the STM32CubeIDE project `7_interupt` (EXTI, USART1/USART2 interrupts, SysTick, ADC, TIM, ESP8266 over UART).

## Project layout

```
.
├── CMakeLists.txt              # sources, include paths, defines, post-build (.hex/.bin)
├── CMakePresets.json           # Debug / Release presets (Ninja)
├── cmake/gcc-arm-none-eabi.cmake   # toolchain file: Cortex-M4 + FPU flags, linker script
├── STM32F411RETX_FLASH.ld      # linker script (used)
├── STM32F411RETX_RAM.ld        # alternate RAM-only linker script (unused)
├── Startup/startup_stm32f411retx.s
├── Src/                        # application + drivers (main.c, uart.c, exti.c, ...)
├── Inc/
├── Drivers/CMSIS/              # CMSIS core + STM32F4 device headers (from STM32Cube_FW_F4_V1.28.0)
└── .vscode/                    # launch (debug), tasks (build/flash), settings
```

Build output goes to `build/<Preset>/`: `quadcopter.elf`, `quadcopter.hex`, `quadcopter.bin`, `quadcopter.map`.

## Prerequisites

- VS Code with the **STM32Cube for VS Code** extension (`stmicroelectronics.stm32-vscode-extension`) plus CMake Tools.
  The extension installs its own `cmake`, `ninja`, GCC toolchain, ST-Link GDB server and STM32CubeProgrammer.
- A NUCLEO-F411RE (or any STM32F411RE board) connected over the on-board **ST-LINK** USB.

## Build

### In VS Code

1. Open this folder in VS Code.
2. When asked, select the **Debug** configure preset (or click the CMake icon → *Configure* → `Debug`).
3. Build with **F7**, the *Build* button in the status bar, or **Terminal → Run Build Task** (`Cmd+Shift+B`).

### From the terminal

`arm-none-eabi-gcc` must be on your `PATH`. If you have STM32CubeIDE installed, you can use its toolchain:

```sh
export PATH="/Applications/STM32CubeIDE.app/Contents/Eclipse/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.12.3.rel1.macos64_1.0.100.202403111906/tools/bin:$PATH"
```

(or install one with `brew install --cask gcc-arm-embedded`). Then:

```sh
cmake --preset Debug
cmake --build --preset Debug
```

Use `Release` instead of `Debug` for an optimised (`-Os`) build.

## Flash to the STM32

Connect the board via USB first. Pick any one of the methods below.

### Option 1 — VS Code debugger (flash + debug)

Press **F5** (or *Run and Debug* → **STM32Cube: Launch ST-Link GDB Server**).
This builds the project, programs `build/Debug/quadcopter.elf` via ST-Link, and stops at `main()`.
Press **F5** again to run, or **Shift+F5** to stop — the firmware keeps running on the board after you stop.

### Option 2 — VS Code task (flash only)

**Terminal → Run Task…** and choose one of:

| Task | Tool used |
|------|-----------|
| `Flash (STM32CubeProgrammer)` | `STM32_Programmer_CLI` |
| `Flash (st-flash)` | `st-flash` (`brew install stlink`) |
| `Flash (OpenOCD)` | `openocd` (`brew install open-ocd`) |

Each task rebuilds the Debug preset first, then flashes and resets the board.

### Option 3 — command line

**STM32CubeProgrammer CLI** (installed by the VS Code extension):

```sh
PROG="$HOME/Library/Application Support/stm32cube/bundles/programmer/2.23.0/bin/STM32_Programmer_CLI"
"$PROG" -c port=SWD mode=UR -w build/Debug/quadcopter.elf -v -rst
```

(`mode=UR` = connect under reset, which recovers a board that's stuck in a bad state; `-v` verifies; `-rst` resets and runs.)

**st-flash** (writes the raw binary at the start of flash):

```sh
st-flash --reset write build/Debug/quadcopter.bin 0x08000000
```

**OpenOCD**:

```sh
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
        -c "program build/Debug/quadcopter.elf verify reset exit"
```

**Drag-and-drop**: a NUCLEO board also shows up as a USB drive called `NODE_F411RE`. Copying `build/Debug/quadcopter.bin` onto it flashes the board.

### Check the board is detected

```sh
st-info --probe
# or
"$PROG" -l
```

If nothing is found, try another USB cable (some are charge-only) or update the ST-LINK firmware
(Command Palette → *STM32Cube: Upgrade ST-Link firmware*).

## Serial output

`printf` goes out on **USART2** (PA2/PA3) at **115200** baud, which the NUCLEO routes to the ST-LINK virtual COM port:

```sh
ls /dev/tty.usbmodem*
screen /dev/tty.usbmodem* 115200      # quit: Ctrl-A then K
```
