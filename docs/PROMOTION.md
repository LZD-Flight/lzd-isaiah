# LZD-Isaiah 推广素材

## 一句话介绍

LZD-Isaiah：让 AI Companion 以可验证、可撤销的方式接入 FPV 飞控。

## GitHub 简介（About）

Experimental AI-assisted FPV flight-control firmware with a safety-gated companion link, based on Betaflight 4.5.2. / 基于 Betaflight 4.5.2 的 AI Companion 实验飞控系统。

## 中文发布文案

LZD-Isaiah v1.0.0 正式开源。项目基于 Betaflight 4.5.2，为 KAKUTEH7 增加 AI Companion 双向链路、250 Hz IMU 遥测、CTBR 控制、心跳与超时保护，以及 RC/failsafe 优先的控制权安全门控。源码、预编译固件、校验值和测试均已整理，可用于拆桨台架与封闭场地研究。项目仍处实验阶段，欢迎审阅协议、安全逻辑和硬件适配。

## English launch copy

LZD-Isaiah v1.0.0 is now open source. Built on Betaflight 4.5.2, it adds a safety-gated AI companion link for KAKUTEH7, including 250 Hz IMU telemetry, CTBR commands, heartbeats, timeout protection, and RC/failsafe-first control authority. Source, prebuilt firmware, checksums, and tests are included for bench and controlled-field research. Experimental—reviews and hardware contributions are welcome.

## 推荐标签

`#LZDIsaiah` `#FPV` `#FlightController` `#OpenSource` `#EmbeddedAI` `#BetaflightFork` `#STM32H7` `#Robotics`

## 30 秒演示脚本

1. 展示仓库首页与版本号。
2. 拆桨状态下展示 KAKUTEH7、Companion 和 UART4 接线。
3. 可视化 250 Hz IMU 与心跳数据。
4. 打开 USER2，展示 AI 指令进入；关闭 USER2，展示人工控制立即接管。
5. 主动断开 Companion，展示 100 ms CTBR 超时和控制权撤销。
6. 以“实验固件、拆桨测试、RC/failsafe 优先”安全声明收尾。

发布视频不得展示危险、违规或无人工接管的飞行，也不要暗示与 Betaflight 官方存在合作或背书关系。

