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

#ifndef MDCMCP246EXPLICITDATAELEMENT_TXX
#define MDCMCP246EXPLICITDATAELEMENT_TXX

#include "mdcmSequenceOfItems.h"
#include "mdcmSequenceOfFragments.h"
#include "mdcmVL.h"
#include "mdcmParseException.h"
#include "mdcmImplicitDataElement.h"
#include "mdcmValueIO.h"
#include "mdcmSwapper.h"
#include "mdcmSettings.h"

namespace mdcm
{

template <typename TSwap>
std::istream &
CP246ExplicitDataElement::Read(std::istream & is)
{
  ReadPreValue<TSwap>(is);
  return ReadValue<TSwap>(is);
}

template <typename TSwap>
std::istream &
CP246ExplicitDataElement::ReadPreValue(std::istream & is)
{
  TagField.Read<TSwap>(is);
  if (!is)
  {
    if (!is.eof())
    {
      assert(0 && "Should not happen");
    }
    return is;
  }
  assert(TagField != Tag(0xfffe, 0xe0dd));
  const Tag itemDelItem(0xfffe, 0xe00d);
  if (TagField == itemDelItem)
  {
    if (!ValueLengthField.Read<TSwap>(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
    if (ValueLengthField != 0)
    {
      mdcmDebugMacro("Item Delimitation Item has a length different from 0");
    }
    ValueField = nullptr;
    return is;
  }
  try
  {
    if (!VRField.Read(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
  }
  catch (const ParseDepthException &)
  {
    throw;
  }
  catch (const ParseLengthException &)
  {
    throw;
  }
  catch (const std::exception &)
  {
    mdcmWarningMacro("Assuming 16 bits VR for Tag=" << TagField << " in order to read a buggy DICOM file.");
    VRField = VR::INVALID;
  }
  if (VR::GetLength(VRField) == 4)
  {
    if (!ValueLengthField.Read<TSwap>(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
  }
  else
  {
    // 16bits only
    if (!ValueLengthField.template Read16<TSwap>(is))
    {
      // The following is occurs with gdcm 2.0.17 when two
      // seq del item marker are found
      // See UnexpectedSequenceDelimiterInFixedLengthSequence.dcm
      throw std::logic_error("Should not happen, CP246");
    }
  }
  return is;
}

template <typename TSwap>
std::istream &
CP246ExplicitDataElement::ReadValue(std::istream & is, bool readvalues)
{
  if (is.eof())
    return is;
#if 0
  std::cout << "ValueLengthField = " << ValueLengthField << std::endl;
#endif
  if (ValueLengthField == 0)
  {
    ValueField = nullptr;
    return is;
  }
  if (VRField == VR::SQ)
  {
    assert(TagField != Tag(0x7fe0, 0x0010));
    ValueField = new SequenceOfItems;
  }
  else if (ValueLengthField.IsUndefined())
  {
    if (VRField == VR::UN)
    {
      // MM: Support cp246 conforming file
      // Enhanced_MR_Image_Storage_PixelSpacingNotIn_0028_0030.dcm (illegal)
      // vs
      // undefined_length_un_vr.dcm
      assert(TagField != Tag(0x7fe0, 0x0010));
      ValueField = new SequenceOfItems;
      ValueField->SetLength(ValueLengthField); // perform realloc
      try
      {
        if (!ValueIO<CP246ExplicitDataElement, TSwap>::Read(is, *ValueField, readvalues)) // non cp246
        {
          assert(0);
        }
      }
      catch (const ParseDepthException &)
      {
        throw;
      }
      catch (const ParseLengthException &)
      {
        throw;
      }
      catch (const std::exception &)
      {
        // MM: Must be one of those non-cp246 file,
        // but for some reason seekg back to previous offset + Read
        // as CP246Explicit does not work.
        ParseException pe;
        pe.SetLastElement(*this);
        throw pe;
      }
      return is;
    }
    else
    {
      // Pixel Data
      assert(TagField == Tag(0x7fe0, 0x0010));
      assert(VRField & VR::OB_OW);
      ValueField = new SequenceOfFragments;
    }
  }
  else
  {
    ValueField = new ByteValue;
    // CVE-2026-3650
    if (readvalues && Settings::GetCheckLength())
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
            "The \"Value Length\" of tag " << TagField <<
            " is " << static_cast<double>(ValueLengthField) / (1024.0 * 1024.0) <<
            " MB and exceeds the remaining stream size; the file will be rejected.");
          throw ParseLengthException();
        }
      }
    }
  }
  ValueField->SetLength(ValueLengthField);
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
  if (TagField == Tag(0x2001, 0xe05f) || TagField == Tag(0x2001, 0xe100) || TagField == Tag(0x2005, 0xe080) ||
      TagField == Tag(0x2005, 0xe083) || TagField == Tag(0x2005, 0xe084))
  {
    mdcmWarningMacro("ByteSwaping Private SQ: " << TagField);
    assert(VRField == VR::SQ);
    try
    {
      if (!ValueIO<CP246ExplicitDataElement, SwapperDoOp>::Read(is, *ValueField, readvalues))
      {
        assert(0 && "Should not happen");
      }
    }
    catch (const ParseDepthException &)
    {
      throw;
    }
    catch (const ParseLengthException &)
    {
      throw;
    }
    catch (const std::exception &)
    {
      ValueLengthField = ValueField->GetLength();
    }
    return is;
  }
#endif
  if (!ValueIO<CP246ExplicitDataElement, TSwap>::Read(is, *ValueField, readvalues))
  {
    // Might be the UN 16bits
    ParseException pe;
    pe.SetLastElement(*this);
    throw pe;
  }
  return is;
}

template <typename TSwap>
std::istream &
CP246ExplicitDataElement::ReadWithLength(std::istream & is, VL &)
{
  return Read<TSwap>(is);
}

} // end namespace mdcm

#endif // MDCMCP246EXPLICITDATAELEMENT_TXX
