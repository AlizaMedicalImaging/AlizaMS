#ifndef MDCMSETTINGS_H
#define MDCMSETTINGS_H

#include "mdcmTypes.h"

namespace mdcm
{

class MDCM_EXPORT Settings
{
public:
  Settings() = delete;
  static void SetForceRescaleInterceptSlope(bool) noexcept;
  static bool GetForceRescaleInterceptSlope() noexcept;
  static void SetPMSRescaleInterceptSlope(bool) noexcept;
  static bool GetPMSRescaleInterceptSlope() noexcept;
  static void SetForcePixelSpacing(bool) noexcept;
  static bool GetForcePixelSpacing() noexcept;
  static void SetCleanUnusedBits(bool) noexcept;
  static bool GetCleanUnusedBits() noexcept;
  static void SetWorkaroundCornellBug(bool) noexcept;
  static bool GetWorkaroundCornellBug() noexcept;
  static void SetWorkaroundPredictorBug(bool) noexcept;
  static bool GetWorkaroundPredictorBug() noexcept;
  static void SetJpegPreserveYBRfull(bool) noexcept;
  static bool GetJpegPreserveYBRfull() noexcept;
  static void SetFixJpegBits(bool) noexcept;
  static bool GetFixJpegBits() noexcept;
  static void SetCheckLength(bool) noexcept;
  static bool GetCheckLength() noexcept;
  static void SetCheckDepth(bool) noexcept;
  static bool GetCheckDepth() noexcept;
};

}

#endif
