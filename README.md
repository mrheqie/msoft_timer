# MSoft Timer — 嵌入式软件定时器库

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-ARM%20Cortex--M%20%7C%20AVR-blue)]()

一个**平台无关的软件定时器调度器**，用单个硬件定时器虚拟出最多 32 个软件定时器，支持单次/周期模式，可在 ISR 或主循环中触发回调。

**Wokwi 在线体验**：[tests/wokwi/](tests/wokwi/) — STM32F103 Blue Pill 仿真，3 个 LED + 串口日志，无需硬件。

---

## 目录结构

```
msoft_timer/
├── core/                          # 平台无关的核心调度器
│   ├── msoft_timer.h              #   公开 API + 临界区宏（自动检测 ARM/AVR）
│   └── msoft_timer.c              #   调度算法 + ISR + 主循环回调
├── ports/                         # 平台移植（每平台只需 2 个函数）
│   ├── syd/                       #   SYD 定制 MCU · 32768 Hz 低功耗定时器
│   ├── nations/                   #   Nations N32G430 · TIM6 basic timer
│   └── stm32/                     #   STM32F103 · TIM2 @ 1 kHz
├── tests/wokwi/                   # STM32F103 Blue Pill 仿真测试
│   ├── main.c                     #   3 定时器 + 3 LED + 串口日志
│   ├── platform.c / platform.h    #   USART1 / GPIO / 时钟
│   ├── diagram.json / wokwi.toml  #   Wokwi 配置
│   └── README.md                  #   构建 & 运行说明
└── README.md
```

---

## 优势

### 架构层面

| 优势 | 说明 |
|------|------|
| **单硬件定时器复用** | 所有软件定时器共享一个硬件定时器，重装到最近到期时间，最小化中断频率 |
| **分层清晰** | `core/` 完全平台无关；移植新 MCU 只需实现 `set(ms, cb)` 和 `get()` 两个函数 |
| **位图槽位管理** | 用 uint32_t 位掩码管理槽位，判断/分配/释放都是 O(1)，比链表方案更简单可靠 |
| **ISR / 延迟回调分离** | `is_real_time_task` 标志——对延迟敏感的任务在 ISR 中直接执行，普通的走主循环延迟派发，互不干扰 |
| **时间补偿** | 创建/启动定时器时会读取硬件剩余时间，补偿已流逝时间到其他活跃定时器，保证相对精度 |

### 工程层面

| 优势 | 说明 |
|------|------|
| **零依赖** | 不依赖 RTOS、HAL、动态内存——裸机直接用 |
| **临界区自动适配** | 头文件根据编译器预定义宏自动选择 `cpsid i`（ARM）/ `cli()`（AVR），无需手动配置 |
| **ROM 占用极低** | 核心调度器 < 3 KB（ARM Thumb, -Os） |
| **有仿真测试** | Wokwi 在线运行，无需硬件即可验证定时器调度逻辑 |
| **3 个平台参考移植** | SYD（低功耗）/ N32G430 / STM32F103，覆盖常见模式 |

---

## 劣势与限制

| 劣势 | 严重程度 | 说明 |
|------|---------|------|
| **O(N) 调度开销** | 中 | ISR 中遍历全部 `MSOFT_TIMER_NUM_MAX` 个槽位。默认 10 个时几乎无感，扩展到 32 个 + 1ms 周期 = 每秒 32000 次遍历，低端 MCU 需评估 |
| **定时器数量上限 32** | 低 | 受 uint32_t 位掩码限制。超过 32 个需要换方案（链表+最小堆） |
| **仅支持单次/周期** | 低 | 不支持"重复 N 次后停止"、"随机抖动"（防协议碰撞）等高级模式 |
| **无定时器优先级** | 低 | 所有定时器平等——同时到期时按槽位顺序处理 |
| **硬件定时器限制继承** | 中 | 最大间隔受限于硬件定时器位宽。TIM2 32-bit @ 1kHz = ~49 天够用；16-bit 定时器 @ 1kHz = 65 秒需注意 |
| **Sleep 模式需适配** | 中 | 低功耗场景下，硬件定时器必须选用能在 Sleep/Stop 模式运行的时钟源（LSE/LSI），且唤醒后需恢复系统时钟——这部分逻辑在 `ports/` 中，需按芯片手动实现 |
| **非抢占式回调** | 低 | 延迟回调在主循环的 `ov_check_prc()` 中**顺序执行**。如果一个回调耗时过长，会阻塞后续回调 |

---

## 适用场景

### ✅ 非常适合

| 场景 | 原因 |
|------|------|
| **低功耗定时唤醒** | 单硬件定时器从 STOP 模式唤醒，多个软件任务共享同一唤醒源——这是这个库的**原始设计意图** |
| **资源极度受限的 MCU** | Cortex-M0/M3，跑不了 RTOS，SRAM < 8 KB；库本体 < 3 KB ROM + ~200 B RAM |
| **需要快速移植多平台** | 抽象层只有 2 个函数，针对新 MCU 通常 50 行代码内搞定 |
| **协议栈中的超时管理** | Modbus/UART 应答超时、重传定时器、看门狗喂狗——10 个以内单次/周期定时器 |
| **LED 闪烁 / 按键消抖** | 多路不同频率的 GPIO 控制，比硬编码 delay 更清晰 |
| **教学 / 原型验证** | Wokwi 在线仿真，零成本理解软件定时器调度原理 |

### ⚠️ 需要评估

| 场景 | 需确认 |
|------|--------|
| **高精度微秒级定时** | 核心用毫秒为单位；如需微秒精度需修改或换方案 |
| **>20 个定时器** | 评估 O(N) 遍历开销是否可接受 |
| **RTOS 环境** | RTOS 自带软件定时器，引入本库反而增加复杂度；除非需要在 STOP 模式下工作（多数 RTOS 的软件定时器依赖 SysTick，休眠即停） |

### ❌ 不适合

| 场景 | 原因 |
|------|------|
| **需要纳秒/微秒级精度** | 软件开销 + ISR 延迟导致抖动在 μs~ms 量级 |
| **需要定时器优先级抢占** | 所有定时器平等，无法让高优先级任务打断正在执行的低优先级回调 |
| **回调中做阻塞操作** | 延迟回调顺序执行，一个阻塞会影响全部 |
| **Linux / Windows 应用层** | 这是裸机/RTOS 嵌入式库，依赖硬件 ISR |

---

## 快速开始

### 移植到新 MCU

```c
// 只需实现这两个函数：
void     msoft_timer_ll_set(uint32_t time_ms, void (*ov_cb)(void));
uint32_t msoft_timer_ll_get(void);  // 返回剩余毫秒
```

参考 `ports/stm32/msoft_timer_ll.c`（TIM2 @ 1kHz，约 80 行）或 `ports/syd/msoft_timer_ll.c`（低功耗 RTC 风格）。

### 应用代码

```c
#include "msoft_timer.h"

// 1. 初始化
struct msoft_timer_init_t init = {
    .msoft_timer_ll_set       = my_hw_timer_set,
    .get_timer_ll_remain_val  = my_hw_timer_get,
};
msoft_timer_init(&init);

// 2. 创建 500ms 周期定时器
struct msoft_timer_creat_para_t para = {
    .interv = 500, .is_loop = 1, .is_start_atonce = 1,
    .is_real_time_task = 0, .task_cb_fun = my_callback,
};
uint32_t id = msoft_timer_creat(&para);

// 3. 主循环
while (1) {
    msoft_timer_ov_check_prc();   // 分发延迟回调
}
```

### 硬件定时器 ISR 对接

```c
void TIMx_IRQHandler(void) {
    if (timer_flag) {
        clear_flag();
        msoft_timer_ll_int_ov_prc();   // 核心调度入口
    }
}
```

---

## API 参考

| 函数 | 说明 |
|------|------|
| `msoft_timer_init(p_init)` | 初始化调度器，注入平台 LL 函数指针 |
| `msoft_timer_creat(para)` | 创建定时器，返回 ID（失败返回 `INVALID_TIMER_ID`） |
| `msoft_timer_start(id, interv, is_loop)` | 启动/重启定时器，可修改间隔和模式 |
| `msoft_timer_stop(id)` | 停止定时器，同时清除待处理回调 |
| `msoft_timer_delete(id)` | 删除定时器，释放槽位 |
| `msoft_timer_ov_check_prc()` | 主循环中调用，分发延迟回调（非 ISR 上下文） |
| `msoft_timer_ll_int_ov_prc()` | 硬件定时器 ISR 中调用 |

### 参数结构体

```c
struct msoft_timer_creat_para_t {
    uint32_t interv;            // 间隔（毫秒）
    uint8_t  is_start_atonce;   // 1 = 创建后立即启动
    uint8_t  is_loop;           // 1 = 周期，0 = 单次
    uint8_t  is_real_time_task; // 1 = ISR 上下文回调，0 = 延迟回调
    void   (*task_cb_fun)(void); // 回调函数指针
};

struct msoft_timer_init_t {
    void   (*msoft_timer_ll_set)(uint32_t set_ms, timer_ll_ov_cb_t ov_cb);
    uint32_t (*get_timer_ll_remain_val)(void);
};
```

---

## Wokwi 仿真测试

在 `tests/wokwi/` 中提供了完整的 STM32F103C8T6 Blue Pill 仿真：

- 3 个软件定时器驱动 3 个 LED（500ms / 1000ms 周期 + 3000ms 单次）
- USART1 串口输出（115200 baud）实时打印每个回调
- 无需硬件——浏览器打开即用

详见 [tests/wokwi/README.md](tests/wokwi/README.md)。

---

## 支持平台

| 平台 | 核心 | 硬件定时器 | 低功耗 | 状态 |
|------|------|-----------|--------|------|
| SYD 定制 MCU | Cortex-M0 | Timer2 @ 32768 Hz | ✅ LSE | 生产 |
| Nations N32G430 | Cortex-M4 | TIM6 (basic) | 待确认 | 生产 |
| STM32F103C8T6 | Cortex-M3 | TIM2 @ 1 kHz | 需用 RTC 端口 | 测试 |

## License

MIT
