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
#ifndef MDCMREADER_H
#define MDCMREADER_H

#include "mdcmFile.h"
#include <fstream>

namespace mdcm
{
/**
 * Reader
 * A DataSet DOES NOT contains group 0x0002 (see FileMetaInformation)
 *
 * This is really a DataSet reader; will not make sure the dataset conform
 * to any IOD at all.
 *
 */

enum class ReaderErrorCode : uint16_t
{
  NoError = 0,
  NoFile = 1,
  CheckVLFailed = 2,
  DepthLimit = 3,
  OtherError = 999
};

class MDCM_EXPORT Reader
{
public:
  Reader();
  virtual ~Reader();
  virtual bool
  Read();
  void
  SetFileName(const char *);
  void
  SetStream(std::istream & input_stream)
  {
    Stream = &input_stream;
  }
  const File &
  GetFile() const
  {
    return *F;
  }
  File &
  GetFile()
  {
    return *F;
  }
  void
  SetFile(File & file)
  {
    F = &file;
  }
  bool
  ReadUpToTag(const Tag & tag, const std::set<Tag> & skiptags = std::set<Tag>());
  bool
  ReadSelectedTags(const std::set<Tag> & tags, bool readvalues = true);
  bool
  ReadSelectedPrivateTags(const std::set<PrivateTag> & ptags, bool readvalues = true);
  bool
  CanRead() const;
#if 0
  // For wrapped language, return type is compatible with System::FileSize return type
  // Use native std::streampos / std::streamoff directly from the stream from C++
  size_t GetStreamCurrentPosition() const;
#endif
  ReaderErrorCode GetReaderErrorCode() const;

protected:
  SmartPointer<File> F;
  ReaderErrorCode error_code{};

private:
  template <typename T_Caller>
  bool
  InternalReadCommon(const T_Caller &);
  TransferSyntax
  GuessTransferSyntax();
  std::istream *  Stream{};
  std::ifstream * Ifstream{};
};

} // end namespace mdcm

#endif // MDCMREADER_H
