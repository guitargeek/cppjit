#ifndef CPYRT_CPPSCOPE_H
#define CPYRT_CPPSCOPE_H

#include "cppjit_interop.h"
#include "cpyrt.h"
#include <unordered_map>

// Standard
#include <map>
#include <vector>

namespace cppjit::cpyrt {

/** Type object to hold class reference (this is only semantically a
   presentation of CPPScope instances, not in a C++ sense)
      @author  WLAV
      @date    07/06/2017
      @version 2.0
 */

typedef std::unordered_map<interop::TCppObject_t, PyObject*> CppToPyMap_t;
namespace Utility {
struct PyOperators;
}

//- metatype type and type verification --------------------------------------
extern PyTypeObject* CPPScope_Type;

// A CPPScope pointer is the type object (the Python class) itself; its data is
// kept in the type data block of CPPScope_Type, see TypeDataOffset.
class CPPScope {
public:
  enum EFlags {
    kNone = 0x0,
    kIsMeta = 0x0001,
    kIsNamespace = 0x0002,
    kIsException = 0x0004,
    kIsSmart = 0x0008,
    kIsPython = 0x0010,
    kIsMultiCross = 0x0020,
    kIsInComplete = 0x0040,
    kActiveImplicitCall = 0x0080,
    kNoOSInsertion = 0x0100,
    kGblOSInsertion = 0x0200,
    kNoPrettyPrint = 0x0400,
    kIsBuilding = 0x0800 // dictionary is being filled, no lazy lookups
  };

  union Imp_t {
    CppToPyMap_t* fCppObjects;      // classes only
    std::vector<PyObject*>* fUsing; // namespaces only
  };

  struct Data {
    interop::TCppScope_t fCppType;
    uint32_t fFlags;
    Imp_t fImp;
    Utility::PyOperators* fOperators;
    char* fModuleName;

    // smart pointer classes only (kIsSmart)
    interop::TCppScope_t fUnderlyingType;
    interop::TCppMethod_t fDereferencer;
  };

  static Data* GetData(const CPPScope* self) {
    return (Data*)sDataOffset.Get(self, CPPScope_Type);
  }

public:
  interop::TCppScope_t& fCppType() const { return GetData(this)->fCppType; }
  uint32_t& fFlags() const { return GetData(this)->fFlags; }
  Imp_t& fImp() const { return GetData(this)->fImp; }
  Utility::PyOperators*& fOperators() const {
    return GetData(this)->fOperators;
  }
  char*& fModuleName() const { return GetData(this)->fModuleName; }

private:
  CPPScope() = delete;
  inline static TypeDataOffset sDataOffset;
};

typedef CPPScope CPPClass;

class CPPSmartClass : public CPPClass {
public:
  interop::TCppScope_t& fUnderlyingType() const {
    return GetData(this)->fUnderlyingType;
  }
  interop::TCppMethod_t& fDereferencer() const {
    return GetData(this)->fDereferencer;
  }
};

template <typename T> inline bool CPPScope_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, CPPScope_Type);
}

template <typename T> inline bool CPPScope_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == CPPScope_Type;
}

//- type initialization (at module load) --------------------------------------
bool CPPScope_InitType(PyObject* module);
bool CPPScope_InstallNew();

//- creation -----------------------------------------------------------------
inline CPPScope* CPPScopeMeta_New(interop::TCppScope_t klass, PyObject* args) {
  // Create and initialize a new scope meta class
  CPPScope* pymeta = (CPPScope*)GetSlot<newfunc>(&PyType_Type, Py_tp_new)(
      CPPScope_Type, args, nullptr);
  if (!pymeta)
    return pymeta;

  // set the klass id, for instances and Python-side derived classes to pick up
  pymeta->fCppType() = klass;
  pymeta->fFlags() = CPPScope::kIsMeta;
  pymeta->fImp().fCppObjects = nullptr;
  pymeta->fOperators() = nullptr;
  pymeta->fModuleName() = nullptr;

  return pymeta;
}

} // namespace cppjit::cpyrt

#endif // !CPYRT_CPPSCOPE_H
