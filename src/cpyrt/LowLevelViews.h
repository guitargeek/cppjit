#ifndef CPYRT_LOWLEVELVIEWS_H
#define CPYRT_LOWLEVELVIEWS_H

// Bindings
#include "Dimensions.h"

// Standard
#include <complex>
#include <cstddef>
#include <stddef.h>

namespace cppjit::cpyrt {

class Converter;

//- low level view type
//---------------------------------------------------------
extern PyTypeObject* LowLevelView_Type;

// A LowLevelView pointer is the Python object itself; its data is kept in the
// type data block of LowLevelView_Type, see TypeDataOffset.
class LowLevelView {
public:
  enum EFlags {
    kDefault = 0x0000,
    kIsCppArray = 0x0001, // allocated with new[]
    kIsFixed = 0x0002,    // fixed size array (assumed flat)
    kIsOwner = 0x0004
  }; // Python owns

public:
  typedef LowLevelView* (*Creator_t)(void*, cdims_t);

  struct Data {
    Py_buffer fBufInfo;
    void** fBuf;
    Converter* fConverter;
    Converter* fElemCnv;
    Creator_t fCreator; // for slicing, which requires copying
  };

  static Data* GetData(const LowLevelView* self) {
    return (Data*)sDataOffset.Get(self, LowLevelView_Type);
  }

  Py_buffer& fBufInfo() const { return GetData(this)->fBufInfo; }
  void**& fBuf() const { return GetData(this)->fBuf; }
  Converter*& fConverter() const { return GetData(this)->fConverter; }
  Converter*& fElemCnv() const { return GetData(this)->fElemCnv; }
  Creator_t& fCreator() const { return GetData(this)->fCreator; }

public:
  void* get_buf() { return fBuf() ? *fBuf() : fBufInfo().buf; }
  void set_buf(void** buf) {
    fBuf() = buf;
    fBufInfo().buf = get_buf();
  }

  bool resize(size_t sz);

private:
  LowLevelView() = delete;
  inline static TypeDataOffset sDataOffset;
};

#define CPPJIT_DECL_VIEW_CREATOR(type)                                         \
  PyObject* CreateLowLevelView(type*, cdims_t shape);                          \
  PyObject* CreateLowLevelView(type**, cdims_t shape)

CPPJIT_DECL_VIEW_CREATOR(bool);
CPPJIT_DECL_VIEW_CREATOR(char);
CPPJIT_DECL_VIEW_CREATOR(signed char);
CPPJIT_DECL_VIEW_CREATOR(unsigned char);
CPPJIT_DECL_VIEW_CREATOR(std::byte);
PyObject* CreateLowLevelView_i8(int8_t*, cdims_t shape);
PyObject* CreateLowLevelView_i8(int8_t**, cdims_t shape);
PyObject* CreateLowLevelView_i8(uint8_t*, cdims_t shape);
PyObject* CreateLowLevelView_i8(uint8_t**, cdims_t shape);
PyObject* CreateLowLevelView_i16(int16_t*, cdims_t shape);
PyObject* CreateLowLevelView_i16(int16_t**, cdims_t shape);
PyObject* CreateLowLevelView_i16(uint16_t*, cdims_t shape);
PyObject* CreateLowLevelView_i16(uint16_t**, cdims_t shape);
PyObject* CreateLowLevelView_i32(int32_t*, cdims_t shape);
PyObject* CreateLowLevelView_i32(int32_t**, cdims_t shape);
PyObject* CreateLowLevelView_i32(uint32_t*, cdims_t shape);
PyObject* CreateLowLevelView_i32(uint32_t**, cdims_t shape);

CPPJIT_DECL_VIEW_CREATOR(short);
CPPJIT_DECL_VIEW_CREATOR(unsigned short);
CPPJIT_DECL_VIEW_CREATOR(int);
CPPJIT_DECL_VIEW_CREATOR(unsigned int);
CPPJIT_DECL_VIEW_CREATOR(long);
CPPJIT_DECL_VIEW_CREATOR(unsigned long);
CPPJIT_DECL_VIEW_CREATOR(long long);
CPPJIT_DECL_VIEW_CREATOR(unsigned long long);
CPPJIT_DECL_VIEW_CREATOR(float);
CPPJIT_DECL_VIEW_CREATOR(double);
CPPJIT_DECL_VIEW_CREATOR(long double);
CPPJIT_DECL_VIEW_CREATOR(std::complex<float>);
CPPJIT_DECL_VIEW_CREATOR(std::complex<double>);
CPPJIT_DECL_VIEW_CREATOR(std::complex<int>);
CPPJIT_DECL_VIEW_CREATOR(std::complex<long>);

PyObject* CreateLowLevelViewString(char**, cdims_t shape);
PyObject* CreateLowLevelViewString(const char**, cdims_t shape);

inline PyObject* CreatePointerView(void* ptr, cdims_t shape = 0) {
  return CreateLowLevelView((uintptr_t*)ptr, shape);
}

//- low level view type and type verification --------------------------------
template <typename T> inline bool LowLevelView_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, LowLevelView_Type);
}

template <typename T> inline bool LowLevelView_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == LowLevelView_Type;
}

//- type initialization (at module load) --------------------------------------
bool LowLevelView_InitType(PyObject* module);

} // namespace cppjit::cpyrt

#endif // !CPYRT_LOWLEVELVIEWS_H
