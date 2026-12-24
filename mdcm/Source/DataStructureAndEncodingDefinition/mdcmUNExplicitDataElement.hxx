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

#ifndef MDCMUNEXPLICITDATAELEMENT_TXX
#define MDCMUNEXPLICITDATAELEMENT_TXX

#include "mdcmSequenceOfItems.h"
#include "mdcmSequenceOfFragments.h"
#include "mdcmVL.h"
#include "mdcmParseException.h"
#include "mdcmValueIO.h"
#include "mdcmSwapper.h"
#include "mdcmSettings.h"

namespace mdcm
{

template <typename TSwap>
std::istream &
UNExplicitDataElement::Read(std::istream & is)
{
  ReadPreValue<TSwap>(is);
  return ReadValue<TSwap>(is);
}

template <typename TSwap>
std::istream &
UNExplicitDataElement::ReadPreValue(std::istream & is)
{
  TagField.Read<TSwap>(is);
  // See PS 3.5, Data Element Structure With UNExplicit VR
  if (!is)
  {
    if (!is.eof())
    {
      assert(0 && "Should not happen");
    }
    return is;
  }
  if (TagField == Tag(0xfffe, 0xe0dd))
  {
    ParseException pe;
    pe.SetLastElement(*this);
    throw pe;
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
    VRField = VR::INVALID;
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
  catch (const std::logic_error &)
  {
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
    ParseException pe;
    pe.SetLastElement(*this);
    throw pe;
#endif
  }
  if (VRField == VR::UN)
  {
    is.seekg(-2, std::ios::cur);
  }
  // Read Value Length
  if (VR::GetLength(VRField) == 4 && VRField != VR::UN)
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
      assert(0 && "Should not happen");
      return is;
    }
  }
  return is;
}

template <typename TSwap>
std::istream &
UNExplicitDataElement::ReadValue(std::istream & is, bool readvalues)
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
    // Check whether or not this is an undefined length sequence
    assert(TagField != Tag(0x7fe0, 0x0010));
    ValueField = new SequenceOfItems;
  }
  else if (ValueLengthField.IsUndefined())
  {
    if (VRField == VR::UN)
    {
      // Support cp246 conforming file:
      // Enhanced_MR_Image_Storage_PixelSpacingNotIn_0028_0030.dcm (illegal)
      // vs
      // undefined_length_un_vr.dcm
      assert(TagField != Tag(0x7fe0, 0x0010));
      ValueField = new SequenceOfItems;
      ValueField->SetLength(ValueLengthField);
      try
      {
        // cp246 compliant
        if (!ValueIO<ImplicitDataElement, TSwap>::Read(is, *ValueField, readvalues))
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
        // Must be one of those non-cp246 file...
        // but for some reason seekg back to previous offset + Read
        // as UNExplicit does not work
        throw std::logic_error("CP 246");
      }
      return is;
    }
    else
    {
      // Ok this is Pixel Data fragmented...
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
  if (TagField == Tag(0x2001, 0xe05f) || TagField == Tag(0x2001, 0xe100) || TagField == Tag(0x2005, 0xe080) ||
      TagField == Tag(0x2005, 0xe083) || TagField == Tag(0x2005, 0xe084) || TagField == Tag(0x2005, 0xe402))
  // TagField.IsPrivate() && VRField == VR::SQ
  //-> Does not work for 0029
  // we really need to read item marker
  {
    assert(0); // Could we possibly be so unlucky to have this mixture of bugs
  }
  if (!ValueIO<UNExplicitDataElement, TSwap>::Read(is, *ValueField, readvalues))
  {
    ParseException pe;
    pe.SetLastElement(*this);
    throw pe;
  }
  return is;
}

template <typename TSwap>
std::istream &
UNExplicitDataElement::ReadWithLength(std::istream & is, VL &)
{
  return Read<TSwap>(is);
}

} // end namespace mdcm

#endif // MDCMUNEXPLICITDATAELEMENT_TXX
