#ifndef FRAME_CDC_USER_DEVICE_BSP_BMI088_BSP_BMI088_CONTRACT_H_
#define FRAME_CDC_USER_DEVICE_BSP_BMI088_BSP_BMI088_CONTRACT_H_
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace frame_cdc {
struct DisplayAttitude {
  bool valid = false;
  double yaw = 0;    // rad, world Z
  double pitch = 0;  // rad, intermediate Y
  double roll = 0;   // rad, body X
};
// 输入 Hamilton wxyz；验证范数并归一化，输出 ZYX 显示角及数值有效性。
inline DisplayAttitude ToDisplayAttitude(double w, double x, double y, double z) {
  const double norm = w * w + x * x + y * y + z * z;
  if (!std::isfinite(norm) || std::abs(norm - 1.0) >= 0.01) {
    return {};
  }
  const double scale = 1.0 / std::sqrt(norm);
  w *= scale;
  x *= scale;
  y *= scale;
  z *= scale;
  const double yaw = std::atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z));
  const double pitch = std::asin(std::clamp(2.0 * (w * y - z * x), -1.0, 1.0));
  const double roll = std::atan2(2.0 * (w * x + y * z), 1.0 - 2.0 * (x * x + y * y));
  return {true, yaw, pitch, roll};
}
// 复制代码使能配置，维护首次新鲜采样的一次性启动请求。
// 所有调用由持有者串行化；取消后不自动重试，不拥有任何硬件。
class HeaterStartupGate {
 public:
  // 输入编译期开关值；构造等待首个新鲜采样的门控。
  explicit HeaterStartupGate(bool enabled) : enabled_(enabled) {}
  // 输入数据新鲜状态；仅在首次满足条件时返回启动请求并消费许可。
  bool TakeRequest(bool fresh) {
    if (!enabled_ || !pending_ || !fresh) {
      return false;
    }
    pending_ = false;
    return true;
  }
  // 取消尚未消费的启动请求，禁止之后自动启用。
  void Cancel() { pending_ = false; }
  // 返回复制的使能配置，不暴露可修改引用。
  bool enabled() const { return enabled_; }

 private:
  const bool enabled_;
  bool pending_ = true;
};

// 输入毫秒时钟及许可时间（模 2^32），输出 185 秒许可是否仍有效。
inline bool HeaterLeaseValid(bool armed, uint32_t now, uint32_t armed_at) {
  return armed && static_cast<uint32_t>(now - armed_at) < 185000;
}
// 输入硬件请求、许可及数据新鲜状态；输出门控占空比（0..0.25）。
inline float LimitHeaterDuty(float requested, bool permitted, bool fresh) {
  return permitted && fresh && std::isfinite(requested) ? std::clamp(requested, 0.0f, 0.25f) : 0.0f;
}
}  // namespace frame_cdc
#endif
