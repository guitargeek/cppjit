#ifndef CPYRT_CUSTOMPYTYPES_H
#define CPYRT_CUSTOMPYTYPES_H

#include "cppjit_interop.h"
#include "cpyrt.h"

namespace cppjit::cpyrt {

/** Custom "builtins," detectable by type, for pass by ref and improved
    performance.
 */

//- custom type representing typedef to pointer of class ---------------------
extern PyTypeObject* TypedefPointerToClass_Type;

// A typedefpointertoclassobject pointer is the Python object itself; its data
// is kept in the type data block of its type, see TypeDataOffset.
struct typedefpointertoclassobject {
  struct Data {
    interop::TCppScope_t fCppType;
  };

  static Data* GetData(const typedefpointertoclassobject* self) {
    return (Data*)sDataOffset.Get(self, TypedefPointerToClass_Type);
  }

  interop::TCppScope_t& fCppType() const { return GetData(this)->fCppType; }

  inline static TypeDataOffset sDataOffset;
};

template <typename T> inline bool TypedefPointerToClass_Check(T* object) {
  return object &&
         PyObject_TypeCheck((PyObject*)object, TypedefPointerToClass_Type);
}

template <typename T> inline bool TypedefPointerToClass_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == TypedefPointerToClass_Type;
}

//- custom instance method object type and type verification -----------------
extern PyTypeObject CustomInstanceMethod_Type;

template <typename T> inline bool CustomInstanceMethod_Check(T* object) {
  return object && PyObject_TypeCheck(object, &CustomInstanceMethod_Type);
}

template <typename T> inline bool CustomInstanceMethod_CheckExact(T* object) {
  return object && Py_TYPE(object) == &CustomInstanceMethod_Type;
}

PyObject* CustomInstanceMethod_New(PyObject* func, PyObject* self,
                                   PyObject* pyclass);

//- custom iterator for high performance std::vector iteration ---------------
extern PyTypeObject* IndexIter_Type;

struct indexiterobject {
  struct Data {
    PyObject* ii_container;
    Py_ssize_t ii_pos;
    Py_ssize_t ii_len;
  };

  static Data* GetData(const indexiterobject* self) {
    return (Data*)sDataOffset.Get(self, IndexIter_Type);
  }

  PyObject*& ii_container() const { return GetData(this)->ii_container; }
  Py_ssize_t& ii_pos() const { return GetData(this)->ii_pos; }
  Py_ssize_t& ii_len() const { return GetData(this)->ii_len; }

  inline static TypeDataOffset sDataOffset;
};

// VectorIter_Type derives from IndexIter_Type
extern PyTypeObject* VectorIter_Type;

class Converter;
struct vectoriterobject : public indexiterobject {
  enum EFlags {
    kDefault = 0x0000,
    kNeedLifeLine = 0x0001,
    kIsPolymorphic = 0x0002,
  };

  struct Data {
    void* vi_data;
    Py_ssize_t vi_stride;
    Converter* vi_converter;
    interop::TCppScope_t vi_klass;
    int vi_flags;
  };

  static Data* GetData(const vectoriterobject* self) {
    return (Data*)sDataOffset.Get(self, VectorIter_Type);
  }

  void*& vi_data() const { return GetData(this)->vi_data; }
  Py_ssize_t& vi_stride() const { return GetData(this)->vi_stride; }
  Converter*& vi_converter() const { return GetData(this)->vi_converter; }
  interop::TCppScope_t& vi_klass() const { return GetData(this)->vi_klass; }
  int& vi_flags() const { return GetData(this)->vi_flags; }

  inline static TypeDataOffset sDataOffset;
};

//- type initialization (at module load) --------------------------------------
bool CustomPyTypes_InitTypes(PyObject* module);

} // namespace cppjit::cpyrt

#endif // !CPYRT_CUSTOMPYTYPES_H
