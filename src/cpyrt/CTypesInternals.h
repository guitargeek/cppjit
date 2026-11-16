#ifndef CPYRT_CTYPESINTERNALS_H
#define CPYRT_CTYPESINTERNALS_H

// Bindings
#include "cpyrt.h"

// Access to the internals of ctypes objects. These are not public, but have
// been stable for a long time: the fields follow the object header, the size
// of which is opaque in the stable ABI and thus taken from the runtime.

namespace cppjit::cpyrt {

// Size of the PyObject header of the running interpreter.
Py_ssize_t ObjectHeaderSize();

} // namespace cppjit::cpyrt

// ctypes' CDataObject (the base of all ctypes instances)
struct cpyrt_tagCDataObject {
  struct Data {
    char* b_ptr;
    int b_needsfree;
  };

  Data* GetData() const {
    return (Data*)((char*)this + cppjit::cpyrt::ObjectHeaderSize());
  }

  char*& b_ptr() const { return GetData()->b_ptr; }
  int& b_needsfree() const { return GetData()->b_needsfree; }
};

// ctypes' PyCArgObject (the result of byref()); note that older Pythons protect
// 'D' with HAVE_LONG_LONG
struct cpyrt_tagPyCArgObject {
  struct Data {
    void* pffi_type;
    char tag;
    union { // for convenience, kept only relevant vals
      char c;
      char b;
      short h;
      int i;
      long l;
      long long q;
      long double g;
      void* p;
#if PY_VERSION_HEX >= 0x030e0000
      double D[2];
      float F[2];
      long double G[2];
#endif
    } value;
    PyObject* obj;
#if PY_VERSION_HEX >= 0x030e0000
    Py_ssize_t size;
#endif
  };

  Data* GetData() const {
    return (Data*)((char*)this + cppjit::cpyrt::ObjectHeaderSize());
  }

  PyObject*& obj() const { return GetData()->obj; }
};

#endif // !CPYRT_CTYPESINTERNALS_H
