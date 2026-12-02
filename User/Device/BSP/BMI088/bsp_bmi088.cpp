#include "Device/BSP/BMI088/bsp_bmi088.h"

#include <cstring>

#include "Device/BSP/BMI088/bsp_bmi088_contract.h"
#include "FreeRTOS.h"
#include "libxr.hpp"
#include "message.hpp"
#include "task.h"
#include "timebase.hpp"
#include "transform.hpp"

namespace frame_cdc {
// 构造门控与观察线程；输入真实硬件和命令目录。
Bmi088Runtime::Bmi088Runtime(LibXR::PWM& hardware, LibXR::RamFS& ramfs, bool heater_enabled) : hardware_(hardware), command_file_(LibXR::RamFS::CreateFile("imu", Command, this)), heater_gate_(heater_enabled) {
  ramfs.Add(command_file_);
  guard_thread_.Create(this, Guard, "heater_guard", 2048, LibXR::Thread::Priority::HIGH);
  observer_thread_.Create(this, Observe, "imu_output", 4096, LibXR::Thread::Priority::LOW);
}

// 串行处理官方占空比请求；输出实际硬件写入状态。
LibXR::ErrorCode Bmi088Runtime::SetDutyCycle(float value) {
  mutex_.Lock();
  const auto now = static_cast<uint32_t>(LibXR::Timebase::GetMilliseconds());
  requested_duty_ = value;
  applied_duty_ = heater_gate_.Apply(now, value);
  const auto result = hardware_.SetDutyCycle(applied_duty_);
  if (result != LibXR::ErrorCode::OK) {
    heater_gate_.Trip();
    applied_duty_ = 0;
    hardware_.SetDutyCycle(0);
  }
  const bool permitted = heater_gate_.armed();
  mutex_.Unlock();
  return result == LibXR::ErrorCode::OK && !permitted ? LibXR::ErrorCode::STATE_ERR : result;
}

// 透传官方 PWM 配置到真实硬件并返回结果。
LibXR::ErrorCode Bmi088Runtime::SetConfig(Configuration config) {
  mutex_.Lock();
  const auto result = hardware_.SetConfig(config);
  mutex_.Unlock();
  return result;
}

// 先归零再启动真实 PWM，返回硬件状态。
LibXR::ErrorCode Bmi088Runtime::Enable() {
  mutex_.Lock();
  auto result = hardware_.SetDutyCycle(0);
  if (result == LibXR::ErrorCode::OK) {
    result = hardware_.Enable();
  }
  mutex_.Unlock();
  return result;
}

// 撤销许可并停止真实 PWM，返回硬件状态。
LibXR::ErrorCode Bmi088Runtime::Disable() {
  mutex_.Lock();
  heater_gate_.Off();
  applied_duty_ = 0;
  const auto result = hardware_.Disable();
  mutex_.Unlock();
  return result;
}

// 处理终端许可命令；锁内更新状态，锁外打印，避免串口阻塞门控线程。
int Bmi088Runtime::Command(Bmi088Runtime* self, int argc, char** argv) {
  self->mutex_.Lock();
  if (argc == 2 && std::strcmp(argv[1], "heater_on") == 0) {
    const auto now = static_cast<uint32_t>(LibXR::Timebase::GetMilliseconds());
    if (!self->heater_gate_.Arm(now)) {
      self->mutex_.Unlock();
      LibXR::STDIO::Printf<"heater_on rejected: check fresh data, temperature <=42C and code enable\r\n">();
      return -1;
    }
  } else if (argc == 2 && std::strcmp(argv[1], "heater_off") == 0) {
    self->heater_gate_.Off();
    self->applied_duty_ = 0;
    const auto result = self->hardware_.SetDutyCycle(0);
    self->mutex_.Unlock();
    return result == LibXR::ErrorCode::OK ? 0 : -1;
  }
  const bool code_enabled = self->heater_gate_.enabled();
  const bool armed = self->heater_gate_.armed();
  const bool fault = self->heater_gate_.fault();
  const float temperature = self->heater_gate_.temperature();
  const bool fresh = self->heater_gate_.fresh();
  const float requested = self->requested_duty_;
  const float applied = self->applied_duty_;
  self->mutex_.Unlock();
  LibXR::STDIO::Printf<"imu heater_on (continuous, max 25%%) | imu heater_off | imu status\r\n">();
  LibXR::STDIO::Printf<"code_enabled=%d heater_permission=%d request=%.3f applied=%.3f fresh=%d fault=%d temperature=%.3f cutoff=45C\r\n">(static_cast<int>(code_enabled), static_cast<int>(armed), requested, applied, static_cast<int>(fresh), static_cast<int>(fault), temperature);
  LibXR::STDIO::Printf<"rtos_free_heap=%u terminal_stack_free_words=%u\r\n">(static_cast<unsigned int>(xPortGetFreeHeapSize()), static_cast<unsigned int>(uxTaskGetStackHighWaterMark(nullptr)));
  return 0;
}

// 独立检查许可及数据状态；异常时撤销许可并归零。
void Bmi088Runtime::Guard(Bmi088Runtime* self) {
  while (true) {
    self->mutex_.Lock();
    const auto now = static_cast<uint32_t>(LibXR::Timebase::GetMilliseconds());
    if (!self->heater_gate_.Check(now)) {
      self->applied_duty_ = 0;
      REQUIRE(self->hardware_.SetDutyCycle(0) == LibXR::ErrorCode::OK);
    }
    self->mutex_.Unlock();
    LibXR::Thread::Sleep(10);
  }
}

// 消费官方缓冲副本并输出 SI 数据；不把未收到的数据标为有效。
void Bmi088Runtime::Observe(Bmi088Runtime* self) {
  LibXR::Topic::ASyncSubscriber<Eigen::Matrix<float, 3, 1>> accl("imu_accl");
  LibXR::Topic::ASyncSubscriber<Eigen::Matrix<float, 3, 1>> gyro("imu_gyro");
  LibXR::Topic::ASyncSubscriber<float> temperature_sub("imu_temperature");
  LibXR::Topic::ASyncSubscriber<LibXR::Quaternion<float>> quat("ahrs_quaternion");
  Eigen::Matrix<double, 3, 1> a = Eigen::Matrix<double, 3, 1>::Zero();
  Eigen::Matrix<double, 3, 1> g = Eigen::Matrix<double, 3, 1>::Zero();
  LibXR::Quaternion<float> q;
  LibXR::MicrosecondTimestamp ta = 0, tg = 0, tq = 0;
  bool seen_a = false, seen_g = false, seen_q = false, seen_temperature = false;
  float temperature = 0;
  LibXR::MicrosecondTimestamp temperature_time = 0;
  uint32_t last_print = 0;
  uint64_t interval = 0;  // us, most recent AHRS sample interval
  accl.StartWaiting();
  gyro.StartWaiting();
  quat.StartWaiting();
  temperature_sub.StartWaiting();
  while (true) {
    if (accl.Available()) {
      a = (accl.GetData().template cast<double>() * 9.80665).eval();
      ta = accl.GetTimestamp();
      seen_a = true;
      accl.StartWaiting();
    }
    if (gyro.Available()) {
      g = gyro.GetData().template cast<double>();
      tg = gyro.GetTimestamp();
      seen_g = true;
      gyro.StartWaiting();
    }
    if (quat.Available()) {
      q = quat.GetData();
      const auto next = quat.GetTimestamp();
      interval = seen_q ? (next - tq).ToMicrosecond() : 0;
      tq = next;
      seen_q = true;
      quat.StartWaiting();
    }
    if (temperature_sub.Available()) {
      temperature = temperature_sub.GetData();
      temperature_time = temperature_sub.GetTimestamp();
      seen_temperature = true;
      temperature_sub.StartWaiting();
    }
    const auto now = LibXR::Timebase::GetMicroseconds();
    const auto age_a = (now - ta).ToMicrosecond();
    const auto age_g = (now - tg).ToMicrosecond();
    const auto age_q = (now - tq).ToMicrosecond();
    const bool raw_fresh = seen_a && seen_g && age_a < 50000 && age_g < 50000 && a.allFinite() && g.allFinite();
    self->mutex_.Lock();
    const bool temperature_fresh = seen_temperature && (now - temperature_time).ToMicrosecond() < 50000;
    self->heater_gate_.Observe(static_cast<uint32_t>(LibXR::Timebase::GetMilliseconds()),
                               raw_fresh && temperature_fresh, seen_temperature, temperature);
    self->mutex_.Unlock();
    const auto attitude = ToDisplayAttitude(q.w(), q.x(), q.y(), q.z());
    const bool valid = raw_fresh && seen_q && age_q < 50000 && attitude.valid && interval > 0 && interval < 50000;
    const auto milliseconds = static_cast<uint32_t>(LibXR::Timebase::GetMilliseconds());
    if (milliseconds - last_print >= 200) {
      last_print = milliseconds;
      LibXR::STDIO::Printf<"t_low_us=%u age_a=%u age_g=%u age_q=%u dt_us=%u raw_fresh=%d valid=%d a=%.3f,%.3f,%.3f g=%.4f,%.4f,%.4f q_wxyz=%.5f,%.5f,%.5f,%.5f yaw=%.4f pitch=%.4f roll=%.4f\r\n">(static_cast<uint32_t>(static_cast<uint64_t>(tq)), static_cast<uint32_t>(std::min<uint64_t>(age_a, UINT32_MAX)), static_cast<uint32_t>(std::min<uint64_t>(age_g, UINT32_MAX)), static_cast<uint32_t>(std::min<uint64_t>(age_q, UINT32_MAX)), static_cast<uint32_t>(interval), static_cast<int>(raw_fresh), static_cast<int>(valid), a.x(), a.y(), a.z(), g.x(), g.y(), g.z(), q.w(), q.x(), q.y(), q.z(), attitude.yaw, attitude.pitch, attitude.roll);
    }
    LibXR::Thread::Sleep(1);
  }
}
}  // namespace frame_cdc
