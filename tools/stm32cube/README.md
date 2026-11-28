# STM32Cube examples on Renode

Scripts that build the examples of an STM32Cube firmware package (STM32CubeF0/F1/F3/F4/G0/L0/L4/U5) with GCC, run them on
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

`examples_l053.txt`, NUCLEO-L053R8 and 32L0538DISCOVERY: 145 passed, 19 skipped.

* Skipped: the AES examples (the AES block is on the STM32L06x only), the I2C/SPI TwoBoards examples (Renode
  connects separate machines through UARTs only), the BSP/Demonstrations projects (they need the ST7735 LCD of
  the Adafruit shield and the GDE021A1 e-paper of the Discovery board, which come with the display models).
* No known failures. The two-board UART examples run the USARTs at their real character timing.

Models added or extended for this (see `platforms/cpus/st/stm32l053.repl`): STM32L0_DAC, STM32L0_SYSCFG_COMP
(COMP1/2 with window mode), STM32L0_LCD, STM32_TSC, STM32_WWDG, STM32_RNG, STM32_DBGMCU, STM32L0_DMARequestRouter
(CSELR request mapping), Miscellaneous.SignalGenerator (a square-wave test source); STM32_Timer (TRGO, update
and CC1-4 DMA requests, DMA burst, input-capture prescaler fix), STM32F7_USART (TX DMA request), STM32G0DMA
(CSELR kept, EN readable, request-paced memory-to-peripheral transfers, mem-to-mem size fix), STM32_ADC_Common
(AUTOFF, DISCEN), STM32L0_RCC (timer clocks follow SYSCLK/HPRE/PPREx), tlib (the Cortex-M MPU leaves privileged
PPB accesses alone).

## Results (STM32L496, STM32CubeL4 V1.18)

`examples_l496.txt`, 32L496GDISCOVERY: 17 passed, 18 skipped.

* Passing: GPIO, EXTI (joystick), DMA, DMA2D (LL), FLASH erase/program/fast program, FMC PSRAM, all five
  QUADSPI examples (MX25R6435F, indirect, DMA, memory-mapped and execute-in-place), RTC alarm.
* Skipped: USB OTG FS (not modelled), DCMI/camera, DFSDM/audio, and everything that draws on the ST7789H2 LCD
  (the display models come next).
* Passing too: FatFs on the microSD card through the SDMMC, polled (Standalone) and with DMA under FreeRTOS
  (DMA_RTOS), and the HAL DMA2D memory-to-memory example. No known failures.

Models added for the L4: STM32L4_RCC, STM32L4_PWR, STM32L4_FlashController, STM32_EXTIMux (SYSCFG_EXTICR port
selection), Sensors.MFXSTM32L152 (the Discovery IO expander / IDD meter); STM32DMA2D keeps its interrupt
enables; STM32G0DMA delays memory-to-memory completion in request-paced mode.

## Results (STM32L476, STM32CubeL4 V1.18)

`examples_l476.txt`, NUCLEO-L476RG (177 projects): 126 passed, 16 known failures, 35 skipped.

* Passing: FreeRTOS thread creation, the CORTEX/MPU/SysTick examples, CRC, DAC (constant, waveforms, DMA signals),
  DMA flash-to-RAM, FLASH erase/program/fast program/dual boot/write protection, GPIO/EXTI, HAL time bases,
  IWDG (with the LSI-on-TIM16 fixture), WWDG, LPTIM, PWR sleep/stop/standby entry, RCC (MSI/HSI/PLL/HSE, the HSE
  ready interrupt, MCO), RNG, RTC (alarm, LSI, time stamp, wake-up), TIM (time base, PWM, output compare on the
  TIM1 pins, DMA, DMA burst), the UART/USART single-board examples and the two-board UART examples (polling, IT,
  DMA), ADC (single, continuous, injected, oversampling, watchdog, DMA, timer trigger).
  The LL examples run with `cmd:cpu_PerformanceInMips_10`: their `LL_mDelay` polls SysTick COUNTFLAG through
  MMIO, so fewer instructions per virtual second make them about ten times faster to emulate.
* Skipped: the I2C/SPI TwoBoards examples, the one-board I2C1-I2C3 / SPI1-SPI3 / USART-SPI loopbacks
  (controller-to-controller links are not modelled), USART hardware flow control (needs a host), TIM input
  capture (needs a jumper), the Adafruit LCD demonstration, the semihosting build, FreeRTOS_MPU (its GCC linker
  script points `_sidata` at the `.privileged_data` image, so start-up copies `.data` from the wrong address).
* Known failures (xfail): RTC tamper and the backup registers above BKP19, the firewall, ADC2 (dual mode), the
  comparators and OPAMPs (no analog model on the L4 yet), SWPMI, the LL RTC alarm across the 11:59:55 PM ->
  12:00:25 AM roll-over and the LL RTC time stamp.

Models added or changed for the L476 (`platforms/cpus/st/stm32l476.repl`, `platforms/boards/st/nucleo_l476rg.repl`):
STM32L4_DMARequestRouter (CSELR request mapping of DMA1 and DMA2, RM0351 tables 44/45; USART/UART/LPUART TX/RX,
ADC1, SPI RX, timer update and CC requests, SDMMC); STM32_EXTIMux holds EXTICR itself (`ownsExticr`) so a line
takes the level of the newly selected pin at once and keeps its inputs across a reset (the first falling edge of
the B1 button was lost); STM32L4_RCC ready interrupts (CIER/CIFR/CICR, the RCC vector); STM32_Timer loads the
preloaded ARR on an update generated by UG; STM32G0DMA serves a request that was already asserted when the
channel is enabled; STM32_Timer COM events (EGR.COMG, SR.COMIF, DIER.COMIE; TIM_6Steps); timer channel and
complementary outputs on their alternate-function pins; the TIM1/TIM8 break, update, trigger/COM and
capture/compare interrupts on their own vectors (shared with TIM15/16/17 through combined inputs).
tlib (all Cortex-M): taking an exception clears a pending WFI. A `while(1){}` (a branch to itself, run as WFI)
right after a store that raises an interrupt left the core asleep at the handler's first instruction.

## Results (STM32U585 / U575, STM32CubeU5)

`examples_u575.txt` (NUCLEO-U575ZI-Q, 147 projects): 88 passed, 59 skipped.
`examples_b_u585.txt` (B-U585I-IOT02A, 20 projects): 4 passed, 16 skipped.

* Passing: ADC (HAL and LL), CRC, DAC, DMA, FLASH (erase/program, option bytes, bank swap), GPIO/EXTI, HAL time
  bases (TIM, RTC alarm, RTC wake-up), IWDG (with the LSI-on-TIM17 fixture), LPTIM PWM, OPAMP, PWR sleep/stop,
  RCC, RNG, RTC (alarm, LSI, time stamp), TIM, UART/USART single-board examples, ThreadX applications.
* Skipped: two-board I2C/SPI/SMBUS examples, LPBAM, HASH/AES/SAES/PKA/OTFDEC, CORDIC, FMAC, RAMCFG ECC, the
  octal-SPI memories, MDF/ADF audio, Standby wake-up (a reset), examples that need an external signal.
* Passing too: GPDMA linked lists (linear and 2D items, HAL and LL) and data handling (padding, packing, byte and
  half-word exchange), the ADC timer-trigger DMA (a circular linked list paced by ADC requests), UART wake-up from
  STOP on the RX FIFO threshold/full, RTC time stamp and tamper (PC13), the IWDG/WWDG reset flags, the USART
  reception examples (the spec types the characters), ThreadX low power. No known failures.

Models added for the U5: STM32U5_RCC, STM32U5_PWR, STM32U5_FlashController, STM32_Cache (ICACHE/DCACHE),
STM32_RTCv3 (the RTC of the U5/L5/G4/WB/WL families). EXTI, GPDMA, SPI and ADC4 reuse the STM32WBA models
(STM32WBA55_GPDMA: BNDT now counts bytes), ADC1 the STM32L5 one. STM32_WWDG takes the WDGTB position
(`timerBaseBit: 11` on the U5).

Later fixes shared by all three families: STM32WBA55_GPDMA linked lists, data handling and hardware requests
(input n = REQSEL n, wired in `stm32u585.repl`); STM32_ADC_Common `DmaRequest` output; STM32WBA_EXTI edge
detection with separate rising/falling pending flags; STM32_TAMP; STM32_RTCv3 time stamp; STM32F7_USART FIFO mode,
wake-up from Stop, a TXE interrupt that follows TXE and a character completion that a status read also
finishes (a scheduled completion was occasionally lost with two machines on a UART hub); STM32SDMMC RXACT/TXACT and DMA in both directions;
STM32G0DMA flag clears; Button no longer pulses on reset; STM32_ResetCause (IWDG/WWDG reset flags in RCC_CSR).

## Results (STM32F103, STM32CubeF1 V1.8.7)

`examples_f103.txt`, NUCLEO-F103RB (100 projects): 69 passed, 3 known failures, 28 skipped.

* Passing: FreeRTOS, ADC (single, continuous, scan with DMA, injected, watchdog, temperature sensor, timer trigger),
  CRC, DMA, EEPROM emulation, FLASH erase/program/write protection, GPIO/EXTI, HAL time bases (TIM, RTC alarm), IWDG, WWDG, PWR
  sleep/stop/standby, RCC, RTC calendar, TIM (PWM, output compare, break and dead time, 6-step commutation, DMA),
  the USART/UART examples including the two-board UART ones, the USB HID device.
* Skipped: the I2C/SPI two-board and controller-to-controller examples, USART hardware flow control, the
  synchronous USART-to-SPI loopback, TIM input capture (needs a jumper). Known failures: the LL RTC alarm
  examples, the dual-mode ADC1/ADC2 interleaved example.

Platform `platforms/cpus/st/stm32f103xb.repl` (boards `nucleo_f103rb.repl`, `blue_pill_stm32f103.repl`): STM32F1_RCC
(clock tree driving SysTick, the timers and the RTC; ready interrupts), STM32F1_FlashController (FPEC keys, page/mass
erase, programming), STM32F1_RTC (prescaler, 32-bit counter, second/alarm/overflow, RSF resynchronisation),
STM32F1_ADC (regular/injected groups, scan, discontinuous, watchdog, external triggers, temperature/VREFINT),
STM32F1_USBPacketMemory (the USB packet memory seen as 16-bit words), DMA requests on their fixed channels, bit-band
aliases. STM32F1GPIOPort: for an input pin ODR only selects the pull-up/pull-down (the pin is not driven);
STM32F1AFIO: the timer channels drive their default pins until MAPR remaps them. STM32_UART: TX DMA request.

## Results (STM32F411, STM32CubeF4 V1.29.0)

`examples_f411.txt`, NUCLEO-F411RE (83 projects): 61 passed, 3 known failures, 19 skipped.

* Passing: ADC (LL: single, continuous, multi-channel with DMA, injected, watchdog, temperature, timer trigger),
  CRC, DMA, EEPROM emulation, GPIO/EXTI, IWDG, WWDG, PWR, RCC (HSE ready interrupt, PLL), RTC calendar, TIM, UART and
  USART (IT, DMA). TIM_BreakAndDeadtime is checked on PA7/PA9/PA10/PB0: the example sets PA8's alternate
  function with LL_GPIO_SetAFPin_0_7, so PA8 stays on AF0 as it would on the board.
* Known failures: the LL RTC alarm examples and the RTC time stamp. Skipped: the I2C/SPI two-board and
  controller-to-controller examples, flow control, the synchronous USART loopbacks, TIM input capture.

Platform `platforms/cpus/st/stm32f411.repl` (board `nucleo_f411re.repl`): ADC1 is STM32F1_ADC with `f4: true` (F2/F4
register layout, common block with TSVREFE); STM32F4_RCC ready interrupts (CIR, the RCC vector); USART1/2/6, ADC1 and
TIM1-5 update DMA requests through STM32F4_DMARequestRouter (USART2_RX also on DMA1 stream 7 channel 6, RM0383).

## Results (STM32F303, STM32CubeF3 V1.12.0)

`examples_f303.txt`, NUCLEO-F303RE (36 projects): 26 passed, 2 known failures, 8 skipped.

* Passing: FreeRTOS, ADC (sequencer with DMA), DAC (constant, signals with DMA), DMA, FLASH, GPIO/EXTI, PWR, RCC,
  RTC, TIM (time base, PWM on TIM3 PC6-PC9), WWDG, the USB DFU/HID devices.
* Known failures: ADC_AnalogWatchdog (uses ADC2; only ADC1 is modelled), FatFs on the microSD card of the Adafruit
  shield (the card initialisation over SPI1 fails; the same fixture works on the L053). Skipped: two-board I2C/SPI.

Platform `platforms/cpus/st/stm32f303xe.repl` (board `nucleo_f303re.repl`): STM32F1_RCC with `f0f3: true` (PREDIV,
PLLSRC[16:15]), the F1 flash controller, EXTI with the SYSCFG_EXTICR mux, DMA1/DMA2 on their fixed channels, bit-band
aliases (the F3 HAL turns the PLL on through them), USB with the packet-memory view.

## Results (STM32F051 / F030, STM32CubeF0 V1.12.0)

`examples_f051.txt`, NUCLEO-F030R8 on the STM32F051 platform (STM32CubeF0 has no F051 board; the F030x8 is a
register-compatible subset) (33 projects): 25 passed, 8 skipped.

* Passing: FreeRTOS, ADC with DMA, CORTEX (process stack, SysTick), CRC, DMA, FLASH, GPIO/EXTI, IWDG, WWDG, PWR,
  RTC, TIM (time base, PWM on TIM3 PB4/PB5/PB0/PB1), UART.
* Skipped: two-board I2C/SPI, the Adafruit LCD demonstration.

Platform `platforms/cpus/st/stm32f051.repl` (boards `nucleo_f030r8.repl`, `stm32f0_discovery.repl`; `stm32f030.repl`
now includes it): STM32F1_RCC with `f0f3: true`, F1 flash controller, EXTI/SYSCFG mux, DMA (5 channels), ADC, DAC, TSC.
SPI on F0/F3/G0 (STM32SPI series F0/G0) now has the FIFO data size and FRXTH (RXNE at 8 or 16 bits) like the L5.

## Results (STM32G071, STM32CubeG0 V1.6.3)

`examples_g071.txt`, NUCLEO-G071RB (161 projects): 147 passed, 2 known failures, 12 skipped.

* Passing: FreeRTOS, ADC (HAL/LL/MIX: single, continuous, multi-channel with the fully configurable sequencer,
  DMA, watchdog, oversampling, temperature), COMP, CORTEX, CRC, DAC, DMA/DMAMUX, FLASH, GPIO/EXTI, IWDG, WWDG,
  LPTIM, LPUART, PWR (sleep, stop, standby, PVD), RCC, RTC (alarm, calendar, time stamp, tamper, wake-up), SPI
  (one-board, master side of the two-board ones), TIM, USART, I2C wake-up and one-board polling.
* Known failures: the two LL COMP_CompareGpioVsVrefInt examples (comparator input against VREFINT). Skipped: two-board I2C, the SPI slave examples (need a
  master board), controller-to-controller loopbacks.

Platform `platforms/cpus/st/stm32g071.repl` (board `nucleo_g071rb.repl`): STM32G0_RCC (HSISYS/HSE/PLLR clock tree,
ready interrupts), STM32_DMAMUX in front of DMA1 (peripheral requests on their request IDs), STM32WBA_EXTI (EXTICR in
the EXTI), STM32L4_FlashController, STM32G0_ADC, STM32_RTCv3 + STM32_TAMP, WWDG with WDGTB at bit 11.
STM32_ADC_Common: CHSELRMOD (CHSELR as SQ1..SQ8), CCRDY, readable SMPR, the ADC interrupt raised before its DMA
request. STM32_RTCv3 keeps the weekday as written (the G0 RTC_Alarm example sets 18 Feb 2014 as a Monday).
tlib (all Cortex-M): taking an exception clears CONTROL.SPSEL, so a handler reads it as 0 (CORTEXM_ProcessStack on
the Cortex-M0/M0+).
