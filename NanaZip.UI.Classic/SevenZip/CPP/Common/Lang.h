// Common/Lang.h

#ifndef __COMMON_LANG_H
#define __COMMON_LANG_H

#include "MyString.h"

class CLang
{
  wchar_t *_text;
  CRecordVector<UInt32> _ids;
  CRecordVector<UInt32> _offsets;

  bool OpenFromString(const AString &s);
public:
  UStringVector Comments;

  CLang(): _text(0) {}
  ~CLang() { Clear(); }
  bool Open(CFSTR fileName, const char *id);
  void Clear() throw();
  bool IsEmpty() const { return _ids.IsEmpty(); }
  const wchar_t *Get(UInt32 id) const throw();
};

#endif
