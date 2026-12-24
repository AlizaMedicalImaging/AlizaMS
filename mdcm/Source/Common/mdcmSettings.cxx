#include "mdcmSettings.h"
#include <atomic>

namespace
{

std::atomic<bool> ForceRescaleInterceptSlope{false};
std::atomic<bool> PMSRescaleInterceptSlope{true};
std::atomic<bool> ForcePixelSpacing{true};
std::atomic<bool> CleanUnusedBits{false};
std::atomic<bool> WorkaroundCornellBug{false};
std::atomic<bool> WorkaroundPredictorBug{false};
std::atomic<bool> JpegPreserveYBRfull{true};
std::atomic<bool> FixJpegBits{false};
std::atomic<bool> CheckLength{true};
std::atomic<bool> CheckDepth{true};

}

namespace mdcm
{

void Settings::SetForceRescaleInterceptSlope(bool b) noexcept
{
  ForceRescaleInterceptSlope.store(b, std::memory_order_relaxed);
}

bool Settings::GetForceRescaleInterceptSlope() noexcept
{
  return ForceRescaleInterceptSlope.load(std::memory_order_relaxed);
}

void Settings::SetPMSRescaleInterceptSlope(bool b) noexcept
{
  PMSRescaleInterceptSlope.store(b, std::memory_order_relaxed);
}

bool Settings::GetPMSRescaleInterceptSlope() noexcept
{
  return PMSRescaleInterceptSlope.load(std::memory_order_relaxed);
}

void Settings::SetForcePixelSpacing(bool b) noexcept
{
  ForcePixelSpacing.store(b, std::memory_order_relaxed);
}

bool Settings::GetForcePixelSpacing() noexcept
{
  return ForcePixelSpacing.load(std::memory_order_relaxed);
}

void Settings::SetCleanUnusedBits(bool b) noexcept
{
  CleanUnusedBits.store(b, std::memory_order_relaxed);
}

bool Settings::GetCleanUnusedBits() noexcept
{
  return CleanUnusedBits.load(std::memory_order_relaxed);
}

void Settings::SetWorkaroundCornellBug(bool b) noexcept
{
  WorkaroundCornellBug.store(b, std::memory_order_relaxed);
}

bool Settings::GetWorkaroundCornellBug() noexcept
{
  return WorkaroundCornellBug.load(std::memory_order_relaxed);
}

void Settings::SetWorkaroundPredictorBug(bool b) noexcept
{
  WorkaroundPredictorBug.store(b, std::memory_order_relaxed);
}

bool Settings::GetWorkaroundPredictorBug() noexcept
{
  return WorkaroundPredictorBug.load(std::memory_order_relaxed);
}

void Settings::SetJpegPreserveYBRfull(bool b) noexcept
{
  JpegPreserveYBRfull.store(b, std::memory_order_relaxed);
}

bool Settings::GetJpegPreserveYBRfull() noexcept
{
  return JpegPreserveYBRfull.load(std::memory_order_relaxed);
}

void Settings::SetFixJpegBits(bool b) noexcept
{
  FixJpegBits.store(b, std::memory_order_relaxed);
}

bool Settings::GetFixJpegBits() noexcept
{
  return FixJpegBits.load(std::memory_order_relaxed);
}

void Settings::SetCheckLength(bool b) noexcept
{
  CheckLength.store(b, std::memory_order_relaxed);
}

bool Settings::GetCheckLength() noexcept
{
  return CheckLength.load(std::memory_order_relaxed);
}

void Settings::SetCheckDepth(bool b) noexcept
{
  CheckDepth.store(b, std::memory_order_relaxed);
}

bool Settings::GetCheckDepth() noexcept
{
  return CheckDepth.load(std::memory_order_relaxed);
}

}
