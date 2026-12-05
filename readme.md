# MC02 RoboMaster 控制框架

> 2026-12-05 当前选中 [helm_infantry.yaml](User/RobotConfig/helm_infantry.yaml)，可切换到原样保留的 [omni_infantry_3.yaml](User/RobotConfig/omni_infantry_3.yaml)。在 MC02 本地 `main@632d53e` 的工作树中，接入 QDU 舵轮哨兵的底盘和功率配置，同时沿用步兵的 IMU、云台、遥控及裁判系统。当前舵向为 GM6020，M3508 舵向与光电门回零留给后续改装。第 2.2 节记录全向轮配置，第 4 节开头及第 5–9 节保留以前批次的验证。

## 1 当前工程与调用方式

实际代码及 Git 根为 `Standard/MC02`，远端是 [standard_2026](https://github.com/CDC666-666/standard_2026)。2026-12-03 按功能分类的基础提交见第 4.4 节。XRobot 按选中的 YAML 生成 `User/xrobot_main.hpp`。舵轮配置构造 20 个实例，全向轮配置构造 16 个实例。

- [MC02.ioc](MC02.ioc)、[User/libxr_config.yaml](User/libxr_config.yaml) 和 [User/app_main.cpp](User/app_main.cpp) 提供板级入口。沿用现有板级配置，DR16 接 UART5，裁判系统接 USART1，BMI088 用 SPI2 和 TIM3 CH4。
- `Chassis<Helm>` 接四个轮向和四个舵向电机，并使用哨兵的底盘与功率参数。云台在底盘前构造，先创建 Helm 订阅的 `yawmotor_angle` Topic。SuperPower 继续绑定 CAN1。
- 沿用步兵的 DR16 拨杆和 Q/E 按键行为，底盘事件切换到 `Helm::ChassisMode`。为保留原有断联和接管行为，CMD 的掉线及上线事件均请求底盘 RELAX。Helm 原有掉线回调只会调用 `Relax()`，不会修改底盘模式。
- [User/xrobot.yaml](User/xrobot.yaml) 保留 CMD、DR16、Referee、BMI088 和 AHRS 五实例，可用于底层软件验证。当前应用采用已选中的 `helm_infantry.yaml`。

2026-12-05 将 13 个 XRobot 模块和 LibXR 源码纳入 MC02 主仓库。模块提交来源见 [xrobot.lock](xrobot.lock)，LibXR 提交来源见 [cmake/LibXR.version](cmake/LibXR.version)。`Helm.hpp`、`Omni.hpp` 等文件现在直接由 MC02 的 Git 跟踪，现有三处 Omni 注释已保留。原模块的 Git 元数据备份在本机 `build/vendor-git-backup-20261205/`，其中的恢复清单记录了各模块原提交。LibXR 子模块原 Git 历史仍保存在主仓库的 Git 元数据里。

## 2 参数与固定版本

### 2.1 当前舵轮配置（2026-12-05）

底盘、8 个底盘电机和功率参数取自 [上游 sentry.yaml](https://github.com/QDU-Robomaster/bsp-dev-c/blob/c7a6c1057d72bf945e52e0a19cdd79c659da84de/User/RobotConfig/sentry.yaml) 的固定提交。已核对[本地参考原件](../tools/references/sentry.yaml)与上游 Git blob `16c7bf0712ff1be40cd98bdfd46e4a6573d824f1` 一致。步兵公共配置仍以同提交的全向步兵模板为来源。13 项 XRobot 依赖及 LibXR 固定提交保持，生成不需要新增模块。舵向及轮向布局为软件配置，实际插头、线序和机械轮序需按实物核对。

| 部件 | 电机与总线 | 反馈 ID |
|---|---|---|
| 轮向 0–3 | M3508 × 4，CAN1；2 号反向 | `0x204`、`0x201`、`0x202`、`0x203` |
| 舵向 0–3 | GM6020 × 4，CAN3；均未反向 | `0x208`、`0x205`、`0x206`、`0x207` |
| 云台 Pitch | GM6020，CAN2 | `0x205` |
| 云台 Yaw | DM4310，CAN2，控制 ID `0x005` | `0x015` |

上游舵向在 CAN2，其中一台与现有 Pitch 都用 `0x205`。本工程把四台舵向电机绑定到已有的 CAN3。两套配置沿用各自的实例 ID 和电机 CAN ID，上车时按对应车型核对。轮半径 0.07 m、轮心距 0.31 m、减速比 14、静态功耗 5.5 W 以及舵向和轮向 PID 均为哨兵参考值。Helm 使用 2048 B 控制栈和 2 ms 周期。以上参数没有按本车现场标定。

固定版 `Helm.hpp` 内置哨兵四个舵角零位，读取舵电机单圈绝对角度，舵向功率分支也按 GM6020 的模型计算。换 M3508 加光电门时，需要根据实际总减速比和方向换算舵轮角、逐轮标定机械零位，并在回零前约束驱动输出。舵向力矩换算和功率模型也需要随电机类型更新。当前固件使用真实 CAN 绑定，本轮仅进行了软件验证，尚未验证带电运行、零位或失联停止时序。

软件验证在 `build/helm-20261205/` 的隔离工作树进行。固定依赖冻结离线 setup、Helm 生成、ARM Debug 和 Release 编译链接均通过。Flash 分别为 171004 B 和 127908 B，DTCM 分别为 83704 B 和 83656 B，RAM_D2 均为 1344 B。DTCM 总量已包含 64 KiB FreeRTOS 堆池，实际栈与堆余量仍需上板测量。

配置核对验证了 20 个实例、13 条事件绑定、每条 CAN 总线内电机反馈 ID 唯一和双 ELF 中的 Helm 线程。板级、SDK 字节、CAN、USART1/裁判和 UART5/DR16 核对通过。固定版 Helm 消费裁判底盘数据，未链接全向轮的裁判 UI 发送路径。主机 CAN、DR16、裁判回归共 7 项通过，Python 再生成测试 4 项通过。隔离构建保留 LibXR 关于 FreeRTOS 软件定时器的既有编译提示。

该次舵轮验证使用固定提交的隔离副本，日志见 `build/helm-20261205/`。原工作区的 `Omni.hpp` 有三处注释，现随主仓库源码保留。

### 2.2 全向轮步兵配置

参数来源为[上游 omni_infantry_3.yaml](https://github.com/QDU-Robomaster/bsp-dev-c/blob/c7a6c1057d72bf945e52e0a19cdd79c659da84de/User/RobotConfig/omni_infantry_3.yaml)及同提交的 `xrobot.lock`。本项目的 [omni_infantry_3.yaml](User/RobotConfig/omni_infantry_3.yaml) 与提交 `632d53e` 的 Git 内容一致，上游原件保存在 `../tools/references/`。

| 项目 | 全向步兵基线值 |
|---|---|
| BMI088 | 2000Hz/532Hz陀螺带宽、1600Hz加速度、±2000°/s、±24g；rotation=(1,0,0,0)，采样栈2048B |
| 温控 | 目标45°C，PID `{.p = 0.35}`，省略字段采用上游PID默认；驱动最终夹紧0..1，不再有25%自有硬限幅或独立超温/数据心跳锁定 |
| AHRS | beta=0.05，栈2048B；使用原始上游实现，零梯度局部补丁已撤下 |
| DR16 / Referee | 各1536B接收栈，MEDIUM；UART5/USART1硬件设置保持 |
| 底盘PID | follow P=10且cycle=true；vx/vy/omega P各300；四轮速度P=0.05、out_limit=5；其余字段与模板一致 |
| 云台PID | yaw角度P=14且cycle=true、角速度P=4.8；pitch角度P=13.5且cycle=true、角速度P=3.58/D=0.01 |
| 机构与零位 | 轮半径0.065m、轮心距0.26m、减速比15.7647；pitch_zero=0.5332rad、yaw_zero=2.8879559rad及全部限位、惯量、前馈字段原样采用模板 |
| 电机与功率 | 四个M3508/一个GM6020/一个DM4310；CAN/ID/reverse与模板一致；DM不再采用dm02_test协议改写，DM4310量程恢复±6.283185rad/±30rad/s/±10N·m，反馈ID=0x10+控制ID；SuperPower CAN1，静态功耗4.5W |

全部13模块提交见 [xrobot.lock](xrobot.lock)。本次与此前不同的3项为：BMI088=`e4e64d705f5b61685e629a91e123ad2febe75fc7`、Gimbal=`0dd0ca73d4944b26299e2fb58ff3c82631902788`、DR16=`4eedae8f49954ba676db21b63370a27410d10fa4`。LibXR继续为v2.0.1/`5161373dbe6d9d9fb1904d90e0ebd4344a44047a`，其他模块提交与所选整车锁一致。BMI088、AHRS、Chassis、Gimbal、SuperPower、DMMotor的6份旧局部补丁和恢复入口均退出使用，不再执行历史补丁命令。

## 3 生成、构建与检查

工具固定为 XRobot 1.0.1、libxr 6.0.1、CubeMX 6.17.0 / FW_H7 V1.13.0、ARM GNU 15.2.rel1。CMake/Ninja 使用本机 CLion 2025.3.3 附带版本。配置 PATH 后从 MC02 执行，两个车型的生成命令选一个，再重新编译，固件将使用该车型。

```powershell
$env:PYTHONUTF8 = '1'
& build/tooling-env/Scripts/python.exe cmake/generate_xrobot.py --check
& build/tooling-env/Scripts/python.exe cmake/generate_xrobot.py -c User/RobotConfig/helm_infantry.yaml
# 切到全向轮时改用下面这一行
# & build/tooling-env/Scripts/python.exe cmake/generate_xrobot.py -c User/RobotConfig/omni_infantry_3.yaml
cmake --preset Debug
cmake --build --preset Debug --parallel 4
cmake --preset Release
cmake --build --preset Release --parallel 4
& build/tooling-env/Scripts/python.exe ../tools/verify_upstream_modules.py
& build/tooling-env/Scripts/python.exe ../tools/verify_vehicle_config.py
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py
```

2026-12-05 复验车型切换时，冻结离线 setup 同时检查了两份车型和五实例基础配置。随后依次选中全向轮和舵轮，分别通过 Debug、Release 编译链接以及车型和裁判接口检查。日志在 `build/helm-20261205/switch-profiles/`。

克隆 MC02 即取得依赖源码。CMake 需要安装 `xrobot==1.0.1` 的 Python，优先使用本机工程的 `build/tooling-env`，也可用 `-DPython3_EXECUTABLE=<Python绝对路径>` 指定。首次配置时 CMake 生成模块构建清单和缺失的入口头文件，默认使用 `User/xrobot.yaml`。切换车型或修改生成依赖后，用上述命令重新生成。LibXR 的生成摘要检查仍生效。构建产物、工具环境、生成头及生成的模块清单保留在 Git 忽略范围。

2026-12-05 在 `main@2414768` 的本地工作区复验 VS Code 的 `MC02: 编译` 任务（`Ctrl+Shift+B`），成功生成 `build/Debug/MC02.elf`。配置和编译任务在 `.vscode/tasks.json` 中直接使用本机 CLion 自带 `cmake.exe` 的绝对路径，STM32Cube 扩展写入的 `cmake.cmakePath` 由 CMake Tools 使用。当时使用的上游独立源码校验会拦截纯排版变动，复验通过后保留了历史记录。

只重新生成平台对象可运行 `build/tooling-env/Scripts/libxr.exe stm32 setup -d . --xrobot`，随后重跑 `cmake/generate_xrobot.py -c <车型配置>`。完整 CubeMX 入口为 `../tools/official_regenerate.py`，默认预览，`--apply` 隔离生成并备份后应用。再生成前后核对依赖文件的内容和来源版本。本次舵轮接入只运行 XRobot 车型生成，未运行 CubeMX 或 LibXR 平台再生成。

软件回归入口为 `../tools/run_vehicle_checks.py`，按 XRobot 当前选中的车型执行。首次没有生成头时使用清单中的 `helm_infantry.yaml`，日志按车型写到 `build/vehicle-checks/`。原有全向轮批次的 18 条命令日志仍在 `build/upstream-alignment-20261203/checks/`。它运行双ARM构建、来源/字段/硬件检查、现有CAN/DR16/Referee主机测试及Python检查；主机测试目录需先按本机CMake/MinGW配置。已移除只适用于自有保护层及达妙参考补丁的测试，原件与改前现场在 `build/upstream-alignment-20261203/before`。

克隆 MC02 可以独立生成及编译固件。主机测试、完整 CubeMX 再生成和参考比对仍使用兄弟目录 `Standard/tests` 与 `Standard/tools`，需要这些额外功能时另行提供对应目录。

## 4 全向步兵基线的软件验证与实际限制（2026-12-03）

上游整车对齐批次的Debug/Release均编译链接通过，Flash使用177092/132780B，DTCM使用83096/83048B，RAM_D2均1344B。已验证13模块与模板锁定提交一致且源码干净、现有16实例全部参数逐字段一致（仅6个硬件名称映射和未装配设备的事件过滤），固件不再链接Bmi088Runtime或InhibitedCan。2476个底层配置及依赖文件摘要均与改前一致。18条软件检查在CAN旧预期修正后全部通过，初次17/18及定向复验记录均保留在 `build/upstream-alignment-20261203/final-verification.json`，详见开发日志本批记录。

该批全向轮产物包含真实底盘/云台任务、CAN发送、超电控制及裁判UI发送路径，**已不再是禁发固件**；本轮没有执行目标固件，也没有新实板验收。与选定上游模板一致，不等于本车零位、限位、PID、量程或温控已验证。尤其DM恢复上游量程后，实际电机固件设置仍需匹配。

为保持源码一致，本轮保留上游已知限制：DM位置解码有符号转换、位置/速度模式使用基础ID且速度帧DLC=8、Update无反馈仍返回OK；AHRS零梯度数值风险；SuperPower无基于时间的反馈超时及原共享状态实现；云台线程在事件绑定完成前创建。三项CAN `upstream_known_*` 主机审计通过表示成功复现已知缺陷，不表示这些缺陷已修复。Release仍显示上游Referee::FillCharacter两处strnlen边界警告，未屏蔽或改写源码。

MC02板卡资料：[达妙官方资料](https://gitee.com/kit-miao/dm-mc02)；生态资料：[XRobot官方文档](https://xrobot.work/)。当前需求、实施与验证过程继续维护在[开发日志](开发日志.md)。

### 4.1 IMU底层与dm02_test对比及后续对齐（2026-12-03）

对比源为本地 `../../dm02_test` 的IOC、生成HAL及User_File驱动，当前为main@686f992的未提交工作树。两边MCU同为STM32H723VG；HSE24MHz、CPU480MHz、AHB240MHz、APB120MHz、VOS0/Flash3WS相同。这里的“相同”指源码配置，未测硬件波形或实际任务频率。

| 项目 | dm02_test参考 | 当前MC02 | 判断 |
|---|---|---|---|
| SPI2时钟/格式/引脚 | PLL3P80MHz÷8=10MHz，Mode3/8bit/MSB；PB13/PC1/PC2_C | 相同；全部SPI2 HAL Init字段一致 | 没有降速 |
| SPI2 DMA | DMA2 Stream3 RX、Stream4 TX；NORMAL、字节、内存递增、LOW；RX FIFO FULL、TX无FIFO | 全部DMA Init字段一致 | 没有降级 |
| SPI/CS GPIO速度档 | VERY_HIGH | VERY_HIGH（本批由LOW对齐） | IOC配置并通过正式流程生成；见4.3 |
| I-Cache/D-Cache | 启动显式开启I-Cache；未开启D-Cache | 启动开启I-Cache，D-Cache关闭（本批对齐） | CubeMX生成；双ELF反汇编核对，见4.3 |
| 加速度 | ±24g/1600Hz，ACC_CONF=0xAC，Normal带宽XY280Hz/Z245Hz | 同量程/ODR；0x8C，OSR4带宽145Hz | 当前滤波更强、带宽更窄，不是采样率变低 |
| 陀螺仪 | ±2000°/s、2000Hz；0x81忽略只读bit7后=0x01，实际230Hz带宽 | 同量程/ODR，0x00=532Hz带宽 | 当前带宽更宽；参考注释“532Hz”与寄存器值不符 |
| 采样/解算触发 | 两传感器分别ready，10us检查SPI调度，125us检查EKF更新 | 陀螺仪中断唤醒线程，依次DMA读两传感器并发布，AHRS按gyro消息更新 | 架构不同；125us轮询不等于8kHz新样本，当前目标gyro2kHz仍需实测 |
| SPI收发缓存 | 各512B | 各32B；当前gyro/accel含地址事务7/20B | 单次事务容量充足；缓存字节数不能当吞吐率比较 |
| PB1/TIM3 CH4加热PWM | 240MHz÷240÷10000=100Hz | 240MHz÷1÷8000=30kHz，模块亦设置30kHz | 当前频率更高，与IMU采样速率无关 |
| SPI/DMA/EXTI IRQ | 0 | 5 | 当前FromISR路径受FreeRTOS阈值5约束，不能照抄0 |

Bosch BMI088 Rev1.9的表8、5.5.6节及SPI表12支持上述滤波/寄存器解码与10MHz上限：[官方数据手册](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi088-ds001.pdf)。参考加速度“无滤波”注释也不能覆盖Normal实际低通带宽。加速度1600Hz、陀螺仪2000Hz不同步，不能声称每次gyro触发都获得新accel。

SPI LOW并不能直接判定10MHz失效：[ST DS13313 Rev5](https://www.st.com/resource/en/datasheet/stm32h723vg.pdf)表54的速度00在VDD2.7–3.6V、负载30/50pF条件下给出12MHz上限，但实际setup/hold、边沿、走线及探头负载仍须验证；提高GPIO档位也会改变振铃/EMI。本批已按参考开启I-Cache并对齐SPI/片选GPIO档位（见4.3）；仍未测本板波形或性能，不提高SPI到BMI088规格之外。

### 4.2 CAN底层与dm02_test对比（2026-12-03，只读核对）

| 项目 | dm02_test参考 | 当前MC02 | 判断 |
|---|---|---|---|
| 三路CAN时钟/格式 | 120MHz，Classic、Normal、自动重发 | 相同 | 无降级 |
| 标称时序 | BRP3、TSEG1=29、TSEG2=10、SJW10 | 相同，1Mbit/s，采样点75% | 无降速 |
| 单路RX/TX容量 | RX16帧、TX FIFO8帧 | 相同；另有LibXR软件TX队列8项 | 没有缩小硬件FIFO |
| 接收FIFO | 三路均FIFO0 | CAN1 FIFO0；CAN2/3 FIFO1，每路仍16帧 | 适配固定LibXR路由，不能据FIFO编号判断高低 |
| Message RAM偏移（字） | 0/853/1706，实际各占97字 | 0/128/256，实际各占99字（多1扩展过滤项） | 只是分区更紧凑，当前不重叠，不是缩容量 |
| 过滤项 | 每路标准1、扩展0 | 每路标准1、扩展1；使用LibXR默认接收策略 | 策略差异；无用帧更多时需评估IRQ负载 |
| 引脚/速率档 | CAN1 PD0/PD1，CAN2 PB5/PB6，CAN3 PD12/PD13；LOW | 相同 | 无差异 |
| NVIC优先级 | 各0 | 各5 | 与RTOS/驱动执行上下文配合，不单独照抄0 |

两边生成层均有三路HAL初始化；参考Task_Init当前仅调用CAN_Init(&hfdcan1, ...)，本工程app_main实际构造三路STM32CANFD并启动。配置项存在不代表参考三路都已在业务中运行。

结论：CAN没有发现比参考更低的硬件速率/容量，无证据支持盲目升频或增大FIFO。应实测总线占用、RX丢帧、发送队列满、错误计数及控制延迟后再判断余量。此轮对比时未改IOC或固件；随后用户明确要求对齐I-Cache和SPI电气边沿档位，现已完成（见4.3）。不同采样/滤波架构下的实际时延仍需实测。原始只读对比JSON及源文件摘要保留在 `build/dm02-comparison-20261203/comparison.json`。

### 4.3 按XRobot流程对齐SPI GPIO与启动I-Cache（2026-12-03）

用户在上述对比后明确要求这两项与dm02_test一致，并按XRobot项目方法修改。范围限定为SPI2及两路片选GPIO速度档、启动I-Cache；不修改模块算法/参数、SPI分频、DMA、NVIC、CAN或D-Cache策略。

- [MC02.ioc](MC02.ioc)配置 `CORTEX_M7.CPU_ICache=Enabled`、`CPU_DCache=Disabled`；PB13/SCK、PC1/MOSI、PC2_C/MISO、PC0/加速度片选、PC3_C/陀螺仪片选均设 `GPIO_SPEED_FREQ_VERY_HIGH`，与本地参考IOC逐项一致。
- 修改入口是IOC；运行 `build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply`，由隔离CubeMX生成Core，再执行官方LibXR平台生成、冻结离线XRobot setup及车型gen。没有手补生成的Core文件、修改工具安装包或上游模块。
- 第一次成功生成目录为 `build/official-regenerate-3oe_t5it`，仅Core/Src/main.c、spi.c、gpio.c有预期差异；第二次 `build/official-regenerate-a5w6wfrz/diff.json=[]`，所有设置可稳定再生成，模块/LibXR及锁文件保持。
- 当前启动顺序为MPU_Config→SCB_EnableICache→HAL_Init，与参考同样在HAL_Init之前开启I-Cache；D-Cache不启用。现有采样检查同步验证IOC、三组GPIO生成代码及Cache启动顺序。
- Debug/Release构建、官方摘要门禁、集成/车型/CAN检查通过；两个ELF反汇编均确认在HAL_Init之前置SCB.CCR.IC（bit17）。当前Flash177156/132844B（各增加64B），DTCM83096/83048B、RAM_D2均1344B，未增加任务或缓存区。

改前备份、两次成功生成及首轮受限执行失败日志、定向检查、双ELF反汇编和源码审计统一位于 `build/spi-cache-alignment-20261203/`。本轮没有烧录、运行实板、提交或推送；GPIO波形、执行时间及改进幅度尚无实测结论。


### 4.4 当前改动审查与功能分类提交（2026-12-03）

按用户明确的全向轮步兵约定，本批34个文件按功能分类提交，共用文件按内容分离；提交名采用 `type(scope): 简短中文摘要`。从底层到上层整理为6类：三路CAN及电机依赖、DR16遥控接收、USART1裁判通信与终端退出、SPI GPIO与I-Cache、上游整车/IMU装配及补丁退出、项目文档。IOC、启动、中断、平台配置、模块请求/锁和app_main等共用文件按各功能块分别纳入对应提交。此前误建的34个单文件本地提交已由本轮分类链替代，未推送；原引用保留供恢复。验证对象为完整提交链末端，未逐个验收中间提交。

本轮审查没有改写上游模块或固件逻辑。核对三路1Mbit/s CAN时序、每路99字且互不重叠的Message RAM、FIFO路由、UART5 100000/8E1 RX、DMA内存及IRQ优先级5、USART1裁判缓冲、I-Cache启动顺序、旧封装引用清除和16实例配置。固定SDK的140个文件逐字节一致，13模块及LibXR固定提交和干净状态通过检查。

验证使用xrobot1.0.1、libxr6.0.1及当前固定ARM工具链。Debug/Release重新配置及 `--clean-first` 全量编译链接均通过；Flash分别177156/132844B，DTCM83096/83048B，RAM_D2各1344B。现有18条软件检查全部退出0，包含冻结离线setup、车型生成、硬件/模块/车型校验、CAN4项/DR161项/裁判2项主机测试及4项Python测试。正式再生成工具本轮只运行计划预览，没有重跑CubeMX或操作硬件。日志保存于 `build/code-review-20261203/`，分类映射与重组审计保存于其 `classified/` 子目录，该目录为本机忽略产物，不随Git交付。

审查确认仍存在以下限制；测试通过不表示已修复：

- AHRS零梯度分支仍直接计算 `1/sqrtf(0)`，随后0乘Inf可将姿态污染为NaN；旧零梯度补丁本批已退出。
- BMI088直接温控已没有原独立失鲜/超温锁定或25%占空比上限，目标45°C、输出0..1；断流时不能依赖旧保护层停热。
- DMMotor位置符号转换、速度帧DLC及无反馈仍返回OK的问题继续保留；三项 `upstream_known_*` 测试验证的是缺陷可复现。
- 底盘/云台控制线程和真实CAN发送已启用，构造期线程与事件注册顺序、超电反馈超时/共享状态等仍采用上游行为；本车PID、零位、量程、温控及任务时序未实板验收。
- 全量Release仍有Referee `strnlen` 上限30大于调用方7/16字节对象的两处警告；LibXR同时提示FreeRTOS软件定时器资源开销。未屏蔽警告。
- 新CMake校验依赖兄弟 `Standard/tools` 及其来源快照；它们和 `Standard/tests` 不在MC02独立Git根内。本轮仅提交MC02，完整换机恢复必须另外交付这些目录。

---

## 历史资料：第5–9节

以下保留此前批次的原始记录。涉及40°C/25%、独立保护、零控制栈、CAN永久阻断、补丁恢复及dm02_test达妙改写的内容均已由上方2026-12-03当前状态替代；旧命令、旧路径不作为当前操作入口。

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

SPI2 RX/TX分别使用DMA2 Stream3/4、DMAMUX请求39/40，中断优先级均为5。LibXR收发缓冲区各32字节、32字节对齐，位于RAM_D2的`.dma_spi`段；Debug/Release ELF中TX=`0x30000280`、RX=`0x300002A0`（该批历史地址；USART1扩容后的地址见第8节）。DMA阈值为3，实际7字节陀螺仪与20字节加速度/温度事务均走DMA，短初始化访问继续轮询。固件没有新增D-cache启用；Flash固件边界仍为`0x080C0000`，原标定存储预留保持。

当前有效生成入口仍是兄弟`Standard/tools/official_regenerate.py`，现已只读检查两份现有补丁和固定提交、使用`--frozen --offline`并校验依赖字节，不会主动重置/重打补丁。旧`regenerate.py`/`xrobot_project.py`包含已移除本地IMU模块的历史入口，不用于当前应用生成。

```powershell
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py          # 命令计划预览
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply  # 隔离CubeMX、备份/差异、官方生成与校验
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py  # 完成Debug/Release构建后检查
```

Debug和Release编译/链接及XRobot摘要检查通过；第二、第三轮完整生成均零字节差异。现有温控、安全门控、IMU契约和AHRS回归通过，AHRS数值测试保留200 Hz并增加2000 Hz时间步，容差未放宽。依赖、现有补丁与只读参考工程前后核对无变化。报告位于`build/software-checks/software-checks.json`，本轮基线和审计位于`build/alignment-20261202/`。

已知工具显示差异：libxr 6.0.1的`.config.yaml`将DMA `mem_inc`显示为false，原因为解析器比较`ENABLE`而IOC值为`DMA_MINC_ENABLE`；IOC和生成HAL初始化均已独立核对启用。未修改生成器安装包，验证报告明确保留该差异。

**本轮未连接或操作实板。** 待验证HSE/PLL实际启动与时钟、SPI时序及DMA完成/错误路径、2000 Hz触发下丢样和解算延迟、115200终端、PWM/时基、温控及姿态精度。范围扩大和滤波带宽提高会改变分辨率、噪声与负载；软件通过不代表实板采样、温控或姿态验收通过。

## 6 三路经典CAN与上游电机模块（2026-12-02）

本节覆盖此前自有CanRuntime、MotorInbox、DjiMotor、DjiCanGroup和DmMotor方案。按用户最新要求，CAN收发以固定LibXR开源驱动为准，电机协议采用QDU-Robomaster的XRobot第三方模块。当前基于`main@686f992`的未提交工作树；未创建电机运行实例、未烧录或驱动电机。

### 6.1 当前调用链与版本

```text
MC02.ioc → CubeMX/HAL初始化 → LibXR::STM32CANFD
                              ↓ LibXR::CAN& can1/can2/can3
                     第三方DMMotor / RMMotor
                              ↓ Update / GetFeedback / Control
                       后续产品控制任务（尚未装配）
```

XRobot负责模块依赖、锁定提交和实例装配；实际CAN收发、发送队列、中断回调、报文分发和bus-off处理由LibXR负责。没有自行重写HAL回调或LibXR驱动，也不再运行自有CAN重配置层。外设仍需MC02自己的引脚、时钟、FIFO、Message RAM和FreeRTOS中断配置，不能由通用模块推断硬件参数。

| 依赖 | 固定提交 | 职责 |
|---|---|---|
| [LibXR v2.0.1](https://github.com/xrobot-org/libxr/tree/5161373dbe6d9d9fb1904d90e0ebd4344a44047a) | `5161373dbe6d9d9fb1904d90e0ebd4344a44047a` | 三路CAN底层与通用接口 |
| [DMMotor](https://github.com/QDU-Robomaster/DMMotor/tree/7f1dc12abc8b05993671befcb8f1bba694755f5b) | `7f1dc12abc8b05993671befcb8f1bba694755f5b` | DM4310、DM8009协议驱动 |
| [RMMotor](https://github.com/QDU-Robomaster/RMMotor/tree/e9d5fa3748cd984777a9fabdce40062d610660b2) | `e9d5fa3748cd984777a9fabdce40062d610660b2` | M2006、M3508、GM6020协议驱动 |
| [Motor](https://github.com/QDU-Robomaster/Motor/tree/b78274996f93eec611efab2ba7ecc51fbd5672b9) | `b78274996f93eec611efab2ba7ecc51fbd5672b9` | 两类驱动共用的抽象接口 |

两种电机驱动在`Modules/modules.yaml`中请求固定提交；Motor由上游manifest传递依赖，实际提交同样锁入`xrobot.lock`。模块缓存位于`Modules/QDU-Robomaster`，不复制到User目录，源码保持上游原字节。QDU源索引使用其GitHub仓库固定提交`d369e0b1c492881011f1e681fb69d01202025932`的raw地址，规避本机GitHub Pages超时。恢复使用官方`xrobot setup --frozen`；已有缓存时可追加`--offline`，不要手改锁文件。

### 6.2 保留的MC02硬件配置

| 总线 | RX / TX | 接收FIFO | Message RAM字区间 |
|---|---|---|---|
| FDCAN1 | PD0 / PD1，AF9 | FIFO0，16项 | [0,99) |
| FDCAN2 | PB5 / PB6，AF9 | FIFO1，16项 | [128,227) |
| FDCAN3 | PD12 / PD13，AF5 | FIFO1，16项 | [256,355) |

三路仍为经典CAN、正常模式、1 Mbit/s，PLL1Q=120 MHz，BRP/TSEG1/TSEG2/SJW=3/29/10/10，采样点75%，自动重发开启。每路标准/扩展过滤器各1槽、硬件TX FIFO8项、LibXR经典发送队列8项；六条IRQ优先级5。位时序、自动重发及引脚沿用已核对的唯一参考`dm02_test`；FIFO路由和RAM布局匹配固定LibXR，不能整份照搬参考工程。实物板卡版本和总线仍待实测。

接收过滤改回固定LibXR `Init()` 默认行为：标准/扩展掩码过滤器均启用，不再额外禁用扩展槽或设置全局远程帧拒绝。电机模块通过`CAN::Register`订阅对应标准反馈ID。这不等于硬件只接收电机帧，额外流量仍可能增加FIFO/ISR负载。此前自有`can`串口诊断命令已随CanRuntime移除；上层如需诊断可调用官方`GetErrorState`。

### 6.3 电机接入语义及当前限制

两种模块都借用`LibXR::CAN&`，构造时注册反馈回调，回调只保存最新帧，任务调用`Update()`解码，再通过`GetFeedback()`读取。对象与CAN须长期存活，接口由单个任务串行调用；没有自动电机识别、自动运行任务或自动PID调度。当前`User/xrobot.yaml`装配IMU/AHRS及第7节的CMD/DR16，尚无电机型号、实际ID和控制任务配置，不填写默认实例冒充实际装配。

反馈`position`为rad、`omega`为rad/s、`velocity`为rpm。RMMotor为单圈角度，反馈不自动换算为机构输出轴，也没有原自有设备中的连续圈数、位置/速度PID、请求超时和恢复门控。RMMotor仅处理电流/力矩命令；同总线同命令ID的所有已构造电机都提交本轮命令后才发组帧，不能漏调其中一个。失联检测按Update次数计数，不是独立的毫秒超时。

DMMotor固定反馈ID=`0x10+can_id`，预设DM4310/DM8009量程。量程、固件协议、Master_ID和GM6020电流版兼容性都需与实际设备核对。读取位置/速度不代表该模块或固件支持所需的闭环控制模式。

**锁定上游仍有已复现的问题/限制，当前保持源码不变，不能据接入成功宣称电机可直接运行：**

- DM位置编码`65535`按无符号协议应映射到`+6.283185 rad`，上游先转为`int16_t`，实际得到约`-6.28338 rad`。
- DM速度帧只写入4字节速度，但上游发送DLC=8；与本项目参考速度协议的4字节帧不一致，实际固件接受性未验证。
- DMMotor连续无反馈时`Update()`仍返回OK，不能将返回值用作在线许可；还没有提供可直接替代原设备层的反馈时间戳/超时门控。
- 上游DM高温处理会先发失能帧，随后仍发本次控制帧；不等同于锁定禁止后续控制。当前没有为其建立额外运行保护或进行实板验收。

正式电机装配前，需要选择经验证的上游修复版本或另行明确维护补丁，并在产品任务层实现反馈新鲜度、运行许可和停止策略。CAN排队成功不等于电机执行；自动重发下的无ACK、拥塞和停止延迟仍需实板测量。

### 6.4 软件验证与恢复入口

```powershell
& build/tooling-env/Scripts/xrobot.exe setup --frozen --offline
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply
cmake --build --preset Debug --parallel 4
cmake --build --preset Release --parallel 4
# 主机GCC配置方式见开发日志；使用独立构建目录，避免混用旧自有驱动测试。
cmake --build build/upstream-can-motor-host --parallel 4
ctest --test-dir build/upstream-can-motor-host --output-on-failure
& build/tooling-env/Scripts/python.exe ../tools/verify_can_config.py
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py
```

本批Debug/Release编译链接、ARM上游头文件检查、主机接入验证、CAN/内存检查和现有IMU/AHRS回归通过；完整隔离生成差异为零，证据位于`build/official-regenerate-6ph7_8fe`。Flash分别140016 B和108756 B，未侵入标定存储。

测试源码在兄弟`Standard/tests/can_motor`，工具在`Standard/tools`，交接需另行保存。主机验证使用真实固定LibXR订阅/快照及真实第三方模块，只替代物理CAN和时间源。CTest中1项为接入行为验证，3项`upstream_known_*`标为`WILL_FAIL`，用于持续复现上述已知问题；CTest显示通过不表示这3个问题已修复。ARM按Debug/Release真实编译参数单独检查上游头文件，目标固件不创建测试电机。

旧自有CAN/电机实现和原测试已完整备份到`build/upstream-can-20261202/before`，退出使用的源文件另归档在同批`retired`目录，避免丢失此前未提交现场；该build归档不随Git备份。LibXR及既有IMU/AHRS源码、授权补丁保持原字节。最终验证结果与未验证项见开发日志本批记录；未提交、推送、烧录或连接实物电机。


## 7 DR16/CMD 遥控接收链（2026-12-02）

基于独立仓库`Standard/MC02`、`main@686f992`的未提交工作树接入，保留此前CAN/电机改动。本节是当前接入说明；旧BSP的自有Dt7模块和9E2配置不用于本工程。仅完成软件验证，尚未烧录或验收实物接收机。

### 7.1 XRobot装配与职责

```text
P6 DBUS → 板载Q1反相 → UART5/PD2 → LibXR::STM32UART
                                     ↓ 18字节流
                       DR16接收线程 → CMD::FeedRC
                                     ↓
                 chassis_cmd / gimbal_cmd / launcher_cmd
```

- [DR16固定源码](https://github.com/QDU-Robomaster/DR16/tree/be77118150200228ffb8afc1ee1788613be35c85)：`be77118150200228ffb8afc1ee1788613be35c85`，作为根请求加入`Modules/modules.yaml`。
- [CMD固定源码](https://github.com/QDU-Robomaster/CMD/tree/37b7700e9cce3ee74601d9fdcb67961792a21359)：`37b7700e9cce3ee74601d9fdcb67961792a21359`，由DR16 manifest传递依赖并锁入`xrobot.lock`。保持官方工具管理锁文件，不手改，也不另列冲突的显式CMD根请求。
- 两份缓存位于`Modules/QDU-Robomaster`，保持上游原字节。既有LibXR、IMU/AHRS补丁和三类电机依赖保持原字节。
- `User/xrobot.yaml`先构造`cmd`，再构造借用`uart5`与`cmd`的`dr16`；官方生成`User/xrobot_main.hpp`，没有自写接收解析器、HAL回调或监视循环轮询。
- DR16构造时设置UART为100000/8E1，创建`uart_dr16`线程，栈2048 B、HIGH（本机FreeRTOS配置下优先级33）。CMD使用操作手模式，发布上述三个强类型Topic。当前唯一写入者为DR16接收线程，没有AI/VT13输入或执行器订阅。

### 7.2 MC02接线与硬件配置

依据[MC02原理图V1.0-240124第5页](../../../readme/框架/references/dm-mc02/schematic-v1.0-240124.pdf)，P6针1接DR16 DBUS，针2为系统5 V，针3为GND。信号经过板载Q1反相后进入PD2；不增加软件反相，也不启用PC15。实际板卡版本、针号和插头方向仍须按实物核对。

| 项目 | 当前配置 |
|---|---|
| UART5 | 100000 bit/s、8有效数据位、EVEN、1停止位；STM32字长9B，仅RX |
| 引脚 | PD2/RX、AF8；CubeMX异步模式另选择PC12/TX，保持RX-only，没有TX DMA/缓冲/发送任务 |
| 内核时钟 | D2PCLK1，120 MHz；USART1现为裁判专用115200/8N1（第8节） |
| RX DMA | DMA1 Stream4、UART5_RX请求、字节传输、内存递增、直接模式（DMA FIFO关闭） |
| DMA模式 | IOC/HAL为NORMAL，固定LibXR启动时改为CIRCULAR，使用IDLE/HT/TC收集字节 |
| IRQ | UART5与DMA1 Stream4抢占优先级5、子优先级0 |
| 缓冲 | 256 B、32字节对齐、`.dma_dbus`段位于RAM_D2；LibXR RX队列256 B |

PC12选择依据本机CubeMX 6.17.0的`UART-sci2_v3_0_Cube_Modes.xml`：Asynchronous要求RX/TX信号同时存在；只填PD2会在重新生成时丢弃UART5。仅RX由`UART5.Mode=MODE_RX`与HAL初始化保证。生成脚本现会在应用候选输出前检查请求外设是否被丢弃。独立`.dma_dbus`位于既有`.dma_spi`之后，Flash标定边界保持；本批原地址由第8节扩容后的地址覆盖。

### 7.3 输出语义、超时与使用边界

实际固定源码以20 ms BLOCK读操作接收18字节帧，非法帧逐字节滑窗重同步；不是上游README仍写的“5 ms周期、4 ms超时”。四摇杆364..1684、双拨杆非0时接受单帧；DBUS没有帧头/CRC，不能保证排除所有损坏或伪同步帧。

上游底盘`x`为左横/A-D，`y`为左纵/S-W，`z`为右横取反；均为无量纲操纵量，不能直接当作本项目机器人x前/y左坐标或m/s。云台`yaw/pit`由右摇杆取反并叠加鼠标量，也不是本工程已定义的rad角度目标，且没有与底盘相同的±1最终限幅。拨轮最小值或鼠标左键会产生`isfire=true`；当前没有执行器消费该请求。

超过100 ms没有有效帧，DR16向CMD提交离线零值，底盘/云台操纵量和开火请求清零；实际检测还受20 ms阻塞读和调度延迟影响，不能承诺精确100 ms停车。非法帧不会立即撤销旧操纵量；上游也不清退全部积压、不要求两帧确认、离线不复位历史按键/拨杆状态，恢复后的持续按键不保证再次发上升沿事件。

后续任务通过真实CMD类型订阅Topic，使用Topic消息时间戳并自行检查有效期、单位/坐标、拨杆许可、回中解锁和最终停止策略。三个输出Topic不携带online字段，且离线仍持续发布新零值，因此消息新鲜不等于遥控在线；上线/失联状态应通过CMD的START/LOST事件安全交接给控制任务，不能仅凭消息时间戳恢复运行许可。CMD的`Online()`及模式/输入接口没有跨任务同步；不能将Topic的多发布者保护理解为整个CMD对象线程安全。当前只由DR16线程写入；如增加AI、VT13或外部模式切换，应先明确串行化。事件回调同步运行在接收线程，不应执行长耗时控制。

### 7.4 软件验证与恢复

恢复依赖、重新生成和构建继续使用第5节的入口：

```powershell
& build/tooling-env/Scripts/xrobot.exe setup --frozen --offline  # 已有缓存
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply
cmake --build --preset Debug --parallel 4
cmake --build --preset Release --parallel 4
# 主机测试首次配置需指定MinGW GCC/G++和Ninja，路径见开发日志本批记录。
cmake --build build/upstream-dr16-host --parallel 4
ctest --test-dir build/upstream-dr16-host --output-on-failure
& build/tooling-env/Scripts/python.exe ../tools/verify_dr16_config.py
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py
```

无缓存时使用`xrobot setup --frozen`联网恢复；首次下载的网络故障及精确Git对象恢复证据见开发日志。兄弟`Standard/tests/dr16`和`Standard/tools`仍需另行备份，MC02仓库本身不跟踪这些外置工具。

主机测试使用真实固定DR16/CMD/LibXR接收队列、BLOCK完成、解析循环与Topic发布，只模拟物理UART和时间源；None系统同步执行接收循环，不能据此证明FreeRTOS并发、DMA或实板时序。覆盖居中/端点、键鼠和拨轮映射、拆帧、多帧、噪声重同步、离线清零和恢复。实板待验证正常上电、四通道/双拨杆、长期收帧、关机清零/开机恢复、UART硬件错误、DMA边界和接收线程栈水位；本轮没有连接、烧录或操作实板，也未提交/推送。


本批最终结果：Debug/Release编译链接与XRobot摘要检查通过，Flash分别144528/112016 B、DTCM分别77560/77552 B、RAM_D2均960 B；UART5 RX地址均为`0x300002C0`、长度256 B。`verify_dr16_config.py`、总集成检查、CAN配置/ARM头文件检查、DR16主机测试、既有4项Python测试、温控与AHRS 200/2000 Hz回归通过。CAN的3项已知缺陷仍按原来的预期失败测试保留。第二次完整生成`build/official-regenerate-pxb5ci0f/diff.json=[]`；2370个既有依赖文件摘要不变，证据见`build/dr16-20261202/source-audit.json`。这些结果均为软件证据。

## 8 USART1裁判系统与终端取消（2026-12-03）

### 8.1 固定版本与最小装配

[QDU-Robomaster/Referee](https://github.com/QDU-Robomaster/Referee/tree/79f8e5ca0afb56eaf2554d760eef67d067bca504)固定到`79f8e5ca0afb56eaf2554d760eef67d067bca504`，该提交发布说明与现有LibXR v2.0.1 / XRobot 1.0.1配套。它声明采用2025协议；不能因版本日期或成功编译推断覆盖2026/2027全部字段。新增根请求及锁由官方XRobot解析/写入，原7个依赖记录及既有IMU/AHRS补丁不变。

```text
HAL USART1 / DMA → LibXR::STM32UART usart1 → Referee(usart1, nullptr, param)
                                             ↓
                       chassis_ref / launcher_ref / robot_game_ref
```

先初始化HAL/RTOS、LibXR硬件、Database及独立RamFS，再按YAML构造BMI088、AHRS、原CMD/DR16和Referee。Referee借用生命周期覆盖整个程序的USART1；`cmd: nullptr`，没有`BindCMD`、控制任务、功率控制、UI/决策发送调用，也不把裁判键鼠转发到原DR16/CMD输入槽。保留UART5/DR16、CAN及电机依赖，不新增执行器实例。

Referee构造时设115200/8N1，创建`Referee`接收线程，栈2048 B、MEDIUM（本项目FreeRTOS优先级22），并创建四个上游Topic。真实源码只发布`chassis_ref`、`launcher_ref`和`robot_game_ref`；`radar_ref`仅创建，内部雷达包更新不等于Topic已发布。当前没有产品消费者。摘要中的坐标/单位按上游协议，不自动等同于项目机器人坐标。

### 8.2 MC02引脚、DMA与缓冲区

本地官方原理图V1.0-240124第1、2页确认：PA9/TX→R70→P10针1，PA10/RX→R71→P10针2，P10针3/4/5为GND；线路有ESD保护，图中没有电平转换器或反相器。沿用现有引脚，没有套用C板映射，也未新增电源使能。实板版本、插头朝向/线序、对端接口电平和是否需要外部转换仍须实物核对；不能把其他接口的5 V电源当作P10供电脚。

| 项目 | 当前配置 |
|---|---|
| USART1 | 115200 bit/s、8数据位、无校验、1停止位，无硬件流控，TX_RX |
| 引脚/内核时钟 | PA9/TX、PA10/RX，AF7；D2PCLK2=120 MHz |
| RX DMA | DMA1 Stream5，USART1_RX请求，字节、内存递增，直接模式（FIFO关闭） |
| TX DMA | DMA1 Stream6，USART1_TX请求，字节、内存递增，保持原NORMAL/FIFO配置 |
| 接收模式 | IOC/HAL为NORMAL；固定LibXR启动时设CIRCULAR，通过IDLE/HT/TC收集字节到ReadPort |
| IRQ | USART1、DMA1 Stream5/6均抢占优先级5、子优先级0，符合FreeRTOS syscall门槛5 |
| RX缓冲/队列 | 512 B DMA缓冲及512 B ReadPort队列；原128 B小于上游251 B最大单次读取 |
| TX缓冲 | 512 B DMA、256 B发送分片，原队列5；本产品没有任何裁判发送调用 |
| 双模式DMA地址 | USART1 TX=`0x30000000`、RX=`0x30000200`；SPI2 TX=`0x30000400`、RX=`0x30000420`；UART5 RX=`0x30000440` |

全部DMA缓冲32字节对齐、位于RAM_D2，不在DTCM；RAM_D2合计1344 B。USART1扩容使后续SPI/DBUS缓冲地址移动，验证断言已同步，未改链接脚本布局或Flash标定边界`0x080C0000`。5路DMA无Stream冲突，HAL回调仍由固定LibXR唯一实现；未新增手写HAL回调、轮询或重启DMA的旁路。固件仍未启用D-cache。

FreeRTOS仍为1 kHz、heap_4=65536 B，LibXR的C++ new和任务栈均使用该堆。Referee的2048 B线程替代已删除的3072 B终端线程，但新Topic、队列和同步对象也会分配堆；ELF内存用量包含静态FreeRTOS堆，不能等同于运行剩余堆。仍需实板测最小空闲堆、各线程栈水位和2000 Hz IMU并行负载。

### 8.3 终端移除与IMU后台保留

`User/libxr_config.yaml`使用官方6.0.1支持的`terminal_source: ""`，不删除USART1外设。生成器不再生成STDIO绑定、Terminal实例/注册和终端线程。生成器仍补写四个`Terminal`默认参数，它们没有运行效果；不修改安装包或生成头文件消除这些默认字段。

自有`Bmi088Runtime`已取消RamFS构造借用、命令文件/处理函数和周期STDIO文本；其`imu_observe`线程仅订阅加速度、角速度及温度，用新鲜度/有限值驱动温控保护，`heater_guard`继续独立检查。目标40°C、上限25%、45°C/无效温度/采样及控制心跳异常锁定等门控不变。没有人工恢复入口，故障后须排障并重启；没有新增自动重试或旁路许可。

固定上游BMI088和AHRS的构造函数仍必须接收RamFS。因此在`app_main`受保护用户区独立持有最小RamFS，供这两个第三方构造接口使用；不创建执行其节点的Terminal，也不调用命令节点。上游内置命令代码依然原样保留，不能声称整个依赖源码已删除所有命令函数。自有运行对象已不再借用RamFS。Database、Flash区域、启动标定读取以及既有存储实现保留；人工`bmi088 cali`入口取消，不新增自动标定。原Database在空存储/缺失键时仍可能初始化并写入默认值，不能将取消命令理解为禁用Flash写入。

### 8.4 接收有效性与验收边界

固定源码以5000 ms BLOCK读取逐字节寻找0xA5、校验5 B包头CRC8，再读命令/数据/CRC16，单次最多251 B，整帧最多256 B；未知命令、数据段过短、超长及CRC错误不发布新摘要。数据段比已知类型更长时只复制其前缀，并非严格等长校验。每轮处理后休眠10 ms，队列满时LibXR可能丢弃字节；512 B约等于115200/8N1满速44.4 ms的字节量，不是任意负载下不丢帧的保证。

上游在有效包头后即把内部状态设为RUNNING，读失败才置OFFLINE；内部状态没有随上述Topic发布。断联不发布离线零值，旧摘要字段保留，且不同字段可能来自不同时间的报文；任意新Topic时间戳不能证明每个字段均新鲜。`FindHeader`未检查剩余包头读取返回值，半包/噪声重同步及硬件错误恢复仍需实测。当前不接控制消费者，后续应单独设计字段有效期、链路状态与安全许可，不能直接依赖旧值。

最终Debug/Release Flash分别为135872/106192 B、DTCM为79576/79568 B、RAM_D2均1344 B；DTCM含65536 B静态FreeRTOS堆，不能用该数值推断运行时剩余堆。

软件验证包含四次正式隔离CubeMX/LibXR/XRobot生成、最终零差异复核、Debug/Release编译链接/摘要、双ELF USART1独占/DMA检查、真实上游Referee接收链主机测试及协议布局测试、既有DR16/CAN/温控/AHRS回归。证据与实际命令见[开发日志9.10](./开发日志.md#910-2026-12-03usart1改为裁判专用并取消终端)。主机用LibXR None系统同步执行真实接收线程，仅模拟UART/时钟；MinGW显式`-mno-ms-bitfields`匹配GCC packed布局，并另用ARM编译上游布局断言。它不能验证FreeRTOS并发、STM32 DMA/IRQ或物理电气链路。

复现新增检查：

```powershell
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply
cmake --build --preset Debug --parallel 4
cmake --build --preset Release --parallel 4
cmake -S ../tests/referee -B build/upstream-referee-host -G Ninja -DCMAKE_C_COMPILER=D:/Apps/mingw64/bin/gcc.exe -DCMAKE_CXX_COMPILER=D:/Apps/mingw64/bin/g++.exe -DCMAKE_BUILD_TYPE=Debug
cmake --build build/upstream-referee-host --parallel 4
ctest --test-dir build/upstream-referee-host --output-on-failure
& build/tooling-env/Scripts/python.exe ../tools/verify_referee_config.py
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py
```

**本轮未连接硬件、未烧录、未发送实物控制命令、未提交或推送。** 实板仍需核对P10接线及电平，验证上电/无裁判时启动、裁判真实数据接收与对应赛季协议解析、TX引脚无调试文本（本配置不主动发送）、DMA半满/回绕/溢出、UART硬件错误、长时间运行、断联及重新连接恢复、堆/栈水位，以及并行IMU温控和DR16/CAN功能。若后续需实际发送裁判帧，应另行验证发送格式/限频/收发链；本轮不以接收测试冒充实物收发已通过。


## 9 QDU底盘、云台与车型配置（2026-12-03）

### 9.1 当前产品与运行边界

实际仓库为 `Standard/MC02`，`main@686f992201d547d853134921d6ebff52bfbd7248` 的未提交工作树。保留开始时全部用户改动；未提交、推送、烧录、连接探针或驱动实物，未创建 `motor_test`。用户本轮补充授权“参数先按照开源的来，结束时列出”，并确认 BMI088 在云台；这只允许建立候选参数，不构成本车机构、方向、限额或PID验收。

保持 [User/xrobot.yaml](User/xrobot.yaml) 的现有默认五实例配置原样。新增并选中 [User/RobotConfig/omni_gimbal_disabled.yaml](User/RobotConfig/omni_gimbal_disabled.yaml)，按上游 `User/RobotConfig` 多产品机制由官方 `xrobot gen -c` 选择。该配置复用相同 BMI088、AHRS、CMD、UART5 DR16、USART1 Referee 参数，再装配5个RMMotor、1个DMMotor、SuperPower、PowerControl、Gimbal、Chassis<Omni>及EventBinder，共16实例。没有重复创建IMU、遥控/裁判硬件、命令中枢或同名Topic。Gimbal先构造其电机角度Topic，再构造Chassis，EventBinder最后绑定。

**这是禁用的实际软件装配，不是可直接带电运行的车辆固件。** 底盘 `task_stack_depth=0`、云台 `param.task_stack_depth=0` 经可追溯补丁表示不创建控制线程，底盘裁判UI定时器也不创建；非零时仍沿用上游自建线程/2ms调度，没有另写底盘、云台算法或增加重复控制任务。候选电机通过 [inhibited_can.h](User/RobotConfig/inhibited_can.h) 借用已存在的CAN规划对象：`vehicle_can1(can1)`、`vehicle_can2(can2)`。适配对象拒绝所有发送并返回 `NOT_SUPPORT`，不把帧加入物理队列、不订阅/转发物理反馈，不存在运行时解锁接口。它不是另一个物理CAN，也不生成反馈或在线状态。仅把栈改成非零仍不能向电机发送；不得据电机的初始零值或DMMotor的 `Update()==OK` 推断在线。

上游Relax仍可能发送零电流/失能帧：RMMotor Relax/Disable进入零电流组帧，DMMotor Relax发0xFD。当前不发送的保证来自永久CAN阻断和线程/UI禁用，不能用“RELAX”替代禁发证明。

发射、CameraSync、VT13、HostData/AI、USB共享Topic、灯与蜂鸣器均未导入，无对应依赖或残留事件目标。CMD固有的launcher Topic保留原有接口，但没有发射实例消费。右拨杆所有位置只选择OP_CTRL，未绑定AUTO_CTRL、键鼠AI切换或BOOST事件。

### 9.2 来源、固定版本与补丁恢复

| 依赖 | 固定提交 |
|---|---|
| [Chassis](https://github.com/QDU-Robomaster/Chassis) | `32761d015294031f3d5ac8326b1a394c796302a9` |
| [Gimbal](https://github.com/QDU-Robomaster/Gimbal) | `7ff46653da253e3acf048e180fb38ce5f6b9c6d0` |
| [PowerControl](https://github.com/QDU-Robomaster/PowerControl) | `4097e1f6a3fad89126e82b920217961286966d84` |
| [SuperPower](https://github.com/QDU-Robomaster/SuperPower) | `aaa8db0d379874d1f90dfcfde1d4b0bbb9d9a05a` |
| [EventBinder](https://github.com/QDU-Robomaster/EventBinder) | `3d4adde3a7c10152a6a0b6c67738b88c972bd675` |
| [车型模板](https://github.com/QDU-Robomaster/bsp-dev-c/tree/c7a6c1057d72bf945e52e0a19cdd79c659da84de/User/RobotConfig) | `c7a6c1057d72bf945e52e0a19cdd79c659da84de`，`omni_infantry_3.yaml` |

使用项目固定xrobot 1.0.1/libxr 6.0.1。通过官方 `module add`、`setup` 解析13模块闭包、写锁及生成入口，没有手改锁/生成头或工具安装包。原8条锁记录完整不变。网络传输复用了已核实索引及Git缓存；一次性脚本和独立bare镜像位于 `build/vehicle-integration-20261203`，未改原 `build/power-integration-20261203` 缓存。解析器首访传递依赖会记录dev ref；将SuperPower、PowerControl请求放在Chassis前，并仅定向重解析这两项后，正式 `setup --frozen --offline` 通过，不依赖手改锁解决。

必要的第三方差异以兄弟 `../tools/patches/{chassis,gimbal,superpower}-mc02-disabled.patch`、`dmmotor-dm02-reference.patch` 和 `vehicle-patches.json` 保存，`../tools/apply_vehicle_patches.py --check` 与 [CMake门禁](cmake/VerifyVehiclePatches.cmake) 检查固定提交和完整LF摘要，拒绝意外修改。正式 `../tools/official_regenerate.py` 已纳入四份精确补丁的检查（达妙参考适配见9.7）；原BMI088/AHRS补丁仍保留。

- Chassis/Omni：0栈禁用线程和UI，线程创建移到内部事件注册后；未认可的裁判离线回退由上游100W改为0W，0W分支清零本轮输出，避免把负模型可用功率当作有效配额。
- Gimbal：0栈禁用线程、创建延后至事件注册后；命令、反馈、姿态、角速度和首个时间戳确定初始化。初始化零值不代表传感器有效。
- SuperPower：增加明确的 `SuperPower(std::nullptr_t)` 无硬件构造；有硬件构造保留CAN引用，新增默认false的发送许可和默认100ms接收超时。CAN回调以LatestSnapshot发布完整状态/时间/相同帧计数，任务getter用互斥锁串行取快照，裁判功率限额采用原子字段。单个串行CAN回调是快照生产者；getter只能在任务调用，不允许重入/多生产者同时调用OnFeedbackFrame。控制发送仍在反馈回调路径，只有显式许可才可能执行，当前无硬件配置完全不注册回调。

恢复方式：模块仍锁定原提交；若工具重新检出后丢失补丁，先检查差异，再运行 `../tools/apply_vehicle_patches.py`，随后官方 `xrobot gen`。若需撤销本地适配，先 `git -C Modules/QDU-Robomaster/<模块> apply --reverse --check <绝对补丁路径>` 再反向应用；同时撤下依赖这些接口的车型并调整构建门禁。不能只撤补丁就把候选车型当作可运行产品。PowerControl及旧模块保持上游原字节，未静默修改第三方缓存。

### 9.3 无超电时的真实行为

当前 `superpower` 唯一参数是 `no_hardware: nullptr`，使用明确的无硬件重载；没有空CAN引用，不绑定can1/2/3，也不伪造功率、能量、在线或反馈。未来超电CAN规划仍待确认，届时必须另外配置真实总线及重新验收发送策略。

核对原始候选源码发现：从未收到反馈时离线；一帧后无时间超时；200个相同帧会离线；标准0x51可触发带enableCONV=1的0x61；接收、裁判回调与getter共享普通字段。现有补丁分别处理为：无硬件输入直接丢弃并恒离线；有硬件也在有效反馈年龄达到100ms时离线、输出字段清零；200相同帧旧判据保留，不能替代超时，合法恒定数据仍可能被其误判；默认禁发，当前无CAN回调所以0x61/enableCONV路径不可达；跨上下文状态由快照、任务互斥及原子限额交接。各getter是独立读取，不保证多次getter属于同一时刻的一组快照。

PowerControl已装配但当前没有周期执行者，仅在主机测试实际调用模型限流。无超电时 `IsOnline()==false`、可用能量0，上游BOOST分支所需在线条件恒不成立，增加预算为0W，不伪造在线使RLS学习。它按初始模型估算电流分配，**不代表真实功率限制、输入功率计量或赛场合规已验证**。裁判限额不可用时软件回退明确为0W抑制输出；这不是已认可的本车常规功率。主机测试60W仅是测试输入。静态功耗4.5W等仍是上游候选值，待本车测量。

### 9.4 候选本车参数清单（全部运行禁用）

下列硬件与控制数值来自上述步兵3模板，仅按用户本轮指示录入；“CAN1/2”指规划物理总线，当前实际绑定是拒绝收发的 `vehicle_can1/2`。轮序沿上游索引/示意图，不宣称已经对应本车前后左右。

| 执行器 | 型号 | 规划CAN | 控制ID / 反馈ID | reverse |
|---|---|---|---|---|
| wheel0 | M3508 | CAN1 | 组0x200 / 0x203 | false |
| wheel1 | M3508 | CAN1 | 组0x200 / 0x204 | false |
| wheel2 | M3508 | CAN1 | 组0x200 / 0x201 | false |
| wheel3 | M3508 | CAN1 | 组0x200 / 0x202 | false |
| pitch | GM6020 | CAN2 | 组0x1FE / 0x205 | false |
| yaw | DM4310 | CAN2 | 0x005 / 0x015 | false |

| 参数组 | 候选值及语义 |
|---|---|
| 轮/机构 | 轮半径0.065m（直径0.13m）；轮心距中心0.26m；统一减速比15.7647；质心高度0.2m；重力230N；length/width各0.3m；轮阻/误差补偿各0 |
| 底盘PID | follow P=10、cycle=true；vx/vy/omega P各300；四轮速度P各0.05、out_limit各5；未列出项沿上游PID默认值，不能解读为已调参 |
| 陀螺缩放 | rotor_speed_scale=1、最小比例0.55、缓冲阈值35/70J、低通系数0.3 |
| 云台PID | yaw角度P=14、cycle=true；yaw角速度P=4.8；pitch角度P=13.5、cycle=true；pitch角速度P=3.58、D=0.01 |
| 云台零位/限位 | pitch_zero=0.5332rad、yaw_zero=2.8879559rad；pitch max=0.5332rad、min=6.1232rad，按上游CycleValue及符号换算，不是可直接排序的本车欧拉限位；reverse_flag=true |
| 云台机构 | j_pitch=0.005、j_yaw=0.03（惯量前馈参数）；pit_lc/pit_theta/yaw_k均0；patrol_range/patrol_omega均0 |
| 上游内置速度/输出 | 轮输出轴omega宏52rad/s，按半径得到标称3.38m/s输入缩放；云台输入最大速度4πrad/s。Omni最终扭矩夹紧±6N·m、轮PID out_limit=5、上游电机型号/温度阈值不是本车许可；尚无认可的本车速度、电流/力矩/温度边界 |
| 功率模型 | 静态功耗4.5W、4个3508/0个6020；3508初始k1=2e-7、k2=3e-7、kt=1.99688994e-6，电流为上游控制LSB、速度rpm；额外模型余量4W；均非本车辨识结果 |
| IMU | 用户确认安装在云台；继续使用既有 `imu_gyro`、`imu_accl`、`ahrs_euler`/`ahrs_quaternion`；rotation仍为既有(1,0,0,0)，尚未验证sensor→gimbal方向。未把底盘IMU改名冒充云台IMU，也没有新增底盘IMU |

锁定RMMotor为GM6020使用0x1FE/0x2FE电流控制组，不是3508扩展组0x1FF；必须核实本车GM6020固件/电流模式兼容，不能按常见电压控制组假定。完整候选字段、PID省略项和Topic名称以车型YAML及锁定源码为准。上游CMD的x横/y纵、底盘坐标、云台gyro分量和欧拉角约定仍须与本项目x前/y左/z上及机构正向实测对齐；不能凭Topic名字认为坐标一致。上游BMI088原始量及AHRS的既有单位/姿态约定保持。

仍缺本车确认：是否确为四全向轮、实际型号/轮序/接线/ID/方向/减速器、pitch/yaw驱动固件/零位/限位/惯量、轮径/几何/质量分布、IMU安装旋转及其运动轴、允许速度/电流/力矩/温度/功率/PID、裁判失效时的认可回退策略，以及未来超电总线。已知“IMU在云台”和“当前无超电”之外，其余候选数值不升级为实车事实。

### 9.5 遥控、停止及仍阻止运行的问题

EventBinder的9条绑定均检查源/目标存在：左拨杆TOP→底盘RELAX/云台RELAX；MID→FOLLOW/COMMON；BOT→ROTOR/COMMON；右拨杆TOP/MID/BOT均→OP_CTRL。当前左拨杆只改变软件模式，**没有获得硬件运行许可的路径**。CMD的START_CTRL/LOST_CTRL由上游底盘/云台回调回到RELAX。DR16在ParseRC内先发拨杆事件，随后FeedRC；首上线/断联重上线的START_CTRL最终复位到RELAX，之后需新拨杆边沿才能再次选模式。原DR16不复位按键/拨杆历史，积压与100ms超时调度等边界仍见第7节。右拨杆不作为独立硬件使能锁；若后续需要双拨杆许可，必须增加并验证保持许可/复位策略。

app_main用户区在调用生成入口前把装配/监视任务提高至FreeRTOS优先级55（configMAX_PRIORITIES=56），避免新建的DR16线程在事件树装配中抢占；监视循环仍每1000ms休眠，无重复控制任务。该优先级在监视阶段保留，耗时、启动瞬态及对IMU实时性的影响需实板测量，不能作为全部运行同步已解决的证据。

以下仍阻止带电运行，不能仅通过改栈值、换物理CAN或提升PID启用：

- 云台事件回调会直接修改模式、目标/PID并发送Disable，控制线程也读写同一状态；CMD模式/内部数据没有整体跨任务锁。Omni虽有局部mutex，订阅数据更新与OutputToDynamics仍在部分锁外。当前控制线程禁用隔离了这些新执行路径，没有宣称已修复整车并发。
- 上游Gimbal不会以姿态/角速度Topic年龄停止；Omni也不完整检查电机/IMU新鲜度。RMMotor按Update调用次数而不是墙钟判失联，控制代码没有以所有Update结果建立联锁；DMMotor缺失反馈仍返回OK。当前不转发物理反馈，禁止据软件初值放行。
- DMMotor已按用户后续指示对齐dm02_test传统模式，详见9.7：无符号位置解码、速度DLC4及模式ID已改；Update返回100ms窗口在线状态。高温处理改为参考的反馈状态分支，自动清错/使能，没有主控温度阈值锁存。参考保留的离线自动使能、旧反馈仍可能继续控制及故障自动恢复，仍阻止取消硬件禁用。先前四缺陷复现结果保留在开发日志历史中，不能用旧状态描述新实现。
- 初始RELAX和CMD离线复位不覆盖机械限位、传感器失鲜、温度锁定、总线拥塞停止延迟或故障锁存/人工恢复；自动ClearError/Enable行为需要本车安全策略。完整车载启停、双拨杆许可（若需要）和故障恢复必须在解除禁用前重新实现并验收。

### 9.6 软件验证、预算和复现

以下为底盘/云台首次接入批次的记录；达妙后续适配、测试语义和新内存数据以9.7节为准。

完整证据位于 `build/vehicle-integration-20261203`：baseline.patch/配置备份、describe.json、checks.json及各日志、verification.json、source-audit.json。全部27条检查命令最终退出0；保留首次检查断言失败及recheck记录，不将失败输出覆盖为通过。最终完整隔离CubeMX→LibXR→冻结离线XRobot再生成见 `build/official-regenerate-udsi_9ik`，`diff.json=[]`、依赖字节保持。原候选缓存五仓库均干净；此前2356文件保护记录逐项核对，仅正式modules.yaml/xrobot.lock两项预期改变，无缺失文件。

| 软件检查 | 结果与边界 |
|---|---|
| 官方模块/产品/摘要 | 13个固定模块、2份产品检查通过；选中16实例禁用车型，旧8锁记录不变 |
| ARM Debug | 编译链接通过；Flash179988B、DTCM83184B、RAM_D2 1344B |
| ARM Release | 编译链接通过；Flash116184B、DTCM83160B、RAM_D2 1344B |
| 新主机测试 | 7项功能检查通过：无超电、超时/帧过滤/恢复、默认禁发和显式TX边界、真实模型限流、真实事件/模式/失联/重接管、CAN全报文阻断、20000帧并行快照交接；另1项DM高温缺陷按预期复现 |
| 既有回归 | DR16 1/1；CAN 1项集成+3项已知缺陷预期失败；Referee 2/2；Python unittest 4/4、温控/PID、heater_safety、IMU契约、AHRS 200/2000Hz与SDK/CAN/DMA/IRQ/双ELF检查通过 |
| 静态检查 | 自有头文件/新测试clang-format 23.1.1检查、工具py_compile、git diff --check通过；未改既有测试文件 |

主机模式测试串行调用真实EventBinder、Omni、Gimbal和CMD，用测试事件源触发DR16枚举；真实DR16 UART接收链由既有测试独立回归。它不是完整FreeRTOS接收→控制→执行时序验证。快照压力测试使用单CAN生产者/单控制消费者，不能替代目标多任务getter互斥/ISR时序验证。Release保留上游Referee::FillCharacter的两处strnlen边界编译警告；相关Omni UI定时器禁用，没有屏蔽警告或把相关路径记为已验收。

资源：十个主要候选对象的ARM静态尺寸共3484B（五RM各120B、DM136B、SuperPower132B、PowerControl448B、Chassis1672B、Gimbal496B），另有guard、事件节点及队列动态分配。DTCM的83184/83160B已包含64KiB heap_4池，不能再加一次，也不能把链接剩余空间当作运行时空闲堆。既有模块栈合计18432B（BMI088/AHRS各4096、DR16/Referee各2048、heater_guard2048、imu_observe4096），defaultTask8192B、FreeRTOS timer1024B、idle512B；LibXR timer在首次Add才申请2048B，当前车型不创建UI定时器，不预先声称该线程已启动。当前底盘/云台控制栈新增0；上游模板各1536B只是候选，非水位验收。剩余堆、最大调用链及各任务栈水位必须实板记录。

当前车型新增物理CAN发送负载为0。未来若按上游500Hz控制、每台反馈1000Hz估算，按经典CAN 8B标准帧保守135bit/帧计：CAN1四反馈+一个组控制约60.75%/1Mbps；CAN2两反馈+两控制约40.5%。这是明确假设下的线长预算，未含仲裁等待/重发/错误/其他节点，实际电机反馈频率尚未确认，不能写成实测负载；未来超电接入还要另外加反馈/控制流量及ID冲突检查。

复现（从MC02；使用本机固定环境，所有命令仅操作软件）：

```powershell
$env:PYTHONUTF8 = '1'
& build/tooling-env/Scripts/python.exe ../tools/apply_vehicle_patches.py --check
& build/tooling-env/Scripts/xrobot.exe setup --frozen --offline
& build/tooling-env/Scripts/xrobot.exe gen -c User/RobotConfig/omni_gimbal_disabled.yaml
& build/tooling-env/Scripts/python.exe ../tools/run_vehicle_checks.py
# 完整隔离再生成需显式--apply；它不烧录或运行目标。
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply
```

新机先按既有流程安装固定工具/恢复依赖和补丁。新主机测试首次配置使用 `cmake -S ../tests/vehicle -B build/upstream-vehicle-host -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=D:/Apps/mingw64/bin/g++.exe -DCMAKE_C_COMPILER=D:/Apps/mingw64/bin/gcc.exe`，Ninja若不在PATH需显式 `CMAKE_MAKE_PROGRAM`；CTest运行时MinGW bin需在PATH。run_vehicle_checks还复用历史regression.json和已配置主机目录以重跑全部原场景，换机必须一并迁移或按第7/8节先重建既有测试。外置 `Standard/tools`、补丁与 `Standard/tests` 不在MC02独立Git根，备份/交付必须单独包含。

上板待验：先确认全部本车参数及运行保护，再另行授权带电；逐项验收云台IMU方向/新鲜度、真实遥控接入/失联/拨杆/重新接管、反馈断流、物理CAN映射/ID/ACK/拥塞/停止延迟、功率模型与真实测功偏差、长期温升、异常锁定/恢复、栈堆水位及实时性。未来超电必须确认CAN、修订协议并验收超时/禁发/允许发送行为。当前没有任何这类实板验收结果。


### 9.7 达妙传统模式按dm02_test对齐：本轮契约

用户在旁聊明确要求“全按照参考项目的做法修改”。本轮仅覆盖现有DMMotor对应的Class_Motor_DM_Normal传统MIT/位置速度/速度及EMIT协议，不引入一拖四实例/新控制线程。保留Motor接口、LibXR CAN和LatestSnapshot，模型标签兼容现有配置，量程改为可配置并采用参考默认12.5rad/25rad/s/10N·m/10.261194A；收发ID独立配置。配置构造复制、借用CAN寿命覆盖模块；ISR只校验/发布快照，Update和控制/查询由单一任务串行调用；不新增全局状态。

在线语义按参考100ms窗口比较有效收帧计数，Update负责周期检测并返回OK/NO_RESPONSE；离线检测会请求使能，命令处理按反馈状态选择正常发送/使能/清错再使能。该行为保留参考的自动恢复和旧状态风险，不等同于新鲜度安全联锁。温度分别保留MOS/转子读数，Motor接口仍用°C；参考内部K在边界换算，不能混用。特殊命令跟随当前模式ID偏移。首帧、无反馈、断流、重连、错误状态、帧校验、ID与长度、正反方向和编码边界均需软件验证。

适配差异必须可追溯：LibXR帧入口先校验长度/类型/ID，再计有效帧；保持任务/ISR快照交接及项目°C接口；参考负满量程映射先夹紧到编码域，避免-1回绕。当前车型0控制栈和永久CAN阻断继续生效，无实板运行授权。


#### 9.7.1 已实施行为及参考差异

记录补丁为 `../tools/patches/dmmotor-dm02-reference.patch`，基线仍是QDU DMMotor `7f1dc12abc8b05993671befcb8f1bba694755f5b`；没有改锁、升级依赖或修改参考原件。保留上游类/模型标签与Motor接口，传统模式采用参考的参数化量程，不再以旧型号宏决定实际编码幅值。候选yaw现显式为：基础TX=0x005、独立RX=0x015、angle_max=12.5rad、omega_max=25rad/s、torque_max=10N·m、current_max=10.261194A，全部是参考候选值、尚未认可为本车驱动参数。默认RX仍为旧接口0x11，其他TX必须显式填写RX，不再推导0x10+TX。

协议行为：MIT/力矩使用基础TX，位置速度使用TX+0x100且8字节，速度使用TX+0x200且4字节；额外提供EMITControl，使用TX+0x300、float位置+uint16速度×100+uint16限流比例×10000。特殊使能/失能/清错/存零点跟随最近选择的模式ID。构造只订阅反馈不发送，模式命令/周期检测可能请求发送，但目标CAN适配仍全部拒绝。

解码使用uint16_t位置和参考中心码映射（16位中心32767、12位中心2047），65535不再被解读成-1；位置/速度/力矩按配置量程和reverse变换。反馈高4位作为状态/错误码，低4位用于核对电机ID；MOS与转子温度分别可读，Motor::Feedback.temp为二者较大值，均为°C。参考内部加273.15的K存储不搬进现有°C接口。

100ms窗口比较的是有效反馈计数，首次窗口未确认及窗口内无新有效帧时Update返回NO_RESPONSE，有新反馈则OK；ISR校验后发布快照，计数不会因覆盖中间帧而丢失“有帧”信息。检测依赖Update被持续调度，断流判定可能接近两个100ms窗口加调度延迟，不是严格100ms墙钟停车。离线窗口按参考请求Enter；窗口离线不会清掉旧反馈state，Control按state==1仍可能继续普通控制。这一点专门作为参考限制被测试，不是安全保护通过。

控制状态分支：state==1正常输出，state==0只发Enter，其他状态发ClearError再Enter；去掉原85/90°C分支中Disable后继续发普通控制的行为，改为完全依照参考的反馈状态策略。**95°C且状态仍为1时仍会发普通控制；MOS/转子高温错误状态也会自动清错并请求使能。** 不能把它写成“主控高温保护修复完成”，后续带电运行仍需独立许可、温度策略及故障恢复验收。上游Gimbal自身还会读取state决定Enable/ClearError，并未改写其调度/策略。

必要边界适配：帧先检查类型、ID、内嵌ID、DLC=8再计数；非有限命令不编码；MIT增益夹紧到参考范围；参考负满量程编码-1在转无符号前夹紧为0；EMIT无符号限速/限流字段限制为非负可表示范围；沿用LibXR快照/单控制任务契约。没有复制参考全局HAL对象、TIM中断调度或一拖四运行任务。新增字段、命令与在线查询也只允许同一控制任务串行调用，尚无跨控制任务/事件线程并发保证。

量程改变会改变相同编码对应的角度/角速度；先前从QDU车型抄入的yaw_zero等不能视为与新量程一致，必须与本车上位机参数、实际零位/限位重新核对，不能靠换量程取消现有禁用。

#### 9.7.2 本轮验证与交付

本轮证据位于 `build/dm-reference-20261203`：修改前基线与参考SHA256、精确补丁、构建/测试日志、checks.json、verification.json及source-audit.json。官方冻结离线setup/产品生成及正式再生成入口的check_dependencies通过；本轮未修改IOC或调用CubeMX，也未手改生成头。锁文件逐字节不变、参考dm02_test源码摘要不变，旧BMI088/AHRS/底盘/云台/超电补丁保留。

- CAN/达妙主机9/9：原集成、原三缺陷改成正向回归，加上无符号边界/反向、四协议与特殊命令ID/长度/增益/负满量程、参考错误恢复、100ms窗口/断流/恢复及保留旧状态风险、非法帧/NaN拒绝。
- 车型主机8/8：前7场景保持，原高温WILL_FAIL改为正向的“参考温度策略”测试，验证正常状态95°C与错误码0xB分别走普通控制和清错/使能。它验证策略一致性，不验证热安全。当前两套测试均不使用WILL_FAIL掩盖这几项结果。
- ARM Debug链接通过：Flash180996B、DTCM83232B；Release：Flash116656B、DTCM83208B；两者RAM_D2均1344B。DMMotor对象188B，十个主要候选对象共3536B；没有新增任务栈。原上游Referee UI相关编译警告保留，UI仍禁用。
- 完整回归27/27命令退出0，DR16、Referee、CAN、IMU/AHRS、温控、Python及SDK/IRQ/DMA检查通过；自有测试格式、修改工具py_compile、diff检查通过。首次编译中的嵌套配置默认参数及测试指定初始化顺序错误已修正，原失败日志保留。

新测试在 `../tests/can_motor/dm_reference_test.cpp`，恢复补丁仍用 `../tools/apply_vehicle_patches.py`，CMake与官方再生成入口均校验第四份DMMotor补丁。底盘/云台控制栈继续为0，CAN阻断保持；未提交、推送、烧录或连接/驱动实物。后续需实板确认四模式/特殊报文ID和驱动固件兼容、真实反馈/量程/方向/温度及在线恢复行为，软件测试不替代这些验收。
