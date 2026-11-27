# STM32Cube examples on Renode

Scripts that build the examples of an STM32Cube firmware package (STM32CubeL0/L4/U5) with GCC, run them on
the Renode platforms and check what each example shows (LEDs, its own error handlers, variables, UART text).

```
CUBE=/path/to/STM32CubeL0 GCC_ARM=/path/to/arm-gnu-toolchain RENODE=/path/to/renode/output/bin/Release \
    python3 run_examples.py -j 4 examples_l053.txt [filter ...]
```

* `build_example.py <Cube root> <board> <Examples/...> <out>` builds one example the way its SW4STM32 or
  STM32CubeIDE project does: sources, include paths, defines, optimisation and libraries come from the
  project's `.project`/`.cproject`, the linker script and start-up file from the same folder. Objects are cached
  per source and command line. `--undef SYM` builds the other board of a TwoBoards example (the example's own
  `#define SYM` is removed from a patched copy), `--define SYM` adds one.
  The package needs its `Drivers`, `Middlewares` (FreeRTOS, USB device, FatFs, TouchSensing) and `Utilities`
  (fonts) folders and the BSP component submodules.
* `build_all.sh <Cube root> <board> <out>` builds every example and application of a board.
* `run_examples.py` runs a spec file. The format is in the script's help text; in short:

```
board NUCLEO-L053R8 platforms/boards/st/nucleo_l053r8.repl PA5=led2@0
Examples/GPIO/GPIO_IOToggle | 1 | edges:PA5>=4
Examples/CRC/CRC_Example    | 1 | level:PA5=1
Examples/UART/UART_TwoBoards_ComIT | 3 | pair:-TRANSMITTER_BOARD link:usart1 \
    at:0.3:sysbus.gpioPortC.userButton_Press at:0.4:sysbus.gpioPortC.userButton_Release level:PA5=1 b.level:PA5=1
```

Every run fails when `Error_Handler`, `_Error_Handler`, `HardFault_Handler` or `assert_failed` is entered
(the build keeps those as real functions: `-fno-inline-small-functions -fno-inline-functions-called-once`).

Buttons: a polled button needs `Press` and a later `Release` (two `at:` commands); `PressAndRelease` only
suits EXTI-driven examples.

## Results (STM32L053, STM32CubeL0 V1.12)

`examples_l053.txt`, NUCLEO-L053R8 and 32L0538DISCOVERY: 138 passed, 7 known failures, 19 skipped.

* Skipped: the AES examples (the AES block is on the STM32L06x only), the I2C/SPI TwoBoards examples (Renode
  connects separate machines through UARTs only), the BSP/Demonstrations projects (they need the ST7735 LCD of
  the Adafruit shield and the GDE021A1 e-paper of the Discovery board, which come with the display models).
* Known failures (`xfail:`): USART TX DMA stops after the first byte (UART_TwoBoards_ComDMA), the LPUART1 link
  and the wake-up from STOP, the ADC auto-wait mode reporting an overrun (ADC_LowPower), and the discontinuous
  ADC sequence with DMA (ADC_Sequencer).

Models added or extended for this (see `platforms/cpus/st/stm32l053.repl`): STM32L0_DAC, STM32L0_SYSCFG_COMP
(COMP1/2 with window mode), STM32L0_LCD, STM32_TSC, STM32_WWDG, STM32_RNG, STM32_DBGMCU, STM32L0_DMARequestRouter
(CSELR request mapping), Miscellaneous.SignalGenerator (a square-wave test source); STM32_Timer (TRGO, update
and CC1-4 DMA requests, DMA burst, input-capture prescaler fix), STM32F7_USART (TX DMA request), STM32G0DMA
(CSELR kept, EN readable, request-paced memory-to-peripheral transfers, mem-to-mem size fix), STM32_ADC_Common
(AUTOFF, DISCEN), STM32L0_RCC (timer clocks follow SYSCLK/HPRE/PPREx), tlib (the Cortex-M MPU leaves privileged
PPB accesses alone).

## Results (STM32L496, STM32CubeL4 V1.18)

`examples_l496.txt`, 32L496GDISCOVERY: 13 passed, 3 known failures, 19 skipped.

* Passing: GPIO, EXTI (joystick), DMA, DMA2D (LL), FLASH erase/program/fast program, FMC PSRAM, all five
  QUADSPI examples (MX25R6435F, indirect, DMA, memory-mapped and execute-in-place), RTC alarm.
* Skipped: USB OTG FS (not modelled), DCMI/camera, DFSDM/audio, and everything that draws on the ST7789H2 LCD
  (the display models come next).
* Known failures: FatFs on the SDMMC (f_mkfs fails on the SDMMC data path) and the HAL DMA2D
  memory-to-memory example (flaky completion interrupt).

Models added for the L4: STM32L4_RCC, STM32L4_PWR, STM32L4_FlashController, STM32_EXTIMux (SYSCFG_EXTICR port
selection), Sensors.MFXSTM32L152 (the Discovery IO expander / IDD meter); STM32DMA2D keeps its interrupt
enables; STM32G0DMA delays memory-to-memory completion in request-paced mode.

## Results (STM32U585 / U575, STM32CubeU5)

`examples_u575.txt` (NUCLEO-U575ZI-Q, 147 projects): 76 passed, 13 known failures, 58 skipped.
`examples_b_u585.txt` (B-U585I-IOT02A, 20 projects): 4 passed, 16 skipped.

* Passing: ADC (HAL and LL), CRC, DAC, DMA, FLASH (erase/program, option bytes, bank swap), GPIO/EXTI, HAL time
  bases (TIM, RTC alarm, RTC wake-up), IWDG (with the LSI-on-TIM17 fixture), LPTIM PWM, OPAMP, PWR sleep/stop,
  RCC, RNG, RTC (alarm, LSI, time stamp), TIM, UART/USART single-board examples, ThreadX applications.
* Skipped: two-board I2C/SPI/SMBUS examples, LPBAM, HASH/AES/SAES/PKA/OTFDEC, CORDIC, FMAC, RAMCFG ECC, the
  octal-SPI memories, MDF/ADF audio, Standby wake-up (a reset), examples that need an external signal.
* Known failures: GPDMA linked lists and data handling, ThreadX STOP2 low power, UART wake-up from STOP, RTC
  time stamp/alarm LL sequences, USART reception examples that wait for typed characters, the ADC timer-trigger
  DMA example.

Models added for the U5: STM32U5_RCC, STM32U5_PWR, STM32U5_FlashController, STM32_Cache (ICACHE/DCACHE),
STM32_RTCv3 (the RTC of the U5/L5/G4/WB/WL families). EXTI, GPDMA, SPI and ADC4 reuse the STM32WBA models
(STM32WBA55_GPDMA: BNDT now counts bytes), ADC1 the STM32L5 one. STM32_WWDG takes the WDGTB position
(`timerBaseBit: 11` on the U5).
