#ifndef CPYRT_CPPINSTANCE_H
#define CPYRT_CPPINSTANCE_H

//////////////////////////////////////////////////////////////////////////////
//                                                                          //
// cppjit::cpyrt::CPPInstance                                               //
//                                                                          //
// Python-side proxy, encapsulaties a C++ object.                           //
//                                                                          //
//////////////////////////////////////////////////////////////////////////////

// Bindings
#include "CPPScope.h"
#include "CallContext.h" // for Parameter
#include "CommonDefs.h"
#include "cppjit_interop.h"

// Standard
#include <utility>
#include <vector>

namespace cppjit::cpyrt {

typedef std::vector<std::pair<ptrdiff_t, PyObject*>> CI_DatamemberCache_t;

//- object proxy type ---------------------------------------------------------
CPYRT_IMPORT PyTypeObject* CPPInstance_Type;

// A CPPInstance pointer is the Python object itself; its data is kept in the
// type data block of CPPInstance_Type, see TypeDataOffset.
class CPPInstance {
public:
  enum EFlags {
    kDefault = 0x0000,
    kNoWrapConv = 0x0001,   // use type as-is (eg. no smart ptr wrap)
    kIsOwner = 0x0002,      // Python instance owns C++ object/memory
    kIsExtended = 0x0004,   // has extended data
    kIsValue = 0x0008,      // was created from a by-value return
    kIsReference = 0x0010,  // represents one indirection
    kIsArray = 0x0020,      // represents an array of objects
    kIsSmartPtr = 0x0040,   // is or embeds a smart pointer
    kIsPtrPtr = 0x0080,     // represents two indirections
    kIsRValue = 0x0100,     // can be used as an r-value
    kIsLValue = 0x0200,     // can be used as an l-value
    kNoMemReg = 0x0400,     // do not register with memory regulator
    kIsRegulated = 0x0800,  // is registered with memory regulator
    kIsActual = 0x1000,     // has been downcasted to actual type
    kHasLifeLine = 0x2000,  // has a life line set
    kIsArrayAlloc = 0x4000, // represents a heap allocated array of objects
    kIsNoConstruct =
        0x8000, // represents constructor is not called in the allocation
    kIsMalloc = 0x10000, // is allocated with malloc
  };

public:
  struct Data {
    void* fObject;
    uint32_t fFlags;
  };

  static Data* GetData(const CPPInstance* self) {
    return (Data*)sDataOffset.Get(self, CPPInstance_Type);
  }

  void*& fObject() const { return GetData(this)->fObject; }
  uint32_t& fFlags() const { return GetData(this)->fFlags; }

public:
  // construction (never done directly)
  CPPInstance() = delete;

  void Set(void* address, EFlags flags = kDefault);
  CPPInstance* Copy(void* cppinst, PyTypeObject* target = nullptr);

  // state checking
  bool IsExtended() const { return fFlags() & kIsExtended; }
  bool IsSmart() const { return fFlags() & kIsSmartPtr; }

  // access to C++ pointer and type
  void* GetObject();
  void*& GetObjectRaw() {
    return IsExtended() ? *(void**)fObject() : fObject();
  }
  interop::TCppScope_t ObjectIsA(bool check_smart = true) const;

  // memory management: ownership of the underlying C++ object
  void PythonOwns();
  void CppOwns();

  // data member cache
  CI_DatamemberCache_t& GetDatamemberCache();

  // smart pointer management
  void SetSmart(PyObject* smart_type);
  void* GetSmartObject() { return GetObjectRaw(); }
  interop::TCppScope_t GetSmartIsA() const;
  interop::TCppScope_t GetSmartUnderlyingType() const;

  // cross-inheritance dispatch
  void SetDispatchPtr(void*);

  // redefine pointer to object as fixed-size array
  void CastToArray(Py_ssize_t sz);
  Py_ssize_t ArrayLength();

  // implementation of the __reduce__ method: doesn't wrap any function by
  // default but can be re-assigned by libraries that add C++ object
  // serialization support, like ROOT
  static PyCFunction& ReduceMethod();

private:
  void CreateExtension();
  void* GetExtendedObject();

  inline static TypeDataOffset sDataOffset;
};

//- public methods -----------------------------------------------------------
inline void CPPInstance::Set(void* address, EFlags flags) {
  // Initialize the proxy with the pointer value 'address.'
  if (flags != kDefault)
    fFlags() = flags;
  GetObjectRaw() = address;
}

//----------------------------------------------------------------------------
inline void* CPPInstance::GetObject() {
  // Retrieve a pointer to the held C++ object.
  if (!IsExtended()) {
    if (fObject() && (fFlags() & kIsReference))
      return *(reinterpret_cast<void**>(fObject()));
    else
      return fObject(); // may be null
  } else
    return GetExtendedObject();
}

//----------------------------------------------------------------------------
inline interop::TCppScope_t CPPInstance::ObjectIsA(bool check_smart) const {
  // Retrieve the C++ type identifier (or raw type if smart).
  if (check_smart || !IsSmart())
    return ((CPPClass*)Py_TYPE((PyObject*)this))->fCppType();
  return GetSmartIsA();
}

//- object proxy type verification --------------------------------------------
template <typename T> inline bool CPPInstance_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, CPPInstance_Type);
}

template <typename T> inline bool CPPInstance_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == CPPInstance_Type;
}

//- type initialization (at module load) --------------------------------------
bool CPPInstance_InitType(PyObject* module);

//- helper for memory regulation (no PyTypeObject equiv. member in p2.2) -----
void op_dealloc_nofree(CPPInstance*);

} // namespace cppjit::cpyrt

#endif // !CPYRT_CPPINSTANCE_H
