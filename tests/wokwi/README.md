# MSoft Timer — Wokwi Integration Test (STM32F103C8T6)

Validates the soft-timer scheduler on an STM32F103C8T6 (Blue Pill)
simulated in Wokwi.  Three software timers share a single TIM2 hardware
timer, with all callback activity visible via the Serial Monitor.

## Architecture

```
  TIM2 ISR (1 kHz tick)
    └→ msoft_timer_ll_int_ov_prc()
         └→ decrement all active timers
         └→ re-arm TIM2 to next deadline

  main loop
    └→ msoft_timer_ov_check_prc()
         └→ dispatch deferred callbacks → LED + serial output
```

## File Layout

| File | Role |
|------|------|
| `main.c` | Test entry — 3 timers, serial output |
| `platform.h` / `platform.c` | USART1, PC13/PA0/PA1 LEDs, TIM2 clock |
| `startup_stm32f103.s` | Cortex-M3 vector table + Reset_Handler |
| `STM32F103C8.ld` | Linker script (64KB flash, 20KB RAM) |
| `syscalls.c` | newlib-nano stubs |
| `diagram.json` | Blue Pill + external green/yellow LEDs |
| `wokwi.toml` | Wokwi config → `msoft_timer_test.elf` |

Core scheduler in `../../core/`, STM32 LL port in `../../ports/stm32/` —
no copies needed.

## Build

```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -Os -nostartfiles \
    -T STM32F103C8.ld \
    -I../../core -I../../ports/stm32 -I. \
    -o msoft_timer_test.elf \
    startup_stm32f103.s main.c platform.c \
    ../../core/msoft_timer.c \
    ../../ports/stm32/msoft_timer_ll.c \
    syscalls.c
```

## Expected Output (Serial Monitor @ 115200 baud)

```
===== MSoft Timer — STM32F103 Wokwi =====
  TIM2 @1kHz | 3 SW timers | 115200bd

[Init] Timer A  500ms loop → PC13
[Init] Timer B 1000ms loop → PA0
[Init] Timer C 3000ms 1shot → PA1

[B] 1s
[A] tick 2s
[B] 1s
[B] 1s

===== [C] ONE-SHOT FIRED @ 3s =====
[C] deleted

[A] tick 2s
[B] 1s
...continues indefinitely...
```

## LED Behavior

| LED | Pin | Pattern |
|-----|-----|---------|
| PC13 (built-in blue) | board:C13 | 1 Hz blink (500ms on/off) |
| PA0 (external green) | board:A0 | 0.5 Hz blink (1s on/off) |
| PA1 (external yellow) | board:A1 | Brief flash @ 3s, then off |
