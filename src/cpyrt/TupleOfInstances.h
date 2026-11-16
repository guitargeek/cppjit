#ifndef CPYRT_TUPLEOFINSTANCES_H
#define CPYRT_TUPLEOFINSTANCES_H

// Bindings
#include "Dimensions.h"

namespace cppjit::cpyrt {

/** Representation of C-style array of instances
      @author  WLAV
      @date    02/10/2014
      @version 1.0
 */

//- custom tuple type that can pass through C-style arrays -------------------
extern PyTypeObject* TupleOfInstances_Type;
extern PyTypeObject* InstanceArrayIter_Type;

template <typename T> inline bool TupleOfInstances_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, TupleOfInstances_Type);
}

template <typename T> inline bool TupleOfInstances_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == TupleOfInstances_Type;
}

//- type initialization (at module load) --------------------------------------
bool TupleOfInstances_InitTypes(PyObject* module);

PyObject* TupleOfInstances_New(interop::TCppObject_t address,
                               interop::TCppScope_t klass, cdims_t dims);

} // namespace cppjit::cpyrt

#endif // !CPYRT_TUPLEOFINSTANCES_H
