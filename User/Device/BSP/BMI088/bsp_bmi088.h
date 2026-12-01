#ifndef FRAME_CDC_USER_DEVICE_BSP_BMI088_BSP_BMI088_H_
#define FRAME_CDC_USER_DEVICE_BSP_BMI088_BSP_BMI088_H_

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Device/BSP/BMI088/bsp_bmi088_contract.h"
#include "mutex.hpp"
#include "pwm.hpp"
#include "ramfs.hpp"
#include "thread.hpp"

namespace frame_cdc {
// 借用真实 PWM 与 RamFS；在 app_main 生命周期内提供限时加热和观测输出。
// 跨任务 PWM/命令通过 mutex 串行化，禁止从 ISR 调用。
class Bmi088Runtime final : public LibXR::PWM {
 public:
  // 输入硬件、命令目录和代码开关；复制配置，启动观察/门控线程。
  Bmi088Runtime(LibXR::PWM& hardware, LibXR::RamFS& ramfs, bool heater_enabled);
  // 命令节点和线程借用本对象地址，不允许复制或移动。
  Bmi088Runtime(const Bmi088Runtime&) = delete;
  Bmi088Runtime& operator=(const Bmi088Runtime&) = delete;
  // 输入请求占空比；门控及官方 PID 请求均限制到 25%，返回 HAL 状态。
  LibXR::ErrorCode SetDutyCycle(float value) override;
  // 输入官方 PWM 频率；向真实硬件透传并返回状态。
  LibXR::ErrorCode SetConfig(Configuration config) override;
  // 以零占空比启用硬件；不会授予加热许可。
  LibXR::ErrorCode Enable() override;
  // 撤销许可并停止真实硬件，返回 HAL 状态。
  LibXR::ErrorCode Disable() override;

 private:
  // 输入终端参数；改变许可或打印使用说明，返回命令结果。
  static int Command(Bmi088Runtime* self, int argc, char** argv);
  // 每 10 ms 强制检查许可；到期将真实 PWM 归零。
  static void Guard(Bmi088Runtime* self);
  // 订阅官方消息，每 200 ms 输出时间、SI 数据和有效状态。
  static void Observe(Bmi088Runtime* self);
  LibXR::PWM& hardware_;
  LibXR::RamFS::File command_file_;  // RamFS 借用节点，随本对象常驻。
  LibXR::Mutex mutex_;
  HeaterStartupGate heater_startup_;
  bool armed_ = false;
  bool data_fresh_ = false;
  uint32_t data_checked_at_ = 0;  // HAL milliseconds, observer heartbeat
  float requested_duty_ = 0;
  float applied_duty_ = 0;
  uint32_t armed_at_ = 0;  // HAL milliseconds, modulo 2^32
  LibXR::Thread guard_thread_;
  LibXR::Thread observer_thread_;
};
}  // namespace frame_cdc
#endif
