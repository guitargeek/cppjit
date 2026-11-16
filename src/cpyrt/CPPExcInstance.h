#ifndef CPYRT_CPPEXCINSTANCE_H
#define CPYRT_CPPEXCINSTANCE_H

//////////////////////////////////////////////////////////////////////////////
//                                                                          //
// cppjit::cpyrt::CPPExceptionInstance                                      //
//                                                                          //
// Python-side proxy, encapsulaties a C++ exception object.                 //
//                                                                          //
//////////////////////////////////////////////////////////////////////////////

#include "CommonDefs.h"
#include "cpyrt.h"

namespace cppjit::cpyrt {

//- exception object proxy type -----------------------------------------------
CPYRT_IMPORT PyTypeObject* CPPExcInstance_Type;

// A CPPExcInstance pointer is the Python exception object itself; its data is
// kept in the type data block of CPPExcInstance_Type, see TypeDataOffset.
class CPPExcInstance {
public:
  struct Data {
    PyObject* fCppInstance;
    PyObject* fTopMessage;
  };

  static Data* GetData(const CPPExcInstance* self) {
    return (Data*)sDataOffset.Get(self, CPPExcInstance_Type);
  }

  PyObject*& fCppInstance() const { return GetData(this)->fCppInstance; }
  PyObject*& fTopMessage() const { return GetData(this)->fTopMessage; }

private:
  CPPExcInstance() = delete;
  inline static TypeDataOffset sDataOffset;
};

template <typename T> inline bool CPPExcInstance_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, CPPExcInstance_Type);
}

template <typename T> inline bool CPPExcInstance_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == CPPExcInstance_Type;
}

//- type initialization (at module load) --------------------------------------
bool CPPExcInstance_InitType(PyObject* module);

} // namespace cppjit::cpyrt

#endif // !CPYRT_CPPEXCINSTANCE_H
