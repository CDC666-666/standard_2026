# MC02 RoboMaster 控制框架

> 2026-12-02 本轮硬件/采样配置更新见第5节。前文“本次只整理文档”、200 Hz采样及生成脚本仅恢复AHRS补丁的描述属于此前批次；当前以第5节、源码和配置为准。

## 1 项目概述

1. 本项目面向达妙 MC02 控制板，使用 STM32CubeMX、LibXR、XRobot 和 FreeRTOS 搭建 RoboMaster 下位机框架。当前独立工程为 `Standard/MC02`，代码仓库为 [CDC666-666/standard_2026](https://github.com/CDC666-666/standard_2026)。配置入口是 [MC02.ioc](./MC02.ioc)，应用入口是 [User/app_main.cpp](./User/app_main.cpp)，模块装配见 [User/xrobot.yaml](./User/xrobot.yaml)。

2. 目前已接入板载 BMI088、Madgwick 姿态解算、USART1 终端、IMU 持续温控及片内 Flash 标定存储。自有 IMU 适配位于 [User/Device/BSP/BMI088](./User/Device/BSP/BMI088)，官方模块由 `xrobot.lock` 固定版本。当前没有接入电机控制闭环，不能把参考 BSP 中的 CAN、USB CDC、彩灯等功能算作本工程已实现。

3. 当前温控目标为 **40°C**，PWM 上限 **25%**。编译期开关位于 [bsp_bmi088_config.h](./User/Device/BSP/BMI088/bsp_bmi088_config.h)，当前 `imu_heater_enabled = true`：首个有效采样后自动允许持续加热；`false` 禁止加热，串口命令也不能绕过。数据或控制心跳异常、温度达到45°C等故障会锁定停热。**185秒是静止标定流程时长，已不再是加热许可时限。** 参数与恢复条件见 [开发日志：IMU开发](./开发日志.md#5-imu开发)。

4. 终端使用 **USART1，115200 / 8N1**：板 PA9/TX 接3.3 V TTL适配器RX，PA10/RX接适配器TX，并共地。当前没有USB虚拟串口终端。常用命令：

   ```text
   imu status
   imu heater_off
   imu heater_on
   bmi088 show 1000 200
   ahrs show 3000 200
   bmi088 list_offset
   bmi088 cali
   ```

   `heater_on`需要代码使能、数据有效且温度不高于42°C；`cali`约185秒，需要全程静止，结束时可能写入Flash。详细命令和调试边界见[开发日志](./开发日志.md)。

5. 文档核对日期为 **2026-12-02（Asia/Shanghai）**，本地代码基线为 `main@fde7ef8`：IMU持续温控提交为 `35d7a33`，FreeRTOS集成提交为 `fde7ef8`；本次只整理文档，没有提交或推送。既有记录包含软件构建/回归及部分实板只读观测，尚未完成当前修复版的40°C连续恒温、完整姿态精度、实时性和掉电保持验收。构建产物、历史已烧录固件及当前源码分别核对，不能据某次旧温度读数认定新版已通过实板验证。

README维护项目入口和当前使用说明；主题设计、待办、验证批次和历史过程统一记录在[开发日志.md](./开发日志.md)。

## 2 开发环境

- 代码生成器：STM32CubeMX **6.17.0**，STM32Cube FW_H7 **V1.13.0**；生成时保留固定SDK和用户区。
- 编辑器与构建：VS Code；CMake、Ninja使用本机CLion **2025.3.3**附带版本。
- 交叉编译器：ARM GNU Toolchain **15.2.rel1**；主机测试使用MinGW **15.2.0**。
- 模块工具：xrobot CLI **1.0.1**、libxr CLI **6.0.1**，现有Python环境位于 `build/tooling-env`。
- 固定依赖：LibXR **v2.0.1 / 5161373**；BMI088 **3c212243**；MadgwickAHRS **e98a223**。BMI088含持续温控局部补丁，AHRS含零梯度保护补丁，不能只靠锁文件恢复后就直接构建。
- 任务调度：FreeRTOS **V10.6.2**、CMSIS-RTOS V2、heap_4；启动与内存说明见[开发日志第7章](./开发日志.md#7-freertos与任务调度)。
- 调试：CMSIS-DAP、OpenOCD、EmberProbe；本机探针配置见 [.vscode/daplink.cfg](./.vscode/daplink.cfg)，构建/调试任务见 [.vscode/tasks.json](./.vscode/tasks.json)。不要把插件历史连接信息当作本轮已连接实板。
- 数据观察：USART1终端及EmberProbe变量/波形；当前输出限5 Hz，不能据显示频率推断200 Hz采样每帧均完整。

测试源码和辅助工具分别放在兄弟 `Standard/tests`、`Standard/tools`，不在MC02独立Git根内。备份或换机时须另外带上它们和补丁资源；只克隆MC02仓库不能完整恢复当前工具链。

在本工程目录中可执行以下软件操作；先按本机安装位置配置ARM GCC、CMake和Ninja的PATH：

```powershell
# 默认预览生成计划
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py
# 获取模块、恢复两份授权补丁，再生成应用入口
& build/tooling-env/Scripts/xrobot.exe setup --frozen
& build/tooling-env/Scripts/python.exe ../tools/apply_official_ahrs_patch.py
& build/tooling-env/Scripts/python.exe ../tools/apply_bmi088_temperature_patch.py
& build/tooling-env/Scripts/xrobot.exe gen
cmake --preset Debug
cmake --build --preset Debug --parallel 4
cmake --preset Release
cmake --build --preset Release --parallel 4
```

完整CubeMX重新生成需要显式使用 `official_regenerate.py --apply`，并复核生成差异及两份模块补丁。当前脚本内部只自动恢复AHRS补丁，完成后仍需核对BMI088补丁并重新运行 `xrobot gen`，不能跳过构建摘要检查。详细路径、历史验证命令及限制见[开发日志第1章](./开发日志.md#1-杂项)和[第8章](./开发日志.md#8-软件验证与实板验收)。

## 3 达妙板相关文档

- [达妙MC02官方资料与例程](https://gitee.com/kit-miao/dm-mc02)。

## 4 xrobot相关文档
- [LibXR / XRobot官方文档](https://xrobot.work/)。项目仓库https://github.com/xrobot-org
  固定依赖版本、板卡引脚、坐标与单位、温控、Flash和验收记录见[本项目开发日志](./开发日志.md)。
- STM32 Flash 数据库代码生成说明（重点看 flash_map.hpp 和使用示例）： https://xrobot-org.github.io/docs/code_gen/stm32/stm32-code-gen-flash
- Database 闪存数据库中间件文档： https://xrobot-org.github.io/docs/basic_coding/middleware/database
- 学习路径指导https://xrobot.work/XRobot-Onboarding/
- 项目约定：[C++编码规范](../../../readme/框架/CPP_STYLE.md)、[单位、坐标与组件约定](../../../readme/框架/SYSTEM_CONVENTIONS.md)。

## 5 480 MHz、SPI2 DMA与IMU采样配置（2026-12-02）

本轮从实际 `main@fde7ef8` 工作树核实并修改，未提交或推送。原有两份文档的未提交整理内容保留；完整配置、文件清单、来源、验证和实板待办见[开发日志9.5节](./开发日志.md#95-2026-12-02按dm02_test对齐时钟spi-dma和imu参数)。

| 项目 | 修改前 | 当前配置 |
|---|---|---|
| CPU / AHB / APB | HSI 64 / 64 / 64 MHz | HSE 24 MHz经PLL，480 / 240 / 120 MHz |
| 电压档位 / Flash等待 | VOS2 / 1 WS | VOS0 / 3 WS |
| SPI2 | Mode 3、8 bit、MSB、4 Mbit/s，轮询 | 同一模式，PLL3P 80 MHz / 8 = 10 Mbit/s，RX/TX DMA |
| 加速度 | ±6 g、200 Hz、OSR4、20 Hz带宽 | ±24 g、1600 Hz、OSR4、145 Hz带宽 |
| 陀螺仪 | ±500°/s、200 Hz / 23 Hz | ±2000°/s、2000 Hz / 230 Hz |
| TIM3加热PWM | 64 MHz / 2133，约30 kHz | 240 MHz / 8000 = 30 kHz |
| USART1 / HAL / RTOS | 115200 / TIM6 1 ms / 1 kHz | 保持；TIM6按新时钟计算PSC=239、ARR=999 |

OSR4带宽随ODR变化；145 Hz来自[Bosch BMI088数据手册Rev1.9表8](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi088-ds001.pdf)。仍由陀螺仪低有效下降沿唤醒线程，先读陀螺仪，再突发读取加速度及温度；没有双独立触发或125 μs解算任务。1600 Hz加速度不能解释为每次2000 Hz陀螺仪触发都得到全新加速度，未实现同步采样。

SPI2 RX/TX分别使用DMA2 Stream3/4、DMAMUX请求39/40，中断优先级均为5。LibXR收发缓冲区各32字节、32字节对齐，位于RAM_D2的`.dma_spi`段；Debug/Release ELF中TX=`0x30000280`、RX=`0x300002A0`。DMA阈值为3，实际7字节陀螺仪与20字节加速度/温度事务均走DMA，短初始化访问继续轮询。固件没有新增D-cache启用；Flash固件边界仍为`0x080C0000`，原标定存储预留保持。

当前有效生成入口仍是兄弟`Standard/tools/official_regenerate.py`，现已只读检查两份现有补丁和固定提交、使用`--frozen --offline`并校验依赖字节，不会主动重置/重打补丁。旧`regenerate.py`/`xrobot_project.py`包含已移除本地IMU模块的历史入口，不用于当前应用生成。

```powershell
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py          # 命令计划预览
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply  # 隔离CubeMX、备份/差异、官方生成与校验
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py  # 完成Debug/Release构建后检查
```

Debug和Release编译/链接及XRobot摘要检查通过；第二、第三轮完整生成均零字节差异。现有温控、安全门控、IMU契约和AHRS回归通过，AHRS数值测试保留200 Hz并增加2000 Hz时间步，容差未放宽。依赖、现有补丁与只读参考工程前后核对无变化。报告位于`build/software-checks/software-checks.json`，本轮基线和审计位于`build/alignment-20261202/`。

已知工具显示差异：libxr 6.0.1的`.config.yaml`将DMA `mem_inc`显示为false，原因为解析器比较`ENABLE`而IOC值为`DMA_MINC_ENABLE`；IOC和生成HAL初始化均已独立核对启用。未修改生成器安装包，验证报告明确保留该差异。

**本轮未连接或操作实板。** 待验证HSE/PLL实际启动与时钟、SPI时序及DMA完成/错误路径、2000 Hz触发下丢样和解算延迟、115200终端、PWM/时基、温控及姿态精度。范围扩大和滤波带宽提高会改变分辨率、噪声与负载；软件通过不代表实板采样、温控或姿态验收通过。
