#ifndef CPYRT_CPYRT_H
#define CPYRT_CPYRT_H

#ifdef _WIN32
// Disable warning C4275: non dll-interface class
#pragma warning(disable : 4275)
// Disable warning C4251: needs to have dll-interface to be used by clients
#pragma warning(disable : 4251)
// Disable warning C4800: 'int' : forcing value to bool
#pragma warning(disable : 4800)
// Avoid that pyconfig.h decides using a #pragma what library python library to
// use
// #define MS_NO_COREDLL 1
#endif

// to prevent problems with fpos_t and redefinition warnings
#if defined(linux)

#include <stdio.h>

#ifdef _POSIX_C_SOURCE
#undef _POSIX_C_SOURCE
#endif

#ifdef _FILE_OFFSET_BITS
#undef _FILE_OFFSET_BITS
#endif

#ifdef _XOPEN_SOURCE
#undef _XOPEN_SOURCE
#endif

#endif // linux

#define PY_SSIZE_T_CLEAN
#include "Python.h"
#include <sys/types.h>

#include <string>

namespace cppjit::cpyrt {
typedef Py_ssize_t dim_t;
} // namespace cppjit::cpyrt

// like PyUnicode_AsUTF8AndSize, but also accepts bytes
static inline const char* cpyrt_PyText_AsStringAndSize(PyObject* pystr,
                                                       Py_ssize_t* size) {
  const char* cstr = PyUnicode_AsUTF8AndSize(pystr, size);
  if (!cstr && PyBytes_CheckExact(pystr)) {
    PyErr_Clear();
    PyBytes_AsStringAndSize(pystr, (char**)&cstr, size);
  }
  return cstr;
}

#ifdef R__MACOSX
#if SIZEOF_SIZE_T == SIZEOF_INT
#if defined(MAC_OS_X_VERSION_10_4)
#define PY_SSIZE_T_FORMAT "%ld"
#else
#define PY_SSIZE_T_FORMAT "%d"
#endif
#elif SIZEOF_SIZE_T == SIZEOF_LONG
#define PY_SSIZE_T_FORMAT "%ld"
#endif
#else
#define PY_SSIZE_T_FORMAT "%zd"
#endif

#ifndef Py_RETURN_NONE
#define Py_RETURN_NONE return Py_INCREF(Py_None), Py_None
#endif

#ifndef Py_RETURN_TRUE
#define Py_RETURN_TRUE return Py_INCREF(Py_True), Py_True
#endif

#ifndef Py_RETURN_FALSE
#define Py_RETURN_FALSE return Py_INCREF(Py_False), Py_False
#endif

// vector call support
typedef PyObject* const* cpyrt_PyArgs_t;
static inline PyObject* cpyrt_PyArgs_GET_ITEM(cpyrt_PyArgs_t args,
                                              Py_ssize_t i) {
  return args[i];
}
static inline PyObject* cpyrt_PyArgs_SET_ITEM(cpyrt_PyArgs_t args, Py_ssize_t i,
                                              PyObject* item) {
  return ((PyObject**)args)[i] = item;
}
static inline Py_ssize_t cpyrt_PyArgs_GET_SIZE(cpyrt_PyArgs_t, size_t nargsf) {
  return PyVectorcall_NARGS(nargsf);
}
static inline cpyrt_PyArgs_t cpyrt_PyArgs_New(Py_ssize_t N) {
  return (cpyrt_PyArgs_t)PyMem_Malloc(N * sizeof(PyObject*));
}
static inline void cpyrt_PyArgs_DEL(cpyrt_PyArgs_t args) {
  PyMem_Free((void*)args);
}
#define cpyrt_PyObject_Call PyObject_Vectorcall
inline PyObject* cpyrt_tp_call(PyObject* cb, cpyrt_PyArgs_t args, size_t nargsf,
                               PyObject* kwds) {
#ifdef Py_LIMITED_API
  // the vectorcall offset is not accessible in the stable ABI
  return PyObject_Vectorcall(cb, args, nargsf, kwds);
#else
  Py_ssize_t offset = Py_TYPE(cb)->tp_vectorcall_offset;
  vectorcallfunc func = *(vectorcallfunc*)(((char*)cb) + offset);
  return func(cb, args, nargsf, kwds);
#endif
}

#ifndef Py_TPFLAGS_HAVE_VECTORCALL
#define Py_TPFLAGS_HAVE_VECTORCALL _Py_TPFLAGS_HAVE_VECTORCALL
#endif

// weakref forced strong reference
#if PY_VERSION_HEX < 0x30d0000
static inline PyObject* cpyrt_GetWeakRef(PyObject* ref) {
  PyObject* pyobject = PyWeakref_GetObject(ref);
  if (!pyobject || pyobject == Py_None)
    return nullptr;
  Py_INCREF(pyobject);
  return pyobject;
}
#else
static inline PyObject* cpyrt_GetWeakRef(PyObject* ref) {
  PyObject* pyobject = nullptr;
  if (PyWeakref_GetRef(ref, &pyobject) != -1)
    return pyobject;
  return nullptr;
}
#endif

// C++ version of the cppjit API
#include "cppjit_interop.h"

// export macros for our own API
#include "cpyrt/CommonDefs.h"

// --- reusable PyTypeObject initializer tail -------------------------------
// Members appended to PyTypeObject in newer CPython releases. Every cpyrt
// type leaves all of these zero/null-initialized, so they share one tail.
// To support a future Python version, add one block below and one line to
// CPYRT_PYTYPE_TAIL.

#if PY_VERSION_HEX >= 0x030c0000
#define CPYRT_TP_WATCHED , 0 /* tp_watched      (>= 3.12) */
#else
#define CPYRT_TP_WATCHED
#endif

#if PY_VERSION_HEX >= 0x030d0000
#define CPYRT_TP_VERSIONS_USED , 0 /* tp_versions_used(>= 3.13) */
#else
#define CPYRT_TP_VERSIONS_USED
#endif

#if PY_VERSION_HEX >= 0x030f0000
#define CPYRT_TP_ITERITEM , nullptr /* _tp_iteritem    (>= 3.15) */
#else
#define CPYRT_TP_ITERITEM
#endif

#define CPYRT_PYTYPE_TAIL                                                      \
  CPYRT_TP_WATCHED                                                             \
  CPYRT_TP_VERSIONS_USED                                                       \
  CPYRT_TP_ITERITEM

// --- stable ABI support ----------------------------------------------------
// cpyrt builds against the full C API, and against the limited API to target
// the free-threading stable ABI (abi3t, Py_TARGET_ABI3T). The limited API
// lacks the unchecked accessor macros; map them onto their checked function
// equivalents so that both builds share one code base.
#ifdef Py_LIMITED_API
#define PyTuple_GET_ITEM(op, i) PyTuple_GetItem(op, i)
#define PyTuple_GET_SIZE(op) PyTuple_Size(op)
#define PyTuple_SET_ITEM(op, i, v) PyTuple_SetItem(op, i, v)
#define PyList_GET_ITEM(op, i) PyList_GetItem(op, i)
#define PyList_GET_SIZE(op) PyList_Size(op)
#define PyList_SET_ITEM(op, i, v) PyList_SetItem(op, i, v)
#define PyBytes_AS_STRING(op) PyBytes_AsString(op)
#define PyBytes_GET_SIZE(op) PyBytes_Size(op)
#define PyByteArray_AS_STRING(op) PyByteArray_AsString(op)
#define PyByteArray_GET_SIZE(op) PyByteArray_Size(op)
#define PyUnicode_GET_LENGTH(op) PyUnicode_GetLength(op)
#define PyUnicode_AsUTF8(op) PyUnicode_AsUTF8AndSize(op, nullptr)
#define PyObject_CallMethodNoArgs(obj, name)                                   \
  PyObject_CallMethodObjArgs(obj, name, nullptr)
#define PyObject_CallMethodOneArg(obj, name, arg)                              \
  PyObject_CallMethodObjArgs(obj, name, arg, nullptr)

// The full API casts the arguments of these to PyObject*, the limited API does
// not; the cpyrt object classes (CPPInstance etc.) and types are PyObjects.
#include <type_traits>
template <
    typename T,
    std::enable_if_t<!std::is_same_v<std::remove_cv_t<T>, PyObject>, int> = 0>
inline PyTypeObject* Py_TYPE(T* ob) {
  return Py_TYPE((PyObject*)ob);
}
template <
    typename T,
    std::enable_if_t<!std::is_same_v<std::remove_cv_t<T>, PyObject>, int> = 0>
inline void Py_INCREF(T* ob) {
  Py_INCREF((PyObject*)ob);
}
template <
    typename T,
    std::enable_if_t<!std::is_same_v<std::remove_cv_t<T>, PyObject>, int> = 0>
inline void Py_XINCREF(T* ob) {
  Py_XINCREF((PyObject*)ob);
}
template <
    typename T,
    std::enable_if_t<!std::is_same_v<std::remove_cv_t<T>, PyObject>, int> = 0>
inline void Py_XDECREF(T* ob) {
  Py_XDECREF((PyObject*)ob);
}
#endif

#ifdef Py_LIMITED_API
// Py_complex is not part of the limited API
typedef struct {
  double real;
  double imag;
} Py_complex;

static inline Py_complex PyComplex_AsCComplex(PyObject* op) {
  // on failure, real is -1.0 with an exception set
  Py_complex c;
  c.real = PyComplex_RealAsDouble(op);
  c.imag =
      (c.real == -1.0 && PyErr_Occurred()) ? 0. : PyComplex_ImagAsDouble(op);
  return c;
}
#endif

#ifdef Py_LIMITED_API
// PyObject_LengthHint is not part of the limited API; use operator.length_hint
static inline Py_ssize_t PyObject_LengthHint(PyObject* o,
                                             Py_ssize_t defaultvalue) {
  static PyObject* length_hint = [] {
    PyObject* op = PyImport_ImportModule("operator");
    PyObject* func = op ? PyObject_GetAttrString(op, "length_hint") : nullptr;
    Py_XDECREF(op);
    return func; // reference kept
  }();
  if (!length_hint)
    return -1;
  PyObject* res = PyObject_CallFunction(length_hint, "On", o, defaultvalue);
  if (!res)
    return -1;
  Py_ssize_t hint = PyLong_AsSsize_t(res);
  Py_DECREF(res);
  return hint;
}
#endif

// Py_HashPointer is not part of the limited API; same algorithm
static inline Py_hash_t cpyrt_HashPointer(const void* ptr) {
  size_t y = (size_t)ptr;
  // bottom 3 or 4 bits are likely to be 0; rotate y by 4 to avoid collisions
  y = (y >> 4) | (y << (8 * sizeof(void*) - 4));
  Py_hash_t x = (Py_hash_t)y;
  return x == -1 ? -2 : x;
}

#include <atomic>

namespace cppjit::cpyrt {

// Type slots, through the accessor that works for static and heap types
// alike; PyTypeObject is opaque in the limited API.
template <typename F> inline F GetSlot(PyTypeObject* type, int slot) {
  return (F)PyType_GetSlot(type, slot);
}

// The slots of the builtin 'type', used by the cpyrt meta class to defer to
// the default behavior.
inline PyObject* PyType_GetAttro(PyObject* pyclass, PyObject* pyname) {
  static getattrofunc func =
      GetSlot<getattrofunc>(&PyType_Type, Py_tp_getattro);
  return func(pyclass, pyname);
}

inline int PyType_SetAttro(PyObject* pyclass, PyObject* pyname,
                           PyObject* pyval) {
  static setattrofunc func =
      GetSlot<setattrofunc>(&PyType_Type, Py_tp_setattro);
  return func(pyclass, pyname, pyval);
}

// Name of a type, for diagnostics.
std::string GetTypeName(PyTypeObject* type);

// Instance data of the cpyrt extension types. These are heap types with a
// negative basicsize (PEP 697): each keeps its own state in a block that
// follows the layout of its base, which is opaque in the stable ABI. The
// offset of that block is the same for all instances of the type and of its
// subtypes, so it is looked up once, from the first instance seen.
class TypeDataOffset {
public:
  void* Get(const void* self, PyTypeObject* type) {
    Py_ssize_t offset = fOffset.load(std::memory_order_relaxed);
    if (offset < 0) {
      offset = (char*)PyObject_GetTypeData((PyObject*)self, type) - (char*)self;
      fOffset.store(offset, std::memory_order_relaxed);
    }
    return (char*)self + offset;
  }

private:
  std::atomic<Py_ssize_t> fOffset{-1};
};

// Create a new instance of an extension type through its tp_new.
inline PyObject* NewInstance(PyTypeObject* type) {
  return GetSlot<newfunc>(type, Py_tp_new)(type, nullptr, nullptr);
}

} // namespace cppjit::cpyrt
// --------------------------------------------------------------------------

#endif // !CPYRT_CPYRT_H
