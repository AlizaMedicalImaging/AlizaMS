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

#ifndef MDCMBASICOFFSETTABLE_H
#define MDCMBASICOFFSETTABLE_H

#include "mdcmFragment.h"
#include "mdcmSettings.h"
#include "mdcmParseException.h"

namespace mdcm
{
/**
 * Class to represent a BasicOffsetTable
 */

class MDCM_EXPORT BasicOffsetTable : public Fragment
{
public:
  BasicOffsetTable()
    : Fragment()
  {}
  friend std::ostream &
  operator<<(std::ostream & os, const BasicOffsetTable & val);
  template <typename TSwap>
  std::istream &
  Read(std::istream & is)
  {
    const Tag itemStart(0xfffe, 0xe000);
    if (!TagField.Read<TSwap>(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
    if (TagField != itemStart)
    {
      throw std::logic_error("Siemens Icon issue?");
    }
    if (!ValueLengthField.Read<TSwap>(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
    SmartPointer<ByteValue> bv = new ByteValue;
    // CVE-2026-3650
	if (Settings::GetCheckLength())
    {
      const std::streampos cur = is.tellg();
      if (cur != std::streampos(-1))
      {
        is.seekg(0, std::ios::end);
        const std::streampos end = is.tellg();
        is.seekg(cur);
        if (end != std::streampos(-1) && is.good() &&
            static_cast<uint64_t>(end - cur) < static_cast<uint32_t>(ValueLengthField))
        {
          mdcmAlwaysWarnMacro(
            "The \"Value Length\" of the Basic Offset Table is" <<
            static_cast<double>(ValueLengthField) / (1024.0 * 1024.0) <<
            " MB and exceeds the remaining stream size; the file will be rejected.");
          throw ParseLengthException();
        }
      }
    }
    bv->SetLength(ValueLengthField);
    if (!bv->Read<TSwap>(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
    ValueField = bv;
    return is;
  }
};

inline std::ostream &
operator<<(std::ostream & os, const BasicOffsetTable & val)
{
  os << " BasicOffsetTable Length=" << val.ValueLengthField << std::endl;
  if (val.ValueField)
  {
    const ByteValue * bv = val.GetByteValue();
    if (bv)
      os << *bv;
  }
  return os;
}

} // end namespace mdcm

#endif // MDCMBASICOFFSETTABLE_H
