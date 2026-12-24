// This class must be completely re-written!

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
#ifndef MDCMIMAGEHELPER_H
#define MDCMIMAGEHELPER_H

#include "mdcmTypes.h"
#include "mdcmTag.h"
#include <vector>
#include "mdcmPixelFormat.h"
#include "mdcmPhotometricInterpretation.h"
#include "mdcmSmartPointer.h"
#include "mdcmLookupTable.h"

// TODO completely replace and remove the mess

namespace mdcm
{

class MediaStorage;
class DataSet;
class File;
class Image;
class Pixmap;
class ByteValue;

struct RealWorldValueMappingContent
{
  double      RealWorldValueIntercept;
  double      RealWorldValueSlope;
  std::string CodeValue;
  std::string CodeMeaning;
};

class MDCM_EXPORT ImageHelper
{
public:
  static std::vector<unsigned int>
  GetDimensionsValue(const File &);
  static void
  SetDimensionsValue(File &, const Pixmap &);
  static PixelFormat
  GetPixelFormatValue(const File &);
  static std::vector<double>
  GetRescaleInterceptSlopeValue(const File &);
  static void
  SetRescaleInterceptSlopeValue(File &, const Image &);
  static void
  SetVOILUT(File &, const Image &);
  static bool
  GetRealWorldValueMappingContent(const File &, RealWorldValueMappingContent &);
  static std::vector<double>
  GetOriginValue(const File &);
  static void
  SetOriginValue(DataSet &, const Image &);
  static std::vector<double>
  GetDirectionCosinesValue(const File &);
  static void
  SetDirectionCosinesValue(DataSet &, const std::vector<double> &);
  static std::vector<double>
  GetSpacingValue(const File &);
  static void
  SetSpacingValue(DataSet &, const std::vector<double> &);
  static bool
  GetDirectionCosinesFromDataSet(const DataSet &, std::vector<double> &);
  static PhotometricInterpretation
  GetPhotometricInterpretationValue(const File &);
  static unsigned int
  GetPlanarConfigurationValue(const File &);
  LookupTable
  GetLUT(const File &);
  static const ByteValue *
  GetPointerFromElement(const Tag &, const File &);
  static MediaStorage
  ComputeMediaStorageFromModality(const char *                      modality,
                                  unsigned int                      dimension = 2,
                                  const PixelFormat &               pf = PixelFormat(),
                                  const PhotometricInterpretation & pi = PhotometricInterpretation(),
                                  double                            rescaleintercept = 0,
                                  double                            rescaleslope = 1);

private:
  static Tag
  GetSpacingTagFromMediaStorage(const MediaStorage &);
  static Tag
  GetZSpacingTagFromMediaStorage(const MediaStorage &);
};

} // end namespace mdcm

#endif // MDCMIMAGEHELPER_H
