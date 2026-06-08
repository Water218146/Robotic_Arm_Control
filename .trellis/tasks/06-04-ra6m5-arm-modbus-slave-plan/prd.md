# RA6M5 机械臂控制板 Modbus 从机固件规划

## Goal

将 RA6M5 机械臂控制板固件规划为稳定的 ModbusRTU 从站控制器：通过 RS485 接收 vision board 主站下发的目标、模式和命令，通过统一机械臂状态/命令层驱动 PCA9685 输出舵机 PWM，并为串口屏本地控制和 debug 输出预留明确边界。

## What I Already Know

- 当前工程路径为 `D:\AAAWaterCode\Renesas_Keil_workspace\Robotic_Arm_Control`。
- 当前工程为 Renesas RA6M5 + Keil MDK + FSP 6.4.0 工程，目标器件为 `R7FA6M5BF3CFP`。
- 控制板主控为 RA6M5，原理图包含 RS485、PCA9685、6 路舵机接口、陶晶驰串口屏 UART、debug UART、蜂鸣器和电源分区。
- 控制板是 RS485/ModbusRTU 从机，不是主机；从机地址固定为 `1`。
- vision board 工程路径为 `D:\AAAWaterCode\Rtthread_workspace\vision_board_basic`，它是 RS485 总线主站。
- vision board 当前已经跑通 RS485 软件串口、ModbusRTU 主站和 ZDT 电机控制。
- Robotic_Arm_Control 不应修改 vision board 工程，除非用户明确要求。
- 所有控制来源，包括 Modbus 和串口屏，必须进入同一套机械臂状态/命令层，不允许各模块直接抢 PCA9685。

## Requirements

- RS485 协议固定为 ModbusRTU，波特率 `57600`，串口格式 `8N1`，CRC 为 Modbus CRC16。
- 机械臂控制板为从站地址 `0x01`，ZDT 电机为从站地址 `0x02`，PC/debug slave 预留地址 `0x10`。
- 广播地址 `0x00` 第一阶段可忽略，不能作为第一阶段依赖。
- 机械臂控制板不能主动占用总线发送数据，只能响应主站请求。
- 从机侧不允许多个任务同时直接发送 RS485 数据，只做被动响应。
- 必须支持 Modbus 功能码：
  - `0x03`: Read Holding Registers
  - `0x06`: Write Single Register
  - `0x10`: Write Multiple Registers
- 第一阶段不要求支持 `0x04`、`0x05`、`0x0F`。
- 非法地址和非法功能码必须返回 Modbus exception，不能静默失败。
- CRC 错误帧直接丢弃，不响应。
- `command_seq` 变化时才执行一次 `command`，避免主站重试或重复写导致同一个命令重复执行。
- 舵机脉宽统一使用 `us`；默认安全中位建议 `1500us`；默认限幅范围建议 `500-2500us`。
- 写 `servo_target_us` 时必须做限幅。
- PCA9685 输出不得绕过 `servo_target_us` / `servo_current_us` 寄存器模型。
- 每次做固件代码修改前，必须先输出方案和影响，等待用户审核确认后再改。

## Holding Register Contract

| Address | Name | Meaning |
|---:|---|---|
| `0x0000` | `device_id` | 固定建议值 `0xA601` |
| `0x0001` | `firmware_version` | 固件版本 |
| `0x0002` | `status_flags` | 状态位 |
| `0x0003` | `error_code` | 错误码 |
| `0x0004` | `control_mode` | 控制模式 |
| `0x0005` | `command` | 命令 |
| `0x0006` | `command_seq` | 命令序号 |
| `0x0010` | `servo_enable_mask` | 舵机使能掩码 |
| `0x0020-0x002F` | `servo_current_us` | 舵机当前脉宽，单位 us |
| `0x0030-0x003F` | `servo_target_us` | 舵机目标脉宽，单位 us |
| `0x0040-0x004F` | `servo_min_us` | 舵机最小脉宽，单位 us |
| `0x0050-0x005F` | `servo_max_us` | 舵机最大脉宽，单位 us |
| `0x0060` | `move_duration_ms` | 移动时长，单位 ms |
| `0x0061` | `action_slot_index` | 动作槽索引 |
| `0x0062` | `action_record_length` | 动作记录长度 |
| `0x0070` | `comm_watchdog_ms` | 通信看门狗时间，单位 ms |

## Status Flags

| Bit | Name |
|---:|---|
| 0 | `ready` |
| 1 | `enabled` |
| 2 | `moving` |
| 3 | `homed` |
| 4 | `local_hmi_active` |
| 5 | `remote_modbus_active` |
| 6 | `error` |
| 7 | `emergency_stop` |

## Control Mode

| Value | Name |
|---:|---|
| 0 | `idle` |
| 1 | `remote_modbus` |
| 2 | `local_hmi` |
| 3 | `playback` |

## Command

| Value | Name |
|---:|---|
| 0 | `none` |
| 1 | `enable` |
| 2 | `disable` |
| 3 | `home` |
| 4 | `stop` |
| 5 | `move_to_targets` |
| 6 | `record_start` |
| 7 | `record_stop` |
| 8 | `playback_start` |
| 9 | `playback_stop` |

## Acceptance Criteria

- [ ] vision board 单独连接机械臂控制板时，可执行 `modbus_read 1 0x0000 4`。
- [ ] `modbus_read 1 0x0000 4` 能读到 `device_id`、`firmware_version`、`status_flags`、`error_code`。
- [ ] vision board 同时连接机械臂控制板和 ZDT 时，可执行 `modbus_read 1 0x0000 4`。
- [ ] vision board 同时连接机械臂控制板和 ZDT 时，可执行 `modbus_read 2 0x003c 1`。
- [ ] vision board 同时连接机械臂控制板和 ZDT 时，可执行 `zdt_read 2`。
- [ ] 联调后 vision board 的 `modbus_stat` 满足 `crc_errors = 0`。
- [ ] 联调后 vision board 的 `modbus_stat` 满足 `timeouts = 0`。
- [ ] 联调后 vision board 的 `modbus_stat` 满足 `retries = 0`。
- [ ] 联调后 vision board 的 `modbus_stat` 满足 `parse_errors = 0`。

## Definition of Done

- 用户审核并确认实施方案后才进入代码修改。
- 代码修改只限 Robotic_Arm_Control，除非用户明确要求，否则不修改 vision board。
- 寄存器地址、位定义、功能码支持范围与本 PRD 合同一致。
- 如发现协议规划需要调整，先输出变更建议和影响，等待用户确认。
- 构建通过，并保留必要联调/测试证据。

## Out of Scope

- 第一阶段不实现 Modbus `0x04`、`0x05`、`0x0F`。
- 第一阶段不依赖 Modbus 广播地址 `0x00`。
- 不把 vision board 改成机械臂低层 PWM 控制器。
- 不允许 Robotic_Arm_Control 要求 vision board 改回 `115200`。
- 未经用户确认，不修改 vision board 工程。

## Technical Notes

- 原理图文件：`机械臂控制板原理图/SCH_Schematic1_2026-06-04.pdf`。
- 当前原理图引脚关系：
  - `RA6_PCA_SDA` -> `P414 / IIC2_SDA`
  - `RA6_PCA_SCL` -> `P415 / IIC2_SCL`
  - `RA6_TJC_RX` -> `P408 / SCI3_RXD`
  - `RA6_TJC_TX` -> `P409 / SCI3_TXD`
  - `RA6_485_RX` -> `P410 / SCI0_RXD`
  - `RA6_485_TX` -> `P411 / SCI0_TXD`
  - `RA6_485_DE` -> `P407 / GPIO output low`
  - `RA6_DBG_TX` -> `P501 / SCI5_TXD`
  - `RA6_DBG_RX` -> `P502 / SCI5_RXD`
- 当前 FSP 主要只生成了 `IOPORT`，还没有创建 UART/I2C 等外设驱动实例。
- 当前应用入口 `src/hal_entry.c` 只启动 SysTick 和调度器。
