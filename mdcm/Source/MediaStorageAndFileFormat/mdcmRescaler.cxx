/*********************************************************
 *
 * MDCM
 *
 * Modifications github.com/issakomi
 *
 *********************************************************/

/*=========================================================================

  Program: GDCM (Grassroots DICOM). A DICOM library

  Copyright (c) 2006-2011 Mathieu Malaterre
  All rights reserved.
  See Copyright.txt or http://gdcm.sourceforge.net/Copyright.html for details.

     This software is distributed WITHOUT ANY WARRANTY; without even
     the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
     PURPOSE.  See the above copyright notice for more information.

=========================================================================*/

#include "mdcmRescaler.h"
#include "mdcmTrace.h"
#include "mdcmTypes.h"
#include "mdcmItem.h"
#include "mdcmSequenceOfItems.h"
#include "mdcmDataElement.h"
#include "mdcmByteValue.h"
#include <limits>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <locale>
#include <sstream>

namespace
{

// Safe way to convert DS string to 'double'
bool get_DS_VM1_value(const mdcm::DataSet & ds, const mdcm::Tag t, double & result)
{
  const mdcm::DataElement & de = ds.GetDataElement(t);
  if (de.IsEmpty() || de.IsUndefinedLength())
  {
    return false;
  }
  const mdcm::ByteValue * bv = de.GetByteValue();
  if (!bv)
  {
    return false;
  }
  if (!bv->GetPointer())
  {
    return false;
  }
  std::string str;
  try
  {
    str = std::string(bv->GetPointer(), bv->GetLength());
    const auto is_padding = [](unsigned char c)
    {
      // '\0' shouldn't be in DS, but may be present in erroneous datasets
      return c == ' ' || c == '\0';
    };
    const auto first = std::find_if_not(str.begin(), str.end(), is_padding);
    const auto last = std::find_if_not(str.rbegin(), str.rend(), is_padding).base();
    if (first == str.end())
    {
      return false; // all padding
    }
    str = std::string(first, last);
  }
  catch (const std::exception &)
  {
    return false;
  }
#if 0 // This check most likely can be skipped.
  if (str.find('x') != std::string::npos || str.find('X') != std::string::npos)
  {
    // Hex is not allowed for DS
    return false;
  }
#endif
  std::istringstream input(str);
  input.imbue(std::locale::classic());
  double value{};
  input >> std::noskipws >> value;
  if (input.fail() || !input.eof() || !std::isfinite(value))
  {
    return false;
  }
  result = value;
  return true;
}

}

namespace mdcm
{

template <typename TOut, typename TIn>
void
RescaleFunction(TOut *       out,
                const TIn *  in,
                const double intercept,
                const double slope,
                const size_t s)
{
  if ((s % sizeof(TIn)) != 0)
  {
    mdcmAlwaysWarnMacro("RescaleFunction: s % sizeof(TIn) != 0");
  }
  const size_t size = s / sizeof(TIn);
  for (size_t i = 0; i < size; ++i)
  {
    out[i] = static_cast<TOut>(slope * in[i] + intercept);
  }
}

// MM: no such thing as partial specialization of function in c++,
// so instead use this trick
template <typename TOut, typename TIn>
struct FImpl;

template <typename TOut, typename TIn>
void
InverseRescaleFunction(TOut *       out,
                       const TIn *  in,
                       const double intercept,
                       const double slope,
                       const size_t s)
{
  FImpl<TOut, TIn>::InverseRescaleFunction(out, in, intercept, slope, s);
}

template <typename TOut, typename TIn>
struct FImpl
{
  static void
  InverseRescaleFunction(TOut *       out,
                         const TIn *  in,
                         const double intercept,
                         const double slope,
                         const size_t s)
  {
    if ((s % sizeof(TIn)) != 0)
    {
      mdcmAlwaysWarnMacro("InverseRescaleFunction: s % sizeof(TIn) != 0");
    }
    const size_t size = s / sizeof(TIn);
    for (size_t i = 0; i < size; ++i)
    {
      out[i] = static_cast<TOut>((static_cast<double>(in[i]) - intercept) / slope);
    }
  }
};

template <typename TOut>
struct FImpl<TOut, float>
{
  static void
  InverseRescaleFunction(TOut *        out,
                         const float * in,
                         const double  intercept,
                         const double  slope,
                         const size_t  s)
  {
    if ((s % sizeof(float)) != 0)
    {
      mdcmAlwaysWarnMacro("InverseRescaleFunction: s % sizeof(float) != 0");
    }
    const size_t size = s / sizeof(float);
    for (size_t i = 0; i < size; ++i)
    {
      out[i] = static_cast<TOut>(llround((static_cast<double>(in[i]) - intercept) / slope));
    }
  }
};

template <typename TOut>
struct FImpl<TOut, double>
{
  static void
  InverseRescaleFunction(TOut *         out,
                         const double * in,
                         const double   intercept,
                         const double   slope,
                         const size_t   s)
  {
    if ((s % sizeof(double)) != 0)
    {
      mdcmAlwaysWarnMacro("InverseRescaleFunction: s % sizeof(double) != 0");
    }
    const size_t size = s / sizeof(double);
    for (size_t i = 0; i < size; ++i)
    {
      out[i] = static_cast<TOut>(llround((static_cast<double>(in[i]) - intercept) / slope));
    }
  }
};

static PixelFormat::ScalarType
ComputeBestFit(const PixelFormat & pf, const double intercept, const double slope)
{
  if (!(pf.GetMin() < pf.GetMax()))
  {
    mdcmAlwaysWarnMacro("ComputeBestFit !(pf.GetMin() < pf.GetMax())")
  }
  if (pf == PixelFormat::SINGLEBIT)
  {
    return PixelFormat::SINGLEBIT;
  }
  if (pf == PixelFormat::FLOAT32 || pf == PixelFormat::FLOAT64)
  {
    return PixelFormat::FLOAT64;
  }
  if (fabs((static_cast<double>(static_cast<long long>(intercept))) - intercept) > std::numeric_limits<double>::epsilon())
  {
    return PixelFormat::FLOAT64;
  }
  if (fabs((static_cast<double>(static_cast<long long>(slope))) - slope) > std::numeric_limits<double>::epsilon())
  {
    return PixelFormat::FLOAT64;
  }
  PixelFormat::ScalarType st = PixelFormat::UNKNOWN;
  const double pfmin = slope >= 0.0 ? pf.GetMin() : pf.GetMax();
  const double pfmax = slope >= 0.0 ? pf.GetMax() : pf.GetMin();
  const double min_ = slope * pfmin + intercept;
  const double max_ = slope * pfmax + intercept;
  if (min_ >= 0)
  {
    if (max_ <= std::numeric_limits<uint8_t>::max())
    {
      st = PixelFormat::UINT8;
    }
    else if (max_ <= std::numeric_limits<uint16_t>::max())
    {
      st = PixelFormat::UINT16;
    }
    else if (max_ <= std::numeric_limits<uint32_t>::max())
    {
      st = PixelFormat::UINT32;
    }
    else if (max_ <= std::numeric_limits<uint64_t>::max())
    {
      st = PixelFormat::UINT64;
    }
    else
    {
      mdcmAlwaysWarnMacro("ComputeBestFit failed (1)");
      return st;
    }
  }
  else
  {
    if (max_ <= std::numeric_limits<int8_t>::max() && min_ >= std::numeric_limits<int8_t>::min())
    {
      st = PixelFormat::INT8;
    }
    else if (max_ <= std::numeric_limits<int16_t>::max() && min_ >= std::numeric_limits<int16_t>::min())
    {
      st = PixelFormat::INT16;
    }
    else if (max_ <= std::numeric_limits<int32_t>::max() && min_ >= std::numeric_limits<int32_t>::min())
    {
      st = PixelFormat::INT32;
    }
    else if (max_ <= std::numeric_limits<int64_t>::max() && min_ >= std::numeric_limits<int64_t>::min())
    {
      st = PixelFormat::INT64;
    }
    else
    {
      mdcmAlwaysWarnMacro("ComputeBestFit failed (2)");
      return st;
    }
  }
  return st;
}

PixelFormat::ScalarType
Rescaler::ComputeInterceptSlopePixelType()
{
  if (PF.GetSamplesPerPixel() != 1)
  {
    mdcmAlwaysWarnMacro("Samples per pixel != 1");
    assert(0);
    return PF;
  }
  PixelFormat::ScalarType output = ComputeBestFit(PF, Intercept, Slope);
  return output;
}

template <typename TIn>
void
Rescaler::RescaleFunctionIntoBestFit(char * out, const TIn * in, size_t n)
{
  const PixelFormat::ScalarType f =
    (UseTargetPixelType) ? TargetScalarType : ComputeInterceptSlopePixelType();
  void * p = static_cast<void*>(out);
  switch (f)
  {
    case PixelFormat::UINT8:
      RescaleFunction<uint8_t, TIn>(static_cast<uint8_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT8:
      RescaleFunction<int8_t, TIn>(static_cast<int8_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::UINT16:
      RescaleFunction<uint16_t, TIn>(static_cast<uint16_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT16:
      RescaleFunction<int16_t, TIn>(static_cast<int16_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::UINT32:
      RescaleFunction<uint32_t, TIn>(static_cast<uint32_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT32:
      RescaleFunction<int32_t, TIn>(static_cast<int32_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::UINT64:
      RescaleFunction<uint64_t, TIn>(static_cast<uint64_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT64:
      RescaleFunction<int64_t, TIn>(static_cast<int64_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::FLOAT32:
      RescaleFunction<float, TIn>(static_cast<float *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::FLOAT64:
      RescaleFunction<double, TIn>(static_cast<double *>(p), in, Intercept, Slope, n);
      break;
    default:
      mdcmAlwaysWarnMacro("RescaleFunctionIntoBestFit: unknown pixel format " << f);
      break;
  }
}

template <typename TIn>
void
Rescaler::InverseRescaleFunctionIntoBestFit(char * out, const TIn * in, size_t n)
{
  const PixelFormat f = ComputePixelTypeFromMinMax();
  void * p = static_cast<void*>(out);
  switch (f)
  {
    case PixelFormat::UINT8:
      InverseRescaleFunction<uint8_t, TIn>(static_cast<uint8_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT8:
      InverseRescaleFunction<int8_t, TIn>(static_cast<int8_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::UINT16:
      InverseRescaleFunction<uint16_t, TIn>(static_cast<uint16_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT16:
      InverseRescaleFunction<int16_t, TIn>(static_cast<int16_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::UINT32:
      InverseRescaleFunction<uint32_t, TIn>(static_cast<uint32_t *>(p), in, Intercept, Slope, n);
      break;
    case PixelFormat::INT32:
      InverseRescaleFunction<int32_t, TIn>(static_cast<int32_t *>(p), in, Intercept, Slope, n);
      break;
    default:
      mdcmAlwaysWarnMacro("InverseRescaleFunctionIntoBestFit: unknown pixel format " << f);
      break;
  }
}

bool
Rescaler::InverseRescale(char * out, const char * in, size_t n)
{
  const void * p = static_cast<const void*>(in);
  switch (PF)
  {
    case PixelFormat::UINT8:
      InverseRescaleFunctionIntoBestFit<uint8_t>(out, static_cast<const uint8_t *>(p), n);
      break;
    case PixelFormat::INT8:
      InverseRescaleFunctionIntoBestFit<int8_t>(out, static_cast<const int8_t *>(p), n);
      break;
    case PixelFormat::UINT16:
      InverseRescaleFunctionIntoBestFit<uint16_t>(out, static_cast<const uint16_t *>(p), n);
      break;
    case PixelFormat::INT16:
      InverseRescaleFunctionIntoBestFit<int16_t>(out, static_cast<const int16_t *>(p), n);
      break;
    case PixelFormat::UINT32:
      InverseRescaleFunctionIntoBestFit<uint32_t>(out, static_cast<const uint32_t *>(p), n);
      break;
    case PixelFormat::INT32:
      InverseRescaleFunctionIntoBestFit<int32_t>(out, static_cast<const int32_t *>(p), n);
      break;
    case PixelFormat::FLOAT32:
      InverseRescaleFunctionIntoBestFit<float>(out, static_cast<const float *>(p), n);
      break;
    case PixelFormat::FLOAT64:
      InverseRescaleFunctionIntoBestFit<double>(out, static_cast<const double *>(p), n);
      break;
    default:
      mdcmAlwaysWarnMacro("InverseRescale: unknown pixel format");
      return false;
  }
  return true;
}

bool
Rescaler::Rescale(char * out, const char * in, size_t n)
{
  const void * p = static_cast<const void*>(in);
  switch (PF)
  {
    case PixelFormat::SINGLEBIT:
      mdcmAlwaysWarnMacro("Rescale: PixelFormat::SINGLEBIT");
      memcpy(out, in, n);
      break;
    case PixelFormat::UINT8:
      RescaleFunctionIntoBestFit<uint8_t>(out, static_cast<const uint8_t *>(p), n);
      break;
    case PixelFormat::INT8:
      RescaleFunctionIntoBestFit<int8_t>(out, static_cast<const int8_t *>(p), n);
      break;
    case PixelFormat::UINT12:
    case PixelFormat::UINT16:
      RescaleFunctionIntoBestFit<uint16_t>(out, static_cast<const uint16_t *>(p), n);
      break;
    case PixelFormat::INT12:
    case PixelFormat::INT16:
      RescaleFunctionIntoBestFit<int16_t>(out, static_cast<const int16_t *>(p), n);
      break;
    case PixelFormat::UINT32:
      RescaleFunctionIntoBestFit<uint32_t>(out, static_cast<const uint32_t *>(p), n);
      break;
    case PixelFormat::INT32:
      RescaleFunctionIntoBestFit<int32_t>(out, static_cast<const int32_t *>(p), n);
      break;
    case PixelFormat::UINT64:
      RescaleFunctionIntoBestFit<uint64_t>(out, static_cast<const uint64_t *>(p), n);
      break;
    case PixelFormat::INT64:
      RescaleFunctionIntoBestFit<int64_t>(out, static_cast<const int64_t *>(p), n);
      break;
    case PixelFormat::FLOAT32:
      RescaleFunctionIntoBestFit<float>(out, static_cast<const float *>(p), n);
      break;
    case PixelFormat::FLOAT64:
      RescaleFunctionIntoBestFit<double>(out, static_cast<const double *>(p), n);
      break;
    default:
      mdcmAlwaysWarnMacro("Unhandled: " << PF);
      return false;
  }
  return true;
}

static PixelFormat
ComputeInverseBestFitFromMinMax(const double intercept,
                                const double slope,
                                const double _min,
                                const double _max)
{
  PixelFormat st = PixelFormat::UNKNOWN;
  assert(_min <= _max);
  const int64_t min_ = static_cast<int64_t>((slope < 0.0) ? (_max - intercept) / slope : (_min - intercept) / slope);
  const int64_t max_ = static_cast<int64_t>((slope < 0.0) ? (_min - intercept) / slope : (_max - intercept) / slope);
  int           log2max = 0;
  if (min_ >= 0)
  {
    if (max_ <= std::numeric_limits<uint8_t>::max())
    {
      st = PixelFormat::UINT8;
    }
    else if (max_ <= std::numeric_limits<uint16_t>::max())
    {
      st = PixelFormat::UINT16;
    }
    else if (max_ <= std::numeric_limits<uint32_t>::max())
    {
      mdcmAlwaysWarnMacro("ComputeInverseBestFitFromMinMax: UINT32");
      st = PixelFormat::UINT32;
    }
    else
    {
      mdcmAlwaysWarnMacro("ComputeInverseBestFitFromMinMax failed (1)");
      return PixelFormat::UNKNOWN;
    }
    int64_t max2 = max_;
    while (max2 >>= 1)
    {
      ++log2max;
    }
    // need + 1 in case max == 4095 => 12bits stored required
    st.SetBitsStored(static_cast<unsigned short>(log2max + 1));
  }
  else
  {
    if (max_ <= std::numeric_limits<int8_t>::max() && min_ >= std::numeric_limits<int8_t>::min())
    {
      st = PixelFormat::INT8;
    }
    else if (max_ <= std::numeric_limits<int16_t>::max() && min_ >= std::numeric_limits<int16_t>::min())
    {
      st = PixelFormat::INT16;
    }
    else if (max_ <= std::numeric_limits<int32_t>::max() && min_ >= std::numeric_limits<int32_t>::min())
    {
      mdcmAlwaysWarnMacro("ComputeInverseBestFitFromMinMax: INT32");
      st = PixelFormat::INT32;
    }
    else
    {
      mdcmAlwaysWarnMacro("ComputeInverseBestFitFromMinMax failed (2)");
      return PixelFormat::UNKNOWN;
    }
    int64_t max2 = max_ - min_;
    while (max2 >>= 1)
    {
      ++log2max;
    }
    const int64_t bs = log2max + 1;
    st.SetBitsStored(static_cast<unsigned short>(bs));
  }
  return st;
}

PixelFormat
Rescaler::ComputePixelTypeFromMinMax()
{
  return ComputeInverseBestFitFromMinMax(Intercept, Slope, ScalarRangeMin, ScalarRangeMax);
}

void
Rescaler::SetTargetPixelType(const PixelFormat & targetpf)
{
  TargetScalarType = targetpf.GetScalarType();
}

void
Rescaler::SetUseTargetPixelType(bool b)
{
  UseTargetPixelType = b;
}

void
Rescaler::SetMinMaxForPixelType(double _min, double _max)
{
  if (_min < _max)
  {
    ScalarRangeMin = _min;
    ScalarRangeMax = _max;
  }
  else
  {
    mdcmWarningMacro("min >= max, correcting");
    ScalarRangeMin = _max;
    ScalarRangeMax = _min;
  }
}

void
Rescaler::SetIntercept(double i)
{
  Intercept = i;
}

double
Rescaler::GetIntercept() const
{
  return Intercept;
}

void
Rescaler::SetSlope(double s)
{
  Slope = s;
}

double
Rescaler::GetSlope() const
{
  return Slope;
}

void
Rescaler::SetPixelFormat(const PixelFormat & pf)
{
  PF = pf;
}

std::vector<Rescaler>
RescalerEnhancedUtils::GetPerFrameRescalers(const DataSet & ds, const PixelFormat & pf)
{
  const DataElement & de = ds.GetDataElement(Tag(0x5200, 0x9230));
  const SmartPointer<SequenceOfItems> sq = de.GetValueAsSQ();
  if (!sq)
  {
    return {};
  }
  const size_t num_items = sq->GetNumberOfItems();
  if (num_items == 0)
  {
    return {};
  }
  std::vector<Rescaler> rescalers;
  for (size_t i = 0; i < num_items; ++i)
  {
    const Item &                         item = sq->GetItem(i + 1);
    const DataSet &                      nds = item.GetNestedDataSet();
    const DataElement &                  pixel_transf_de = nds.GetDataElement(Tag(0x0028, 0x9145));
    const SmartPointer<SequenceOfItems>  pixel_transf_sq = pixel_transf_de.GetValueAsSQ();
    if (!pixel_transf_sq || pixel_transf_sq->GetNumberOfItems() != 1)
    {
      return {};
    }
    const Item &    pixel_transf_item = pixel_transf_sq->GetItem(1);
    const DataSet & pixel_transf_ds = pixel_transf_item.GetNestedDataSet();
    double          intercept{};
    double          slope{};
    if (!get_DS_VM1_value(pixel_transf_ds, Tag(0x0028, 0x1052), intercept))
    {
      return {};
    }
    if (!get_DS_VM1_value(pixel_transf_ds, Tag(0x0028, 0x1053), slope))
    {
      return {};
    }
    if (slope == 0.0)
    {
      mdcmAlwaysWarnMacro("RescalerEnhancedUtils::GetPerFrameRescalers: slope is 0");
    }
    Rescaler r;
    r.SetIntercept(intercept);
    r.SetSlope(slope);
    r.SetPixelFormat(pf);
    rescalers.push_back(r);
  }
  return rescalers;
}

/* TODO
std::vector<Rescaler>
RescalerEnhancedUtils::GetPerFrameRescalersRWV(const DataSet & ds,
                                               const PixelFormat & pf,
                                               const std::string pref_unit,
                                               std::string & used_unit)
{
  return {};
}
*/

PixelFormat::ScalarType
RescalerEnhancedUtils::ComputePixelType(std::vector<mdcm::Rescaler> & r)
{
  if (r.empty())
  {
    mdcmAlwaysWarnMacro("RescalerEnhancedUtils::ComputePixelType: empty vector");
    return PixelFormat::FLOAT64;
  }
  const PixelFormat::ScalarType first = r.front().ComputeInterceptSlopePixelType();
  const bool single_pixel_format =
    std::all_of(
      r.begin(),
      r.end(),
      [first](Rescaler & rescaler)
      {
        return rescaler.ComputeInterceptSlopePixelType() == first;
      });
  return single_pixel_format ? first : PixelFormat::FLOAT64;
}

} // end namespace mdcm
