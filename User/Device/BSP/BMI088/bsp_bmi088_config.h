#ifndef FRAME_CDC_USER_DEVICE_BSP_BMI088_BSP_BMI088_CONFIG_H_
#define FRAME_CDC_USER_DEVICE_BSP_BMI088_BSP_BMI088_CONFIG_H_

namespace frame_cdc {
// true：首个有效采样后持续恒温，异常锁定停热；false：禁止加热。
// 修改后须重新编译、下载；40°C目标和25% PID输出上限不受此开关改变。
inline constexpr bool imu_heater_enabled = true;
}  // namespace frame_cdc

#endif
