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
#ifndef MDCMEXPLICITDATAELEMENT_TXX
#define MDCMEXPLICITDATAELEMENT_TXX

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
ExplicitDataElement::Read(std::istream & is)
{
  ReadPreValue<TSwap>(is);
  return ReadValue<TSwap>(is);
}

template <typename TSwap>
std::istream &
ExplicitDataElement::ReadPreValue(std::istream & is)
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
  if (TagField == Tag(0xfffe, 0xe0dd))
  {
    ParseException pe;
    pe.SetLastElement(*this);
    throw pe;
  }
  const Tag itemDelItem(0xfffe, 0xe00d);
  if (TagField == itemDelItem)
  {
    if (!ValueLengthField.Read<TSwap>(is))
    {
      assert(0 && "Should not happen");
      return is;
    }
    if (ValueLengthField)
    {
      mdcmDebugMacro("Item Delimitation Item has a length different from 0 and is: " << ValueLengthField);
    }
    ValueLengthField = 0;
    ValueField = nullptr;
    VRField = VR::INVALID;
    return is;
  }
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
  if (TagField == Tag(0x00ff, 0x4aa5))
  {
    // gdcmDataExtra/gdcmBreakers/DigitexAlpha_no_7FE0.dcm
    is.seekg(-4, std::ios::cur);
    TagField = Tag(0x7fe0, 0x0010);
    VRField = VR::OW;
    ValueField = new ByteValue;
    std::streampos s = is.tellg();
    is.seekg(0, std::ios::end);
    std::streampos e = is.tellg();
    is.seekg(s, std::ios::beg);
    ValueField->SetLength(static_cast<int32_t>(e - s));
    ValueLengthField = ValueField->GetLength();
    const bool failed = !ValueIO<ExplicitDataElement, TSwap, uint16_t>::Read(is, *ValueField, true);
    if (failed)
    {
      throw std::logic_error("Exception");
    }
    return is;
  }
#endif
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
      assert(0 && "Should not happen");
      return is;
    }
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
    // Hack for SIEMENS Leonardo
    if (ValueLengthField == 0x0006 && VRField == VR::UL && TagField.GetGroup() == 0x0009)
    {
      mdcmWarningMacro("Replacing VL=0x0006 with VL=0x0004, for Tag=" << TagField
                       << " in order to read a buggy DICOM file.");
      ValueLengthField = 0x0004;
    }
#endif
  }
  // MM: What if 0000,0000 was indeed -wrongly- sent, we should be able to continue
  // chances is that 99% of times there is now way we can reach here, so safely throw an exception
  if (TagField == Tag(0x0000, 0x0000) && ValueLengthField == 0 && VRField == VR::INVALID)
  {
    ParseException pe;
    pe.SetLastElement(*this);
    throw pe;
  }
#ifdef ELSCINT1_01F7_1070
  if (TagField == Tag(0x01f7, 0x1070))
  {
    ValueLengthField = ValueLengthField - 7;
  }
#endif
  return is;
}

template <typename TSwap>
std::istream &
ExplicitDataElement::ReadValue(std::istream & is, bool readvalues)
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
    if (TagField == Tag(0x7fe0, 0x0010))
    {
      assert(VRField & VR::OB_OW || VRField == VR::UN);
      ValueField = new SequenceOfFragments;
    }
#if 1
    else if (TagField == Tag(0x7fe1, 0x1060) && VRField == VR::OB)
    {
      // GEMS_Ultrasound_MovieGroup_001
      mdcmWarningMacro("Private Pixel Sequence (7fe1, 1060)");
      ValueField = new SequenceOfFragments;
    }
#endif
    else
    {
      // Support cp246 conforming file:
      // Enhanced_MR_Image_Storage_PixelSpacingNotIn_0028_0030.dcm (illegal)
      // vs
      // undefined_length_un_vr.dcm
      assert(TagField != Tag(0x7fe0, 0x0010));
      assert(VRField == VR::UN);
      ValueField = new SequenceOfItems;
      ValueField->SetLength(ValueLengthField);
      try
      {
        if (!ValueIO<ImplicitDataElement, TSwap>::Read(is, *ValueField, readvalues)) // cp246 compliant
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
        // Must be one of those non-cp246 file,
        // but for some reason seekg back to previous offset + Read
        // as Explicit does not work.
        ParseException pe;
        pe.SetLastElement(*this);
        throw pe;
      }
      return is;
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
  this->SetValueFieldLength(ValueLengthField, readvalues);
#if defined(MDCM_SUPPORT_BROKEN_IMPLEMENTATION) && 0
  // PHILIPS_Intera-16-MONO2-Uncompress.dcm
  if (TagField == Tag(0x2001, 0xe05f) || TagField == Tag(0x2001, 0xe100) || TagField == Tag(0x2005, 0xe080) ||
      TagField == Tag(0x2005, 0xe083) || TagField == Tag(0x2005, 0xe084) || TagField == Tag(0x2005, 0xe402))
  {
    mdcmWarningMacro("ByteSwaping Private SQ: " << TagField);
    assert(VRField == VR::SQ);
    assert(TagField.IsPrivate());
    try
    {
      if (!ValueIO<ExplicitDataElement, SwapperDoOp>::Read(is, *ValueField, readvalues))
      {
        assert(0 && "Should not happen");
      }
      Value *           v = &*ValueField;
      SequenceOfItems * sq = dynamic_cast<SequenceOfItems *>(v);
      assert(sq);
      SequenceOfItems::Iterator it = sq->Begin();
      for (; it != sq->End(); ++it)
      {
        Item &         item = *it;
        DataSet &      ds = item.GetNestedDataSet();
        ByteSwapFilter bsf(ds);
        bsf.ByteSwap();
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
    catch (const std::exception & ex)
    {
      ValueLengthField = ValueField->GetLength();
    }
    return is;
  }
#endif
  bool failed;
  if (VRField & VR::VRASCII)
  {
    failed = !ValueIO<ExplicitDataElement, TSwap>::Read(is, *ValueField, readvalues);
  }
  else
  {
    assert(VRField & VR::VRBINARY);
    unsigned int vrsize = VRField.GetSize();
    assert(vrsize == 1 || vrsize == 2 || vrsize == 4 || vrsize == 8);
    if (VRField == VR::AT)
      vrsize = 2;
    switch (vrsize)
    {
      case 1:
        failed = !ValueIO<ExplicitDataElement, TSwap, uint8_t>::Read(is, *ValueField, readvalues);
        break;
      case 2:
        failed = !ValueIO<ExplicitDataElement, TSwap, uint16_t>::Read(is, *ValueField, readvalues);
        break;
      case 4:
        failed = !ValueIO<ExplicitDataElement, TSwap, uint32_t>::Read(is, *ValueField, readvalues);
        break;
      case 8:
        failed = !ValueIO<ExplicitDataElement, TSwap, uint64_t>::Read(is, *ValueField, readvalues);
        break;
      default:
        failed = true;
        assert(0);
    }
  }
  if (failed)
  {
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
    if (TagField == Tag(0x7fe0, 0x0010))
    {
      // PMS-IncompletePixelData.dcm
      mdcmAlwaysWarnMacro("Pixel Data may be corrupted");
      is.clear();
    }
    else
#endif
    {
      // Might be the famous UN 16bits
      ParseException pe;
      pe.SetLastElement(*this);
      throw pe;
    }
    return is;
  }
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
  if (SequenceOfItems * sqi = dynamic_cast<SequenceOfItems *>(&GetValue()))
  {
    assert(ValueField->GetLength() == ValueLengthField);
    if (!ValueLengthField.IsUndefined())
    {
      // PhilipsInteraSeqTermInvLen.dcm
      // contains an extra seq del item marker, which we are not loading. Therefore the
      // total length needs to be recomputed when sqi is expressed in defined length
      VL dummy = sqi->template ComputeLength<ExplicitDataElement>();
      ValueLengthField = dummy;
      sqi->SetLength(dummy);
      assert(dummy == ValueLengthField);
    }
  }
  else if (SequenceOfFragments * sqf = dynamic_cast<SequenceOfFragments *>(&GetValue()))
  {
    assert(ValueField->GetLength() == ValueLengthField);
    assert(sqf->GetLength() == ValueLengthField);
    (void)sqf;
    assert(ValueLengthField.IsUndefined());
  }
#endif
  return is;
}

template <typename TSwap>
std::istream &
ExplicitDataElement::ReadWithLength(std::istream & is, VL &)
{
  return Read<TSwap>(is);
}

template <typename TSwap>
const std::ostream &
ExplicitDataElement::Write(std::ostream & os) const
{
  if (TagField == Tag(0xfffe, 0xe0dd))
  {
    throw std::logic_error("Impossible");
  }
  if (!TagField.Write<TSwap>(os))
  {
    assert(0 && "Should not happen");
    return os;
  }
  const Tag itemDelItem(0xfffe, 0xe00d);
  if (TagField == itemDelItem)
  {
    assert(0);
    assert(ValueField == nullptr);
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
    if (ValueLengthField != 0)
    {
      mdcmWarningMacro("Item Delimitation Item has length different from 0");
      const VL zero = 0;
      zero.Write<TSwap>(os);
      return os;
    }
#endif
    assert(ValueLengthField == 0);
    if (!ValueLengthField.Write<TSwap>(os))
    {
      assert(0 && "Should not happen");
    }
    return os;
  }
  const bool vr16bitsimpossible = (VRField & VR::VL16) && (ValueLengthField > static_cast<uint32_t>(VL::GetVL16Max()));
  if (VRField == VR::INVALID || vr16bitsimpossible)
  {
    if (TagField.IsPrivateCreator())
    {
      assert(!vr16bitsimpossible);
      const VR lo = VR::LO;
      lo.Write(os);
      ValueLengthField.Write16<TSwap>(os);
    }
    else if (TagField.IsGroupLength())
    {
      assert(!vr16bitsimpossible);
      const VR ul = VR::UL;
      ul.Write(os);
      ValueLengthField.Write16<TSwap>(os);
    }
    else
    {
      const VR un = VR::UN;
      un.Write(os);
      if (ValueField && dynamic_cast<const SequenceOfItems *>(&*ValueField))
      {
        VL vl = 0xffffffff;
        vl.Write<TSwap>(os);
      }
      else
      {
        ValueLengthField.Write<TSwap>(os);
      }
    }
  }
  else
  {
    assert(VRField.IsVRFile() && VRField != VR::INVALID);
    if (!VRField.Write(os))
    {
      assert(0 && "Should not happen");
      return os;
    }
    if (VRField & VR::VL32)
    {
      if (!ValueLengthField.Write<TSwap>(os))
      {
        assert(0 && "Should not happen");
        return os;
      }
    }
    else
    {
      // 16bits only
      if (!ValueLengthField.template Write16<TSwap>(os))
      {
        assert(0 && "Should not happen");
        return os;
      }
    }
  }
  if (ValueLengthField)
  {
// TODO check
#if 0
    // Special case, check SQ
    if (GetVR() == VR::SQ)
    {
      mdcmAssertAlwaysMacro(dynamic_cast<const SequenceOfItems *>(&GetValue()));
    }
    // check consistency in Length:
    if (GetByteValue())
    {
      assert(ValueField->GetLength() == ValueLengthField);
    }
    else if (const SequenceOfItems * sqi = dynamic_cast<const SequenceOfItems *>(&GetValue()))
    {
      assert(ValueField->GetLength() == ValueLengthField);
      // Recompute the total length:
      if (!ValueLengthField.IsUndefined())
      {
        VL dummy = sqi->template ComputeLength<ExplicitDataElement>();
        mdcmAssertAlwaysMacro(dummy == ValueLengthField);
        (void)dummy;
      }
    }
    else if (GetSequenceOfFragments())
    {
      assert(ValueField->GetLength() == ValueLengthField);
    }
#endif
    if (VRField == VR::UN && ValueLengthField.IsUndefined())
    {
      assert(TagField == Tag(0x7fe0, 0x0010) || GetValueAsSQ());
      ValueIO<ImplicitDataElement, TSwap>::Write(os, *ValueField);
    }
#ifdef MDCM_SUPPORT_BROKEN_IMPLEMENTATION
    else if (VRField == VR::INVALID && dynamic_cast<const SequenceOfItems *>(&*ValueField))
    {
      // MM: We have pretended so far that the Sequence was encoded as UN. Well the real
      // troubles is that we cannot store the length as explicit length, otherwise
      // we will loose the SQ, therefore change the length into undefined length
      // and add a seq del item:
      ValueIO<ImplicitDataElement, TSwap>::Write(os, *ValueField);
      if (!ValueLengthField.IsUndefined())
      {
        // MM: eg. TestWriter with ExplicitVRforPublicElementsImplicitVRforShadowElements.dcm
        // seq del item is not stored, write it !
        const Tag seqDelItem(0xfffe, 0xe0dd);
        seqDelItem.Write<TSwap>(os);
        VL zero = 0;
        zero.Write<TSwap>(os);
      }
    }
#endif
    else
    {
      bool failed;
      if (VRField & VR::VRASCII || VRField == VR::INVALID)
      {
        failed = !ValueIO<ExplicitDataElement, TSwap>::Write(os, *ValueField);
      }
      else
      {
        assert(VRField & VR::VRBINARY);
        unsigned int vrsize = VRField.GetSize();
        assert(vrsize == 1 || vrsize == 2 || vrsize == 4 || vrsize == 8);
        if (VRField == VR::AT)
          vrsize = 2;
        switch (vrsize)
        {
          case 1:
            failed = !ValueIO<ExplicitDataElement, TSwap, uint8_t>::Write(os, *ValueField);
            break;
          case 2:
            failed = !ValueIO<ExplicitDataElement, TSwap, uint16_t>::Write(os, *ValueField);
            break;
          case 4:
            failed = !ValueIO<ExplicitDataElement, TSwap, uint32_t>::Write(os, *ValueField);
            break;
          case 8:
            failed = !ValueIO<ExplicitDataElement, TSwap, uint64_t>::Write(os, *ValueField);
            break;
          default:
            failed = true;
            assert(0);
            break;
        }
      }
      if (failed)
      {
        assert(0 && "Should not happen");
      }
    }
  }
  return os;
}

} // end namespace mdcm

#endif // MDCMEXPLICITDATAELEMENT_TXX
