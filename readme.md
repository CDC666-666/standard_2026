# MC02 Frame_CDC：FreeRTOS 与板载 IMU

> Git归档边界（2026-12-01）：用户本次要求只提交非FreeRTOS改动。已按功能分类保存外设、存储、IMU、AHRS补丁和本文档；FreeRTOS内核/CMSIS适配、配置、启动、TIM6时基、系统选择及内核资源诊断仍保留在工作树，未纳入HEAD。下文构建通过指包含这些未提交内容的完整工作树，不能视为排除RTOS后的HEAD已完成独立固件验收。Standard/tools、Standard/tests位于MC02仓库外，本次不跨仓库提交。

核对日期：2026-12-01，Asia/Shanghai。用户反馈迁移前IMU功能已经完成并检验。本轮将自有源码迁入User/Device/BSP/BMI088，移除文件和组件的test命名，并按用户新要求统一25%加热上限；软件生成/编译验证见下文，本轮未重新进行实板验证。

本次目录迁移及25%上限变更没有连接探针、烧录、复位、运行新固件、启动实际加热或擦写实板 Flash，没有提交或推送。此前只读温度观测见文末记录。工程未连接电机或控制闭环。下文“启动/保存/加热”描述的是用户以后运行固件时的行为。

## 仓库、依赖和工具

实际独立根：`E:/workspace/02_my_projects/5_Frame_CDC/Standard/MC02`。IMU实现开始时为 `main@1c0af0264e2a3d464c93772badcac32063355af7`，当时工作树和 LibXR 子模块干净，仅此一个 worktree。2026-12-01已按文末记录分类提交非FreeRTOS改动，FreeRTOS集成继续保留在工作树；未 fetch BSP 远端，不推断远端最新状态。

| 项目 | 本轮实际版本/固定提交 |
| --- | --- |
| MCU | STM32H723VGT6，LQFP100，Flash 1 MiB |
| LibXR | v2.0.1，`5161373dbe6d9d9fb1904d90e0ebd4344a44047a` |
| xrobot / libxr CLI | `1.0.1` / `6.0.1`，现有 `build/tooling-env`，没有升级 |
| BMI088 | `3c212243ca9bed4e1513e5211ec28e711c22b041`，官方 dev |
| MadgwickAHRS | `e98a223b84e44ca8718fe8e68b4b63577ec70499`，加本地授权零梯度补丁；不是原版未修改源码 |
| CubeMX / SDK | 6.17.0 / STM32Cube FW_H7 V1.13.0 |
| RTOS | SDK 原版 FreeRTOS V10.6.2，CMSIS-RTOS V2，heap_4 |
| ARM GCC | arm-gnu-toolchain 15.2.rel1，CMake/Ninja 使用现有 CLion 2025.3.3 附带版本 |
| 主机测试 GCC | MinGW 15.2.0；只运行主机数值测试程序 |
| 自有代码格式工具 | VS Code cpptools 1.36.0 的 clang-format 23.1.1；旧文档 1.35.6 路径已失效 |

`Modules/modules.yaml` 和 `Modules/sources.yaml` 由官方 CLI 初始化；`xrobot.lock` 由官方 setup 产生并锁定精确提交。装配为 `User/xrobot.yaml` → 官方 `xrobot gen` → `User/xrobot_main.hpp`，未手改生成头，也未绕过摘要检查。用户在本轮复核后明确授权对官方 AHRS 做最小补丁并记录差异；仅 MadgwickAHRS.hpp 有3行新增、1行删除，锁文件继续记录原版基线。LibXR、BMI088、HAL、CMSIS、FreeRTOS 源码未修改；138个SDK文件逐字节核对一致。LibXR/BMI088 checkout干净，AHRS checkout只允许已记录补丁。

补丁保存于 `cmake/patches/madgwick_zero_gradient.patch`。`../tools/apply_official_ahrs_patch.py`检查固定提交并应用补丁，重复执行不重复修改；版本不符、其他文件改动或补丁内容不符会拒绝，不丢弃现场。`cmake/VerifyAhrsPatch.cmake`检查规范化换行后的完整头文件SHA256，缺补丁或有未知差异时阻止配置/构建；原有XRobot摘要检查仍保留。新拉取模块后必须应用补丁再执行`xrobot gen`，不能只依赖`xrobot.lock`恢复修复。

测试和工具分别位于兄弟 `Standard/tests`、`Standard/tools`，不是 MC02 Git 根的一部分，也没有加入父文档仓库。复制/备份本工程时需单独带上本轮新增的外置文件：

- `tools/official_regenerate.py`：本轮官方生成入口；默认只打印计划，`--apply` 才生成并同步。
- `tools/verify_official_integration.py`：SDK、启动链、ELF Flash 和 DMA 布局软件检查。
- `tools/apply_official_ahrs_patch.py`：恢复/核对用户授权的AHRS补丁；`--check`只检查。
- `tools/check_official_ahrs_edge.py`：分别从固定Git原版和实际补丁头提取 Update/InvSqrtf，用真实LibXR类型复现原版缺陷并验证补丁；不是完整模块/RTOS测试。
- `tests/official_imu_contract_test.cpp`：直接测试固件共用的 `User/Device/BSP/BMI088/bsp_bmi088_contract.h`。
- `tests/official_ahrs_numeric_test.cpp`：静止对齐、纯yaw、零加速度、正常路径对照和恢复倾斜输入检查。
- `tests/test_official_ahrs_patch.py`：在隔离副本检查补丁恢复、幂等、未知修改拒绝以及未打补丁时构建拒绝。

历史 `tools/regenerate.py`、`xrobot_project.py`、`verify_algorithms.py` 和原 `tests/CMakeLists.txt` 等仍依赖已撤回的 `Modules/imu` 或 local_modules；本轮未运行或恢复它们，旧 build 结果不作为证据。当前不使用历史 BSP、User_File 或 dm02_test 的实现。

## IMU 自有源码布局

```text
User/Device/BSP/BMI088/
├── bsp_bmi088.cpp          温控门控、命令和观测线程实现
├── bsp_bmi088.h            Bmi088Runtime接口及实例状态
├── bsp_bmi088_config.h     代码温控开关
└── bsp_bmi088_contract.h   单位转换、姿态显示和许可逻辑
```

本目录只组织项目自有适配，不拆分或复制官方驱动。类名为`frame_cdc::Bmi088Runtime`，实例/注册名为`bmi088_runtime`；终端命令`imu`、线程名、Topic、坐标及185秒许可保持原行为。按用户本轮追加要求，YAML中PID的out_limit与门控上限均为0.25（25%），状态文本同步。

工程根CMake显式添加嵌套的bsp_bmi088.cpp；生成的LibXR.CMake继续只扫描User顶层，因此无漏编译或重复编译。app_main用户区通过完整User相对路径包含头文件。app_main.*、xrobot_main.hpp、flash_map.hpp及产品/平台YAML留在原位，官方Modules和已授权AHRS补丁不移动。生成顺序仍为LibXR平台生成、补丁核对、XRobot生成；检查工具递归扫描User源码。自动化测试仍位于Standard/tests，保留测试文件的test命名。

下方历史记录中的旧User/imu_test路径和ImuTest符号只代表当时版本；当前源码定位以上述目录为准。迁移不会自动更新实板已经烧录的固件。

## 硬件依据与生成配置

本轮重新读取本地板卡资料（参考包只读）：

- `../../damiao_mc02_bsp-main/damiao_mc02_bsp-main/ref/dmmc02_电路原理图240124.pdf`
- 同目录 `dmmc02_主文档.pdf`（DM-MC-Board02）及板载 `bmi088.pdf`。
- [板卡手册公开副本](https://community.st.com/ysqtg83639/attachments/ysqtg83639/stm32-mcu-products-forum/279593/1/%E8%BE%BE%E5%A6%99%E7%A7%91%E6%8A%80DM-MC-Board02%E7%94%B5%E6%9C%BA%E5%BC%80%E5%8F%91%E6%9D%BF%E4%BD%BF%E7%94%A8%E8%AF%B4%E6%98%8E%E4%B9%A6V1.0.pdf)。

资料确认 BMI088、SPI 接线和加热 MOS 电路；没有读取实板版本或芯片 ID。将来实板若与 2024-01 资料不同，先核对丝印和线路。

| 功能 | 配置/生成名称 |
| --- | --- |
| SPI2 | PB13 SCK、PC1 MOSI、PC2_C MISO；mode 3、8 bit、MSB first、4 Mbit/s |
| 加速度计 CSB1 | PC0，高电平空闲，`imu_accl_cs` |
| 陀螺仪 CSB2 | PC3_C，高电平空闲，`imu_gyro_cs` |
| 加速度计 INT1 | PE10，`imu_accl_int`；官方模块不使用它触发采样 |
| 陀螺仪 INT3 | PE12，下降沿，`imu_gyro_int`；官方采样触发源 |
| 加热 | PB1 / TIM3_CH4，PWM1、高有效；原理图为带下拉的低侧 MOS，高电平加热 |
| 终端 | USART1 TX=PA9 / RX=PA10，115200、8N1；板卡手册的 UART 接口 |
| SWD | PA13/PA14 保留，未使用 |

CPU/AHB/APB 均为 HSI 64 MHz。SPI 内核 CKPER=HSI 64 MHz，分频16得到4 MHz；USART16910 使用 APB2 64 MHz。新增外设后 CubeMX 在 VOS3 下报告 Clock 不可生成，VOS2 配置通过，生成代码也使用 SCALE2。没有把未启用外设的 PLL/USB 缓存频率当作有效时钟。

## FreeRTOS、启动和内存

启动链：`main → HAL/时钟/GPIO/DMA/SPI2/TIM3/USART1 → osKernelInitialize → MX_FREERTOS_Init → osKernelStart → StartDefaultTask → app_main → PlatformInit → XROBOT_MAIN`。app_main 只在已启动调度器的任务中运行，没有在裸机上下文构造无限循环官方模块。

HAL 使用 TIM6 的 1 ms tick，IRQ 优先级0；LibXR 使用生成的 `STM32TimerTimebase(&htim6)` 获取微秒时间。RTOS 使用 SysTick 1 kHz，SVC/PendSV/SysTick 使用内核端口实现。最大可调用 RTOS API 的 IRQ 边界为5；EXTI15_10、USART1、DMA1 Stream5/6 和 SPI2 为5，TIM6 不调用 RTOS API。CubeMX 使用 ARM_CM4F GCC 端口（其生成选择，适用于此 Cortex-M7 浮点上下文），没有自行替换内核源码。

| 线程/用途 | 栈配置（字节） | FreeRTOS 优先级 |
| --- | --- | --- |
| 默认装配/监视 | IOC 2048 words，生成 `2048*4`=8192 | CMSIS Normal=24 |
| BMI088 | 4096 | REALTIME=44 |
| MadgwickAHRS | 4096 | HIGH=33 |
| 自有 heater_guard | 2048 | HIGH=33 |
| 自有 imu_output | 4096 | LOW=11 |
| 终端 | 3072 | LOW=11 |
| LibXR 软件定时器 | 2048 | MEDIUM=22 |

固定 LibXR 的 `Thread::Create` 将**字节数除以 sizeof(StackType_t)并向上取整**传给 xTaskCreate。configMAX_PRIORITIES=56，configTICK_RATE_HZ=1000，RTOS heap=65536 B，configCHECK_FOR_STACK_OVERFLOW=2；用户区的溢出 hook 调用 Error_Handler 停止。CMSIS/内核自己的 idle/timer 任务另有开销，未做实板栈水位和峰值堆测量。LibXR 的 C++ new 使用 RTOS 堆，不能把链接脚本 `_Min_Heap_Size=512` 解释为其总堆。

编译时 LibXR 的 `libxr_system.cpp:7` 会输出建议关闭 `configUSE_TIMERS` 的 `#warning`。本工程保留 `configUSE_TIMERS=1`：固定 CubeMX 的 `FREERTOS-v8.0.0_Cube_Modes.xml` 在 CMSIS-RTOS V2 下将其限制为1，当前生成的 `configUSE_OS2_TIMER=1`、`configUSE_OS2_EVENTFLAGS_FROM_ISR=1` 和 `INCLUDE_xTimerPendFunctionCall=1` 也与之配套。应用没有直接调用 osTimer/xTimer；BMI088 加热使用的是 LibXR 独立的定时任务机制。此警告是资源优化建议，不是 RTOS 或温控失败；额外开销包括原生 timer 任务的256 words（1024 B）栈、队列及控制块，已包含在当前构建/运行资源配置中。不能只手改生成头的一个宏关闭它；如以后需要裁减，应一起调整官方生成流程和CMSIS可选接口再完整验证。本次不改上游、不屏蔽告警，已有 Debug/Release 完整构建均在该警告下成功。

SPI 没有 DMA，生成的 DMA 阈值为 UINT32_MAX，使用同步阻塞 SPI。UART 使用 DMA1 Stream5 RX / Stream6 TX；LibXR 初始化 RX 为 circular。长期存在且32字节对齐的 RX128/TX512缓冲放入 `.dma_uart (NOLOAD)`，map 验证地址 `0x30000000..0x3000027F`，属于 D2 SRAM，DMA1 可访问；不在 DTCM。当前代码不启用 D-cache，故没有缓存脏行问题。以后启用 cache 必须重新做 MPU/clean/invalidate 分析，不能仅保留这次编译结果。NOLOAD 数据只在 DMA/驱动完成接收后使用。

## 官方数据链与自有适配契约

官方 [项目管理](https://xrobot.work/docs/proj_man)、[BMI088 固定源码](https://github.com/xrobot-org/BMI088/blob/3c212243ca9bed4e1513e5211ec28e711c22b041/BMI088.hpp)、[Madgwick 固定源码](https://github.com/xrobot-org/MadgwickAHRS/blob/e98a223b84e44ca8718fe8e68b4b63577ec70499/MadgwickAHRS.hpp)是本轮装配与接口依据。

顺序为真实 PWM/RamFS/Database → 自有 `Bmi088Runtime` PWM 门控 → 官方 BMI088 → 官方 MadgwickAHRS。门控通过用户区的 `XR_REGISTER(bmi088_runtime, LibXR::PWM)` 登记；BMI088 的 heater_pwm 显式使用它，而它透传真正生成的 `pwm_tim3_ch4`。不存在空壳 PWM、Database 或 RamFS。

初始 gyro ODR=200 Hz/BW23 Hz、±500 dps，accel ODR=200 Hz/±6 g；用于静止和手动旋转独立测试，降低64 MHz CPU/终端负载，不宣称满足运动闭环带宽。输出限5 Hz，串口约每秒1–2 KiB（依数值位数变化），115200/8N1 理论约11.5 KiB/s，日志和手工 show 命令会叠加。采样/解算实时性能未经实测。

官方 gyro/accl 发布和 AHRS 订阅**显式统一**为 `imu_gyro` / `imu_accl`。官方 accel Topic 保留 g；gyro 保留 rad/s；AHRS 发布 `ahrs_quaternion` 和 `ahrs_euler`。项目输出在自有边界将 g×9.80665 转为 m/s²，不改上游 Topic 契约。加速度是包含静止重力响应的比力，未扣重力、未估计位置。

当前只测试板卡，测试机体系定义为 BMI088 数据手册传感器右手轴，sensor→test-body 使用单位四元数 `(1,0,0,0)`；尚无整车安装，**不声称这已对应车辆 x前/y左/z上**。装车时须重新实测并设置 sensor→body 旋转，两种原始量应用同一旋转。四元数按 Hamilton **w,x,y,z** 显示，解释为 `q_world_from_body`，`v_world=q*v_body*conj(q)`；world 的 z向上，yaw参考没有绝对方位。自有欧拉显示先检查并归一化四元数，再计算 Z-Y-X 的明确命名 `yaw/pitch/roll`，单位 rad；yaw/roll 在 ±π，pitch 在 ±π/2，俯仰奇异位姿的 yaw/roll 不唯一。没有新增 EKF。

`User/Device/BSP/BMI088/bsp_bmi088.{h,cpp}` 只负责真实 PWM 许可和观察输出；`bsp_bmi088_contract.h` 是纯数值/许可逻辑。自有对象由 app_main 的自动变量持有，XROBOT_MAIN 永不返回，借用生成硬件与 RamFS 至固件结束。RamFS只借用命令节点地址，因此`command_file_`由Bmi088Runtime成员持有，不再注册构造函数局部节点；Bmi088Runtime禁止复制/移动，保持线程和节点地址稳定。PWM/终端/观察线程用 Mutex 串行访问门控状态，打印放在锁外；不得从 ISR 调用。观察线程每1 ms检查官方 ASyncSubscriber 的私有缓冲，复制 payload和时间戳后再等待下一条，5 Hz输出，不以全局共享变量交换快照。

输出字段：`t_low_us` 为 AHRS 消息原始 IRQ 时间戳的低32位，约71.6分钟回绕；`age_a/age_g/age_q` 和 `dt_us` 均为 µs，age过大时饱和到 UINT32_MAX。dt 是最近观察到两条 AHRS 消息的间隔，可能包含丢过的中间消息，不是5 Hz打印间隔。`raw_fresh` 要求两个原始 Topic 均已收到、数值有限、各自年龄<50 ms；`valid` 另要求 AHRS 已收到、年龄<50 ms、四元数范数平方与1偏差<0.01、0<dt<50 ms。初始默认数值及失效后保留值**不能当作有效测量**，始终先看标志。`valid=0` 时显示角默认零也不是姿态结论。

这些标志只能描述 Topic 和数值状态：上游重发的旧 payload 可能带新时间戳，所以不能证明 SPI 成功或所有测量物理可信。

## 温控、标定和 Flash

官方模块固定配置约30 kHz PWM、50 ms温控周期。64 MHz定时器不能整除30 kHz，实测频率/占空比以后用示波器检查。目标40 °C，PID `k=1,p=0.02,i=0,d=0,i_limit=0,out_limit=0.25,cycle=false`。源码定义 `e=k*(target-feedback)`，输出 `p*e+i*∫e-d*feedback_derivative` 再限幅。p单位为占空比/°C；这是新选的保守首次 P 控制参数，不是借用另一板卡整定，也不保证能达到40 °C或消除静差。

当前温控由 `User/Device/BSP/BMI088/bsp_bmi088_config.h` 的 `inline constexpr bool imu_heater_enabled = true;` 控制，入口把开关值传给Bmi088Runtime。true表示本次启动中首次收到新鲜原始数据后自动加热一次，不需要串口；false表示硬禁止加热，串口命令也无法绕过。自动许可在首个新鲜采样时开始，最长185秒、硬限幅25%；到期、数据失鲜后不自动续期/重启。PWM请求和独立10ms门控任务共用许可判断；原始Topic过期或观察心跳超过50ms时归零并撤销许可。可选的 `imu heater_off` 同时取消尚未消费的自动启动请求；`imu status`新增code_enabled并保留许可、请求/应用占空比、raw_fresh和RTOS资源信息。代码开关修改后必须重新编译并下载，旧实板固件不会随本地文件编辑而改变。

**没有独立过温传感器/自动过温切断。** 上游温度字段私有、无温度 Topic，且存在旧数据和并发限制，当前门控不能提供物理安全认证。温度通过官方 `bmi088 show`人工观察；CPU卡死/中断关闭时软件门控无法切断PWM。首次测试须能立即断电，不能无人值守加热。

终端停止响应边界：当前Terminal同步调用命令，`bmi088 show`在循环打印结束前、`bmi088 cali`在约185秒流程完成前都会占用同一终端线程，期间输入`imu heater_off`不保证立即执行，不能将发送命令等同于已关断。首次温控宜使用`bmi088 show 1000 200`短窗口并能立即物理断电；首次标定先关闭加热，只验收环境温度下的标定与保存流程。需要恒温标定时，应先解决持续温度观察、及时停止及覆盖全程的许可策略，再单独验收，不能仅靠185秒许可认定完成。

官方静止标定入口 `bmi088 cali`，先等待3 s，再120 s平均、1 s间隔、60 s残差检查、1 s间隔，约185 s，加上打印/调度延迟。是“要求用户保持静止”的平均法，**没有自动静止识别或运动拒绝**。零偏单位 rad/s、属于旋转前传感器坐标，先相减再 rotation；保存键 `bmi088_gyro_data`，数据是3个float，启动时构造 Key 从真实 Database加载。

Flash布局由生成 `flash_map.hpp` 与固定 H723 HAL 对齐核对：8×128 KiB，最后两个扇区作主块/备份：

| 区域 | 地址范围（含端点） |
| --- | --- |
| 固件/向量表 | `0x08000000..0x080BFFFF`，链接FLASH长度768 KiB |
| Database 主块 | `0x080C0000..0x080DFFFF`，sector6 |
| Database 备份 | `0x080E0000..0x080FFFFF`，sector7 |

HAL的 `FLASH_NB_32BITWORD_IN_FLASHWORD=8`，因此本配置最小编程单元32 B，DatabaseRaw模板使用自动粒度。以实际固定头文件为准，没有套用其他H7型号布局。两种ELF的所有Flash装载段已检查小于0x080C0000。

Database构造时会初始化/恢复无效块，首次运行就可能擦写这两个扇区；标定末尾 Key::Set保存，Flash失败会触发REQUIRE，命令的“saved”字符串不代替掉电验证。单Bank Flash擦写可阻塞取指和采样，不能保证标定保存期间无丢样；不能在此时接控制闭环。烧录前避免全片擦除，保护标定区；升级数据库格式或使用错误芯片布局可能丢失参数。

## 软件验证结果与限制

本轮迁移证据位于`build/user-device-migration/`：`baseline.json`、`before/`、`source-comparison.json`、`generation.log`、两配置configure/build日志、`software-checks.log`和`artifacts.json`。运行主体经去除命名、include/guard、注释及上限提示差异后与迁移前一致；行为配置的明确变化仅为用户追加要求的PID输出上限0.15→0.25。两配置均确认嵌套源码只编译一次，旧源码和旧产品命名已移除。

迁移前发现门控函数已有0.25上限，而旧主机断言仍期望0.15，基线测试已失败。本轮未回退该实现；按用户新要求将PID、门控、提示及断言统一为25%，修正后的主机检查通过。

本轮重新配置且 clean-first 构建，最终自有诊断修改后两配置又增量重链接。结果来自当前源码，不使用撤回前固件。

| 项目 | 结果 |
| --- | --- |
| CubeMX隔离生成 | 成功；SDK不迁移；保留Core用户区 |
| LibXR + xrobot生成 | 成功；libxr之后重新xrobot gen；frozen锁检查通过 |
| 生成可重复性 | `build/official-regenerate-990r8jgh/diff.json`为空；未覆盖自定义链接脚本/工具链/presets |
| Debug | 迁移及25%上限版构建成功，FLASH 127616 B，DTCM 74600 B，D2 640 B |
| Release | 迁移及25%上限版构建成功，FLASH 99300 B，DTCM 74560 B，D2 640 B |
| 自有逻辑主机测试 | 通过：单位姿态、正/反yaw、pitch奇异边界、roll、无效范数/NaN、许可边界/回绕、限幅/失鲜 |
| SDK/第三方 | 138文件与固定SDK逐字节相同；已有Drivers无差异；LibXR/BMI088干净，AHRS仅授权补丁 |
| 内存软件检查 | 两ELF固件段未进入Database区；DMA缓冲在D2；当前不启用D-cache |
| 格式 | 选定自有代码clang-format检查通过；未批量重排第三方/生成代码 |
| AHRS 数值回归 | 原版NaN复现；补丁版静止对齐、纯yaw、零加速度、正常路径对照和恢复倾斜输入通过 |
| 补丁可恢复性 | 隔离副本的干净恢复、重复应用、未知改动拒绝、未打补丁构建拒绝均通过 |
| 实板 | 未连接、未运行，所有硬件/温升/漂移/实时性均待验证 |

最终 ELF SHA256：

- Debug：`979a63bce693018a84255e8f2b820d4d9aa59c9c0eca738caf8216e5f5677de2`
- Release：`4bbf59e9e1ba719439d1faf55b337770253244fbddee33deb63a1cd1e9418f94`

证据集中在 `build/integration-20261201/`：早期集成的`debug/release-configure.log`、`debug/release-build.log`（clean-first）、`debug/release-build-final.log`、`regeneration-repeat.log`、`ahrs-edge.log`保留原时点语境；本轮修复后的产物以最新ELF、`software-checks.json`、`fix-tests.log`和上方哈希为准。本轮已重新配置/编译两种固件，并执行`xrobot setup --frozen`、补丁核对及`xrobot gen`；未再次运行完整CubeMX生成。该目录被忽略，需另行留存。ELF文件字节数含符号，不等于Flash用量。静态栈报告不是调用链峰值或水位实测。

上游限制与本轮授权修复：

1. BMI088构造会无限重试初始化，成功前后续AHRS装配不会执行；50 ms中断超时仅告警。采集SPI返回状态未形成有效性Topic；全零原始数据保留旧值，之后仍发布新时间戳；监视器本身不能识别全部失效。
2. 固定Git原版Madgwick在单位姿态、gyro=(0,0,0)、accel=(0,0,1)的精确对齐输入下会零梯度除零并产生NaN，本轮仍用原版函数复现作为对照。经用户明确授权，实际源码只增加梯度范数检查：范数为0时校正因子为0，保留陀螺积分，不伪造输出；非零梯度沿用原计算。补丁数值回归通过，尚无实板精度/实时性证据。此补丁不解决任意非有限输入、长停顿恢复或上游内部并发问题，也不承诺所有输入都可恢复。
3. Madgwick无磁力计绝对航向观测、保留最近加速度，长时间间断后没有完整恢复策略。BMI温控和终端读数/标定状态、AHRS监视字段存在跨线程直接访问，自有锁不修复上游内部的数据竞争。
4. 标定无运动检测、无零样本除零保护；数据中断时不要运行cali，若标定中断需废弃结果。没有温度硬保护。保存/初始化Flash会影响采样。
5. `git diff --check`报告CubeMX生成CMake的若干尾随空格，保留生成器原样；自有代码单独格式检查通过。重复生成仍有CubeMX可选引脚/FreeRTOS字段提示，但最终生成成功、实际配置和源码已核对，不将提示隐藏为零告警。

## 可复现命令

在 `Standard/MC02` 中运行（仅生成/构建/主机软件检查，无硬件命令）：

```powershell
$env:Path = 'D:\Apps\arm-gnu-toolchain-15.2.rel1-mingw-w64-x86_64-arm-none-eabi\bin;D:\Apps\Clion\CLion 2025.3.3\bin\cmake\win\x64\bin;D:\Apps\Clion\CLion 2025.3.3\bin\ninja\win\x64;' + $env:Path
# 默认只展示生成计划；--apply实际在build隔离目录生成、备份并应用
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py
& build/tooling-env/Scripts/python.exe ../tools/official_regenerate.py --apply
# 仅平台参数修改，也须在libxr之后更新XRobot摘要
& build/tooling-env/Scripts/libxr.exe stm32 setup -d . --xrobot
& build/tooling-env/Scripts/xrobot.exe setup --frozen
& build/tooling-env/Scripts/python.exe ../tools/apply_official_ahrs_patch.py
& build/tooling-env/Scripts/xrobot.exe gen
cmake --preset Debug --fresh
cmake --build --preset Debug --clean-first --parallel 4
cmake --preset Release --fresh
cmake --build --preset Release --clean-first --parallel 4
& D:/Apps/mingw64/bin/g++.exe -std=c++20 -Wall -Wextra -Werror -I User ../tests/official_imu_contract_test.cpp -o build/integration-20261201/imu_contract_test.exe
& build/integration-20261201/imu_contract_test.exe
& build/tooling-env/Scripts/python.exe ../tools/verify_official_integration.py
& build/tooling-env/Scripts/python.exe ../tools/check_official_ahrs_edge.py
& build/tooling-env/Scripts/python.exe ../tests/test_official_ahrs_patch.py
& 'C:/Users/Lenovo/.vscode/extensions/ms-vscode.cpptools-1.36.0-win32-x64/LLVM/bin/clang-format.exe' --dry-run --Werror User/Device/BSP/BMI088/bsp_bmi088.cpp User/Device/BSP/BMI088/bsp_bmi088.h User/Device/BSP/BMI088/bsp_bmi088_contract.h ../tests/official_imu_contract_test.cpp
```

数值测试exit=0现在要求原版缺陷复现和补丁版回归断言同时通过，不能仅凭原版NaN复现判定修复成功；这仍只是提取真实函数体的主机数值测试，不是完整RTOS/实板测试。SDK检查工具使用上述本机固定SDK路径，移机后需显式修改工具路径并重新核对，不能静默安装/升级。

## 后续实板调试：由用户自行操作

1. **烧录前。**本次代码开关true固件会在数据新鲜后自动加热一次；进行断点/单步检查应先使用false配置固件。确认板卡/芯片型号与2024-01资料一致，电机和闭环均断开，保留可靠断电手段；先阅读上述AHRS缺陷与Flash行为。选择本轮 `build/Debug/MC02.elf` 便于调试，或 `build/Release/MC02.elf`做后续运行对比，核验哈希/时间。重生成或重编译后哈希会变，应重新执行软件检查。先备份已有sector6/7参数，烧录只覆盖固件区，避免mass erase；首次运行Database可能初始化扇区。不要直接执行旧的一键烧录任务而忽略其擦除策略。
2. **终端。**使用3.3 V TTL USB串口适配器：适配器RX接板PA9/TX，TX接PA10/RX，共地，115200 8N1，无流控；不要把RS232电平或5 V TX接入。按手册确认UART插座针序（GND/TX/RX）。本固件未启用USB CDC，直接连接板Type-C不会自动得到本测试终端。输入`ls`应看到`bmi088`、`ahrs`、`imu`；命令行由RamFS解释。
3. **ID与原始采样。**初次运行保持加热关闭，输入`imu heater_off`；观察初始化成功日志。初始化检查的期望ID为accel=0x1E、gyro=0x0F；如需读实际数值，用用户后续调试器在BMI088::Init读取局部accl_id/gyro_id，当前没有独立ID命令。用`bmi088 show 3000 200`查看官方原始g、rad/s和°C，同时看自有a、g和raw_fresh。重复Init失败不要继续标定/加热，检查片选、SPI模式/供电和芯片身份。
4. **轴向/重力。**按BMI088数据手册标记逐个轴朝上，静止该轴应约±1 g（自有输出约±9.80665 m/s²）；记录PCB与传感器轴关系。逐个正轴按右手方向转动，确认对应gyro正号；装车后再落实前左上变换，不用文件默认rotation假定安装方向。
5. **姿态/时间。**先检查`raw_fresh=1`、`valid=1`再解释数值；四元数wxyz范数应接近1。手转约90°与yaw/pitch/roll的rad变化对照，远离pitch=±π/2。200Hz下dt通常接近5000 µs，检查age、异常间隔与观测丢帧；这不是已实测保证。零梯度NaN已有本地补丁及主机回归；若实板仍出现NaN/valid=0，应检查是否漏打补丁、原始数据、时间间隔及其他数值/并发问题，保存日志，不用打印的零欧拉角宣称稳定。`ahrs show 3000 200`可与自有输出对照，但其有效性保证更弱。
6. **首次温控。**本次代码开关流程：先在false配置固件下确认采样及温度正常，再将 `User/Device/BSP/BMI088/bsp_bmi088_config.h` 的 `imu_heater_enabled`设为true，重新编译并下载本次新固件，连续运行，不保留高频断点。首次数据新鲜后会自动进入一次185秒加热许可，EmberProbe观察 `bmi088.temperature_`（°C）及 `bmi088.target_temperature_`（40°C），无需串口。占空比应≤0.25，到期/失鲜后关闭且不自动重新许可；不要因低功率达不到40°C直接提高上限。温度超过45°C、异常升温、数据不更新、供电异常时立即物理断电。45°C仅为人工停止阈值，固件没有独立过温保护。若串口已接，也可用 `imu status`和短窗口 `bmi088 show 1000 200`辅助观察、`imu heater_off`停止；命令同步占用时不保证及时处理。用示波器确认PB1约30kHz、有效极性及关断电平，再考虑后续整定。
7. **静止零偏。**先决定标定温度（环境温度或以后已验证的恒温点），固定板卡，记录温度与`bmi088 list_offset`，确认raw_fresh持续为1。输入`bmi088 cali`，约185秒不触碰板卡，连续观察供电/采样是否异常；命令占用终端至完成，但自有输出继续。加热许可精确为185秒，代码自动模式从首个新鲜采样开始，可选串口模式从`heater_on`执行时开始；预热、输入命令及打印/调度会额外耗时，**185秒许可仍不保证完整标定期间恒温**。本轮没有擅自加长或自动续期；恒温标定须以后实际确认热稳定和覆盖时长，不能仅凭修改时限判定通过。完成后`bmi088 list_offset`记录rad/s结果；再次静止观察gyro均值。无样本或发生运动则结果不可信，即使命令打印saved。
8. **掉电保持。**记录标定值、温度及保存完成时刻，等写入完成后由用户断电重启；无需重新烧录。再次`bmi088 list_offset`比较值，并观察静止gyro；新启动按代码开关执行：false保持关闭，true在首个新鲜采样后再次自动许可一次。若恢复默认值，检查是否mass erase、Flash型号/边界/写入失败或数据库格式不匹配，不先执行清空或重新标定来掩盖问题。
9. **异常排查。**`BMI088 wait timeout`检查PE12下降沿/EXTI15_10 IRQ优先级及SPI；Init重复失败检查0x1E/0x0F、片选高电平、4Mbit/s和mode3。串口乱码检查电平/共地/波特率；无命令检查UART DMA5/6、D2缓冲、终端线程。`imu status`查看RTOS剩余堆、终端栈words×4；其他任务用后续调试器检查各TCB高水位，不把链接RAM占用当运行余量。数据新鲜但不动仍可能是上游保留旧值。NaN检查补丁是否存在并保留原始输入/时间记录。Flash保存时短暂丢样单独记录。
10. **静态yaw漂移。**温度稳定且数据有效后固定板卡，至少记录10分钟q/yaw、时间戳、温度和gyro均值；yaw先解包跨±π，计算每分钟/每小时变化并注明温度和标定条件，比较不同采样/滤波设置时一次只改一个变量。若AHRS进入NaN，终止本次漂移统计，不能补零。六轴IMU没有绝对航向观测，重力只能约束倾斜，yaw长期漂移不可保证消除；静止零偏标定和温控只能减小部分误差。不要把短时yaw平稳等同长期绝对航向正确。


## 历史与本轮记录

2026-11-30 建立撤回后基础README时工程为裸机、没有IMU，先前记录HEAD为34333ca；本轮开始重新核对为main@1c0af026且干净。2026-12-01按当前授权接入真正FreeRTOS、官方模块、真实温控/数据库依赖及独立测试适配，完成生成、双配置构建和上述软件检查。新功能尚未实板验收；初始发现的官方零梯度缺陷已记录，用户后续加入最小本地补丁并通过数值回归。所有新项目说明继续统一维护本文件；没有建立第二份项目状态文档。

2026-12-01 后续审查与修复：用户要求修复两处问题并将加热许可改为185秒；核实官方master/dev均未修复零梯度后，用户进一步明确授权“允许对官方AHRS做最小补丁，并记录差异”。在`main@1c0af026`未提交现场中，将ImuTest命令节点改为常驻成员并禁止复制/移动；统一185秒许可判断和命令说明；在固定AHRS头添加零梯度保护，保留可恢复补丁及构建强校验。XRobot frozen解析/生成、Debug/Release构建、许可边界/回绕、原版与补丁数值对照、补丁恢复/幂等及未知变更拒绝均通过。LibXR/BMI088/SDK未改，AHRS仅授权差异；未连接探针、烧录、运行加热、操作实板Flash或提交/推送。185秒从许可命令起算，不声称已保证完整恒温标定。

### 2026-12-01：用户修复后的独立复验

重新核对实际 checkout：AHRS 仍固定在 e98a223，工作树仅保留已记录的3行新增/1行删除补丁；未修改或撤销用户补丁、命令节点生命周期或185秒许可调整。本次实际复跑补丁完整性检查、提取真实函数的数值回归、隔离副本补丁恢复/幂等/未知改动拒绝/缺补丁配置拒绝检查，均通过。Debug、Release 均重新配置并构建成功（FLASH分别127472 B、99680 B）；SDK、启动链、DMA及Flash边界检查通过。记录位于 `build/ahrs-fix-review/`，最新ELF哈希见上表。

此前“零梯度缺陷尚未解决”的结论已被本次实际源码和回归结果更新为“本地补丁修复、软件回归通过”。此结论仅覆盖已测试数值路径，不代表任意非有限输入、完整RTOS运行或实板精度/时序/温控/持久化均已验证；本次没有接触实板。

## 使用 EmberProbe 分阶段验收

2026-12-01只读核对：插件选择 `build/Debug/MC02.elf`、`cmsis-dap.cfg`、`stm32h7x.cfg`，RTOS设置为空、SVD为空。插件保存的历史连接信息不代表本次已连接或确认芯片。本节编写时没有连接/暂停/复位/烧录实板。

1. **准备配置。**VS Code打开本MC02目录，使用Debug ELF；EmberProbe的RTOS配置填写大小写一致的 `FreeRTOS`。若launch另有rtos参数，以launch为准；改变RTOS识别需完整停止后重新启动调试。根据实际已插探针选择设备，确认SWD连接、电源与共地，勿仅据保存的CMSIS-DAP设置假定探针一致。SVD空不影响源码/局部变量调试，查看外设字段前再选择匹配H723的SVD。
2. **区分启动和附加。**“启动调试”可能比较Flash后下载并复位目标；“附加”不下载不复位，但会暂停CPU，必须确认实板固件与本地ELF一致后才相信源码位置/对象布局。首次烧录注意保留0x080C0000..0x080FFFFF参数区，避免全片擦除。具体实板操作由用户执行或另行明确授权Agent。
3. **启动链断点。**先不启用加热。可在 `Core/Src/freertos.c` 的 `app_main();`、BMI088::Init的两个ID读取后（`Modules/xrobot-org/BMI088/BMI088.hpp`，`if (accl_id != ...)`处）、`User/imu_test.cpp` 的打印行设置源码断点。遇到优化移行/变量optimized out，应以断点实际验证地址和作用域为准；本工程Debug仍优化LibXR库。芯片ID预期accel=0x1E、gyro=0x0F；若失败，查看Init调用栈和实际局部值。Error_Handler可设诊断断点。
4. **任务检查。**自由运行至初始化成功，再暂停一次查看FreeRTOS任务列表及对应调用栈：defaultTask、bmi088_thread、ahrs、libxr_timer_task、terminal、heater_guard、imu_output以及内核任务。BMI088可能等待新数据，AHRS可能等待gyro，其他周期任务可能延时，这些状态本身不是死锁证据。检查栈水位/堆余量，不能把单次暂停、TCB保存SP或填充估计当成运行峰值。任务未出现先确认初始化是否完成及RTOS识别配置，不直接断定调度器故障。
5. **断点处检查数据。**在 `ImuTest::Observe` 的打印行查看a（m/s²）、g（rad/s）、q（wxyz）以及raw_fresh、valid、age_a/g/q、interval；这些是观察线程的局部变量，应从当前任务/栈帧的Locals展开，不保证可直接加到Live Watch。在BMI088采样线程栈帧可展开bmi088，观察gyro_data_、accl_data_（g）、temperature_、dt_gyro_；AHRS线程中展开ahrs的quaternion_、dt_。若需要连续曲线，先通过ELF变量搜索定位生成的静态bmi088/ahrs实例，再选择能解码的标量叶字段，不猜全局名称或对象地址。
6. **连续采样验收。**移除/禁用高频采样、解算、输出断点，连续运行，用USART1终端记录：`imu status`、`bmi088 show 3000 200`、`ahrs show 3000 200`和自动5Hz输出。检查raw_fresh/valid、重力及正轴旋转方向、q范数和姿态变化。200Hz的消息间隔预期约5000µs，观察到的dt可能包含中间丢帧；断点停顿会改变时序，不能把单步结果作为超时、丢样、抖动或漂移验收依据。Live Watch默认30Hz同样不能证明200Hz每帧无丢失。
7. **最后才做加热和标定。**调试断点可能暂停全部软件，而TIM3 PWM仍继续；先 `imu heater_off` 并确认applied=0，再暂停/单步。加热、标定和漂移测试采用连续运行及终端记录，步骤、45°C人工停止阈值和185秒许可限制按上节执行。CPU卡死时软件门控无法保证关闭，必须能物理断电。185秒许可与约185秒标定同量级，没有预热和调度余量保证，不能据此声称恒温标定完成。

建议保存验收证据：烧录ELF哈希、ID值、启动后任务/栈截图、六面静止与正向旋转记录、连续时间戳/有效性日志、温度/占空比记录、标定值以及断电重启后的读回值。完成某一阶段后再记录该阶段通过；源码单步、连续运行和掉电保持分别验收。

### 2026-12-01：EmberProbe 实板温度只读观测

按用户要求将 `bmi088.temperature_`（°C）和 `bmi088.target_temperature_`加入侧边栏及波形图#1。本轮插件报告standalone-sampling正在运行、约30Hz，ELF/已烧录记录匹配（SHA256 `2f2e34df52b3a511684bf9004545e717ba92dc23c2287ded41b8fc3929def5a3`）；实际读到温度23.375°C、目标40°C，IMU消息时间戳也可读取。这只验证了当前取值和显示通路，未证明温控性能或完成完整实板验收。

本轮没有写RAM/寄存器、烧录、复位或发出加热命令。加热门控是app_main中的局部对象，经基类PWM指针无法由当前插件类型路径访问；没有绕过门控。Windows枚举COM13为探针复合设备的串口，端口可打开，但115200/8N1读取没有固件输出，仍需确认USART1接线后使用固件 `imu heater_on` 命令。温度观察可以继续，不代表加热已经启用。

补充观测：用户确认尚未连接USART1串口线，因此未发送加热命令。随后以500ms间隔连续读取4次，`uwTick`均为242287、IMU时间戳均为242284254µs、温度均为23.375°C；读数没有推进，不能将该温度认定为已持续更新的实时测量。插件采样连接活跃不等于固件采样正常；CPU暂停、异常/时基停滞或读取链路状态仍需区分，当前证据不足以确定原因。临时诊断观察项已移除，保留用户原有曲线及温度/目标温度。加热仍未由本次操作启用。

## 代码温控开关契约（2026-12-01）

`User/imu_test_config.h`提供不可变编译期开关 `frame_cdc::imu_heater_enabled`，本次按用户要求设为true。入口在用户区把配置传入ImuTest并复制到私有门控。true仅在首次原始数据新鲜时自动授予一次185秒许可；false在PWM请求、门控线程和串口命令入口都禁止加热。首次启动请求被消费后，失鲜或到期不会自动再启动；串口停用或硬件Disable也取消未消费的自动启动。40°C目标、15%限幅及50ms数据/心跳检查保持原值，无独立自动过温保护。

状态由ImuTest持有；HeaterStartupGate只维护复制的使能配置与一次性启动状态，调用均位于现有Mutex内；不新增可变全局、不修改官方模块。观察线程在新鲜度判断后提交启动请求，PWM计算和独立门控线程继续执行实际输出及关闭。主机检查覆盖开关false、等待首个新鲜数据、仅请求一次及提前取消，并沿用许可到期/回绕和失鲜限幅检查。配置修改只影响重新编译和下载后的固件，本次不下载、不操作实板。

### 2026-12-01：代码温控开关实现与验证

已实现 `User/imu_test_config.h: imu_heater_enabled=true`，只编辑自有适配与app_main用户区；官方xrobot gen完成，生成头未手改。开关false禁止输出，true仅消费一次首次新鲜采样启动请求；取消、数据失鲜或185秒到期后不自动重新启用。既有串口命令保留为可选入口，不是代码启用的前提。温控目标40°C、15%占空比上限不变。

主机共享逻辑测试通过（开关禁用、等待新鲜数据、一次性启动、提前取消、185秒许可边界/回绕与失鲜限幅）；选定自有文件clang-format检查通过。Debug/Release重新配置构建通过，FLASH分别127600 B/99808 B；DTCM 74568 B，D2 640 B。SDK、Flash/DMA布局检查通过，LibXR/BMI088无改动，AHRS仍仅保留既有3行新增/1行删除补丁。证据位于 `build/code-heater-switch/`，新产物哈希见上方。没有下载或启用实板加热；新ELF与此前已烧录的固件不同，后续必须下载匹配固件后才可用其地址解读Live Watch。

### 2026-12-01：温控调参前的只读核对

当前源码和运行参数读回均为目标40°C、P=0.02、I=D=0、PID输出限幅0.15；自有LimitHeaterDuty还有限幅0.15，单次185秒许可不变。只看升温慢不能直接判定P偏小：T≤32.5°C时纯P请求已经达到15%，增加P不能提高该阶段最大输出；35/38/39°C时理论请求分别10%/4%/2%，不含许可门控影响。修改PID输出上限不会绕过自有层的15%上限，二者必须分别核对；提高功率前仍须核对板上加热回路和供电能力。

读取EmberProbe波形图#2的记录并导出 `build/code-heater-switch/temperature-tuning-history.csv`：7068行，约237.889秒，目标始终40°C，记录温度范围35.125..44.875°C（相对记录起点，最低在约27.9秒、最高在约55.7秒）。最后温度变化在约78.466秒，此后约159.423秒保持39.25°C。这段记录包含超调与保留值风险，不能仅据固定尾段声称已稳定。随后500ms间隔读取3次，uwTick均99358ms、IMU时间戳均99354070µs，PID last_out均约0.015。插件报告该ELF与已烧录记录匹配（SHA256 `3aba13c5b14a2667763babc1bbc77233bb227a1af22ee24d0e409d6261c92297`）；没有活动调试会话也不证明CPU正常运行，时间不推进的具体原因尚未定位。

本次未调参、写RAM/寄存器、烧录或重新启用加热。先恢复连续可信数据并记录实际PWM，再判断整定方向；重复出现超调时优先在功率上限不变下小步降低P、保持I=D=0作对照，不能凭“跟随慢”加大输出。消除稳态偏差应在动态稳定后再加入小积分；本实现i_limit限制的是误差积分状态，积分最大贡献为i*i_limit（k=1时），不是直接的占空比上限。BMI088官方数据手册Rev1.9第5.3.7节给出温度分辨率0.125°C、更新周期1.28秒；把50ms控制周期进一步缩短不会提高传感器温度更新速率。


### 2026-12-01：IMU自有源码迁移与正式命名

适用`Standard/MC02 main@1c0af026`未提交现场。用户反馈原目录下IMU功能已完成并检验，要求迁至`User/Device/BSP/BMI088`且文件名不含test；随后明确要求上限改为25%。

- 四个文件统一为bsp_bmi088.cpp、bsp_bmi088.h、bsp_bmi088_config.h、bsp_bmi088_contract.h；类名Bmi088Runtime，注册名bmi088_runtime。旧位置不保留副本/链接，不新增Accel/Gyro空层或重写官方驱动。
- 根CMake显式接入嵌套源码；app_main用户区、YAML硬件绑定、测试include和工具递归扫描同步更新。生成文件留在官方位置，执行libxr平台生成后重新xrobot gen，未手改生成头。
- 温控PID输出上限改为0.25，与现有0.25门控一致；温控代码开关true、目标40°C、185秒许可、采样/线程/Topic/坐标/Flash配置保持原值。
- Debug/Release配置与编译通过，主机契约与格式检查通过，SDK/Flash/DMA/授权AHRS补丁核对通过，compile_commands确认嵌套源码各编译一次。旧断言在迁移前即失败，现已按25%新要求同步，未把基线失败归因于目录迁移。
- LibXR/BMI088干净，MadgwickAHRS仍仅原授权补丁；本轮没有上板复验、烧录、复位、加热、操作Flash或提交/推送。用户此前验证与本轮软件检查分别记录。


### 2026-12-01：按步兵约定分类提交非FreeRTOS现场

用户明确授权本地提交当前修改，排除FreeRTOS相关内容，并要求采用全向轮步兵相同方式。已核对StandardRobotpp/AGENTS.md的`type(scope): 中文摘要`规则及2026-11-27后续更正：按功能分类，不按每个文件拆成一个提交；共用文件按内容分离。原有历史未重写，未推送。

- `1aaf78e` feat(bsp): 配置板载IMU与串口调试外设。
- `a95a6ee` feat(storage): 预留IMU标定Flash与DMA内存。
- `237cb9a` feat(imu): 接入BMI088温控与姿态数据链。
- `1ef71ac` fix(ahrs): 增加零梯度保护补丁与构建校验。
- 本条文档随第五个分类提交保存，记录接口、当前现场、验证和排除范围。

共45个不同路径纳入分类提交；43个FreeRTOS相关文件全部排除，10个共用文件只提交非FreeRTOS部分。排除项包括FreeRTOSConfig、freertos.c、CMSIS-RTOS2和内核源码、调度器启动、内核异常处理、PendSV优先级、HAL的TIM6时基、LibXR系统选择，以及自有组件中的内核堆/栈诊断。没有回退、覆盖或删除原工作树代码；提交前后88个现场文件除本次文档补注外逐字节一致。

验证：本轮完整工作树的Debug/Release构建、XRobot摘要检查、主机契约检查、138个SDK文件一致性及Flash/DMA布局检查通过。因用户要求保留RTOS集成未提交，未将各中间提交或最终HEAD作为独立可构建/可运行固件验收。SDK/CubeMX原有末尾空行及生成CMake空白、统一diff补丁上下文前缀空格原样保留，差异空白检查告警没有冒充零告警。未烧录、复位、操作实板或推送。分类/逐文件blob、排除项和工作树哈希证据位于被忽略的build/classified-commits-20261201/。
