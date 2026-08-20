<p align="center">
  <img src="images/lzd-isaiah-banner.png" alt="LZD-Isaiah — AI Flight Control System" width="960">
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPLv3-blue.svg" alt="GPLv3"></a>
  <img src="https://img.shields.io/badge/release-v1.0.0-7c4dff" alt="v1.0.0">
  <img src="https://img.shields.io/badge/upstream-Betaflight%204.5.2-00bcd4" alt="Based on Betaflight 4.5.2">
  <img src="https://img.shields.io/badge/status-experimental-orange" alt="Experimental">
</p>

# LZD-Isaiah
 
LZD-Isaiah 是一个面向 AI 伴飞计算机与 FPV 飞行实验的开源飞控系统。首个版本基于 Betaflight 4.5.2，增加了独立的 Companion Link、CTBR（collective thrust + body rates）控制通道、IMU/飞控状态遥测、心跳监控、输入约束与控制权安全撤销机制。

LZD-Isaiah is an experimental open-source flight-control system for AI companion computers and FPV research. Version 1.0.0 is derived from Betaflight 4.5.2 and adds a dedicated companion link, CTBR control, telemetry, heartbeats, input validation, and fail-safe authority revocation.

> [!WARNING]
> 本项目处于实验阶段。错误配置、协议异常或软件缺陷可能导致失控、财产损失或人身伤害。首次测试必须拆除桨叶，在限飞测试场地逐步验证，并始终保留人工接管与独立失控保护。严禁用于载人、武器或违法用途。 

## 版本信息

| 项目 | 当前值 |
| --- | --- |
| LZD-Isaiah 产品版本 | `1.0.0` |
| 上游基线 | `Betaflight 4.5.2` |
| MSP/Configurator 兼容标识 | `BTFL`（有意保留） |
| AI Companion 协议 | `v1 / PHASE1A_FINAL` |
| 当前验证目标 | `KAKUTEH7 / STM32H743` |

产品版本定义在 `src/main/build/version.h`，AI 链路协议版本定义在 `src/main/ai/ai_protocol.h`。保留 `BTFL` 只用于 Betaflight Configurator/MSP 兼容，不代表本项目是 Betaflight 官方版本或得到其官方支持。

## 核心能力

- 1 Mbaud UART4 AI Companion 双向链路
- 250 Hz IMU 数据发布与 20 Hz 飞控状态发布
- CTBR 指令接收、时间戳与序列号校验
- 心跳和指令超时保护、异常输入限幅与连续错误锁定
- RC 链路、USER2 模式开关和原生飞控 failsafe 多重控制权门控
- Companion 异常时立即撤销 AI 控制权，不伪造 RC 状态
- 保留 Betaflight 4.5.2 的飞行控制、目标板与 Configurator 生态兼容基础

## 快速开始

### 使用预编译固件

1. 从 `firmware/v1.0.0/` 或 GitHub Releases 下载与你的目标板完全一致的文件。
2. 核对 `SHA256SUMS`。
3. 保存当前飞控的 `diff all` 和 `dump all`。
4. 使用 Betaflight Configurator 的 Firmware Flasher 加载本地 `.hex`/`.bin` 文件。
5. 不装桨上电，验证陀螺仪方向、接收机、模式开关、电机顺序与 failsafe。

当前打包固件仅适用于 `KAKUTEH7`。不要刷入名称相似但硬件目标不同的飞控。

### 从源码构建

```bash
make arm_sdk_install
make KAKUTEH7
```

构建产物使用 `lzd-isaiah_` 前缀输出到 `obj/`。常用检查：

```bash
make test-all
make checks
```

## AI Companion 接入

协议实现位于 `src/main/ai/`。默认使用 UART4、1,000,000 baud；AI 控制必须同时满足：飞控已解锁、RC 链路有效、USER2 启用、心跳和 CTBR 指令有效、飞控 failsafe 未激活。详细数据格式和安全状态机见 [AI Companion 协议说明](docs/LZD_ISAIAH_AI_PROTOCOL.md)。

## 发布与推广

- [v1.0.0 发布说明](docs/releases/v1.0.0.md)
- [推广文案与项目简介](docs/PROMOTION.md)
- [更新日志](CHANGELOG.md)
- [贡献指南](CONTRIBUTING.md)
- [安全政策](SECURITY.md)
- [上游归属与商标说明](NOTICE.md)

## 开源与上游关系

LZD-Isaiah 是 Betaflight 的非官方派生项目，遵循 GNU GPL v3 发布。Betaflight、Cleanflight 及更早项目的原始版权、许可证与贡献者归属均予保留。LZD-Isaiah 与 Betaflight 官方项目不存在隶属、认可或支持关系。详见 [NOTICE.md](NOTICE.md) 和 [LICENSE](LICENSE)。
