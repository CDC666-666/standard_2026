# MC02 RoboMaster 控制框架

更新日期：2026-11-30（Asia/Shanghai）。本 README 以用户撤回修改后的实际工程为准。

后续本工程的项目说明、接口约定、使用方法、验证结果和开发记录统一写在本文件中。

## 项目状态

目标是在达妙 MC02 控制板上，基于 STM32CubeMX 和 LibXR 搭建面向 RoboMaster 的下位机控制框架。

目前是已接入 LibXR 的基础裸机工程。用户已撤回此前 IMU 等未提交实现，计划重新编写 IMU。当前没有 IMU 模块、姿态解算、SPI2 配置或 XRobot 产品装配，不将撤回前的功能和测试结果记作当前已完成能力。

| 项目 | 当前核实结果 |
| --- | --- |
| 独立 Git 根 | `E:/workspace/02_my_projects/5_Frame_CDC/Standard/MC02` |
| 分支 | `main` |
| HEAD | `34333ca501fcbdc3129c7a44c418af36d0bd2ca9`，`Add EmberProbe MCU assistant skills` |
| 初始工程提交 | `833675d`，`Import MC02 CubeMX project with LibXR` |
| 远端仓库 | [CDC666-666/standard_2026](https://github.com/CDC666-666/standard_2026)；本机 origin 使用 SSH 地址 |
| 添加本文前的 Git 状态 | 工作树、暂存区及 LibXR 子模块均干净 |
| 本次改动 | 仅新增本 `readme.md`，不修改固件或恢复 IMU |

本次未 fetch，不据本机远端配置推断远端最新提交。`.agents` 技能资料已在 HEAD 中，不表示相关工具已经连接实板或完成硬件验证。

## 目录与职责

```text
MC02/
├── readme.md                   项目说明和后续开发记录
├── MC02.ioc                    CubeMX 配置入口
├── Core/                       生成的启动、时钟、中断等代码
├── Drivers/                    CMSIS 与 STM32 HAL
├── Middlewares/Third_Party/
│   └── LibXR/                  固定版本的 LibXR Git 子模块
├── User/
│   ├── app_main.cpp            LibXR 初始化及应用用户区
│   └── libxr_config.yaml       LibXR 生成配置
├── cmake/                      ARM 工具链及 CubeMX/LibXR 构建接入
├── CMakeLists.txt              固件构建入口
├── CMakePresets.json           Debug / Release 预设
├── STM32H723XG_FLASH.ld         链接脚本
├── .vscode/                    本机编译、烧录任务及工具配置
├── .agents/                    已提交的开发技能资料
└── build/                      被 Git 忽略的本机构建、工具环境和历史产物
```

当前没有 `Modules` 目录。`Standard/tools`、`Standard/tests` 位于本仓库外，本轮核对仍有撤回前的辅助脚本和测试源码；它们依赖的 IMU/模块文件已撤回，不能直接视为当前工程可用的生成与测试入口。本次不修改这些目录。

旧集中资料中的 `bsp-dev-mc02`、`dm02_test.ioc`、`User_File` 和旧模块能力属于历史阶段；本工程以实际 `MC02.ioc`、源码及本文件为准。

## 硬件和依赖基线

以下来自当前 IOC、生成源码、CMake 和 Git 子模块记录，尚不等于实板验收。

| 配置项 | 当前值 |
| --- | --- |
| 控制板目标 | 达妙 MC02 |
| MCU 配置 | STM32H723VGT6，LQFP100 |
| CPU 时钟 | HSI，64 MHz |
| 调试引脚 | PA13 / SWDIO、PA14 / SWCLK |
| 系统时基 | SysTick |
| 系统层 | `LIBXR_SYSTEM None`，未启用 RTOS |
| CubeMX 工程记录 | 6.17.0 |
| STM32Cube 固件包记录 | STM32Cube FW_H7 V1.13.0 |
| LibXR | v2.0.1，提交 `5161373dbe6d9d9fb1904d90e0ebd4344a44047a` |
| LibXR 生成器配置 | `generator: 6.0.1` |
| 语言 | 自有 C++20；生成 C/HAL 保留原语言 |
| 构建方式 | CMake ≥3.22、Ninja、ARM GCC |
| IOC 堆 / 栈预留 | 512 B / 1024 B，不代表运行峰值 |

当前未配置 IMU 使用的 SPI/CS，也未启用 CAN、UART、USB CDC、电机、加热或 Flash 数据库。IOC 中未启用外设的频率缓存字段不代表外设已接入。

LibXR 子模块来源为 [xrobot-org/libxr](https://github.com/xrobot-org/libxr)。克隆工程时需要同时初始化子模块；已有工作区无需重复恢复依赖。

```powershell
git submodule update --init --recursive
```

## 应用入口

启动链为 `Core/Src/main.c → User/app_main.cpp`。

当前 `app_main()` 创建 STM32Timebase，调用 PlatformInit，创建 STM32PowerManager，然后在用户代码区循环调用 `Thread::Sleep(UINT32_MAX)`。没有接入 XRobotMain 或业务模块。

`User/app_main.cpp` 由生成器管理，后续自有逻辑应放在标明的用户代码区或独立组件中，不直接修改用户区外的生成内容。重新设计 IMU 时先确定职责、依赖、采样/更新上下文、输出、单位/坐标、失效和并发边界，再实现。

## 编译与工具配置

VS Code 打开本 `MC02` 目录，使用现有“编译”按钮配置并构建 Debug。命令行在本目录使用以下 preset，名称区分大小写：

```powershell
cmake --preset Debug
cmake --build --preset Debug --parallel 4
cmake --preset Release
cmake --build --preset Release --parallel 4
```

命令行需先确保 CMake、Ninja、ARM GCC 可定位。当前 VS Code 配置包含以下本机路径，换机器或升级工具后需检查：

| 工具 | 配置路径 |
| --- | --- |
| CMake | `D:/Apps/Clion/CLion 2025.3.3/bin/cmake/win/x64/bin/cmake.exe` |
| Ninja | `D:/Apps/Clion/CLion 2025.3.3/bin/ninja/win/x64/ninja.exe` |
| ARM GCC 目录 | `D:/Apps/arm-gnu-toolchain-15.2.rel1-mingw-w64-x86_64-arm-none-eabi/bin` |
| OpenOCD | `C:/msys64/mingw64/bin/openocd.EXE` |

构建产物为 `build/Debug/MC02.elf`、`MC02.hex`、`MC02.bin`，Release 位于对应目录。

现有“烧录”任务先编译，再通过 CMSIS-DAP/SWD 1 MHz 写入、校验并复位。本次没有运行该任务，也没有重新构建或进行实板验证。

`build` 被 Git 忽略，撤回源码后仍保留旧日志、测试结果和 ELF。撤回前 IMU 的构建/测试通过不证明当前源码通过；使用固件前应重新构建，确认 ELF 与当前源码对应。

## 后续开发约定

- 项目 README、功能说明、当前状态及进展统一维护于本文件，不新增平行 README/STATUS。
- IMU 将重新编写；采集方案、接口、滤波算法、安装坐标、频率、温控和标定参数均待重新确定，不默认恢复撤回方案。
- 自有代码采用 C++，遵守项目 Google C++ 风格及明确补充；赋值、初始化和计算表达式按用户要求放在一个物理行内。生成代码、HAL 和第三方代码保留原风格。
- 测试与工具仍按用户原约定位于 `Standard/tests`、`Standard/tools`，与 MC02 平级；后续重新接入时先核对现有脚本与新源码的依赖关系及 Git 管理边界。
- 依赖、配置、生成、编译、烧录和实板验证分别记录；只写实际完成且有证据的结果。
- 保留现有现场，未获任务授权不烧录、驱动电机、提交或推送。

## 开发记录

### 2026-11-30：撤回后建立 README

用户撤回所有工程改动后，要求先检查 Git，仅添加 README，并准备重写 IMU。

本次核实独立根为 `Standard/MC02`，分支 `main@34333ca`；添加本文前工作树、暂存区及 LibXR 子模块干净。依据撤回后的源码、IOC、构建配置和 VS Code 配置填充本文，没有恢复 IMU、算法或模块配置，也没有修改其他文件、运行生成/构建、连接探针、提交或推送。

后续每次实质进展在此追加日期、适用分支/提交或未提交范围、改动、验证证据、未验证项和下一步，并同步更新上方对应章节。
