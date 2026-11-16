#ifndef CPYRT_CPPOVERLOAD_H
#define CPYRT_CPPOVERLOAD_H

// Bindings
#include "PyCallable.h"
#include "Utility.h"

// Standard
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace cppjit::cpyrt {

// signature hashes are also used by TemplateProxy
inline uint64_t HashSignature(cpyrt_PyArgs_t args, size_t nargsf) {
  // Build a hash from the types of the given python function arguments.
  uint64_t hash = 0;

  Py_ssize_t nargs = cpyrt_PyArgs_GET_SIZE(args, nargsf);
  for (Py_ssize_t i = 0; i < nargs; ++i) {
    // TODO: hashing in the ref-count is for moves; resolve this together with
    // the improved overloads for implicit conversions
    PyObject* pyobj = cpyrt_PyArgs_GET_ITEM(args, i);
    hash += (uint64_t)Py_TYPE(pyobj);
    hash += (uint64_t)(Utility::IsTemporary(pyobj) ? 1 : 0);
    hash += (hash << 10);
    hash ^= (hash >> 6);
  }

  hash += (hash << 3);
  hash ^= (hash >> 11);
  hash += (hash << 15);

  return hash;
}

//- method proxy type ---------------------------------------------------------
CPYRT_IMPORT PyTypeObject* CPPOverload_Type;

// A CPPOverload pointer is the Python object itself; its data is kept in the
// type data block of CPPOverload_Type, see TypeDataOffset.
class CPPOverload {
public:
  typedef std::vector<std::pair<uint64_t, PyCallable*>> DispatchMap_t;
  typedef std::vector<PyCallable*> Methods_t;

  struct MethodInfo_t {
    MethodInfo_t() : fDoc(nullptr), fFlags(CallContext::kNone) {
      fRefCount = new int(1);
    }
    ~MethodInfo_t();

    std::string fName;
    CPPOverload::DispatchMap_t fDispatchMap;
    CPPOverload::Methods_t fMethods;
    PyObject* fDoc;
    uint32_t fFlags;

    int* fRefCount;

  private:
    MethodInfo_t(const MethodInfo_t&) = delete;
    MethodInfo_t& operator=(const MethodInfo_t&) = delete;
  };

public:
  void Set(const std::string& name, std::vector<PyCallable*>& methods);
  void AdoptMethod(PyCallable* pc);
  void MergeOverload(CPPOverload* meth);

  const std::string& GetName() const { return fMethodInfo()->fName; }
  bool HasMethods() const { return !fMethodInfo()->fMethods.empty(); }

  // find a method based on the provided signature
  PyObject* FindOverload(const std::string& signature, int want_const = -1);
  PyObject* FindOverload(PyObject* args_tuple, int want_const = -1);

public:
  struct Data {
    CPPInstance* fSelf;
    MethodInfo_t* fMethodInfo;
    uint32_t fFlags;
    vectorcallfunc fVectorCall;
  };

  static Data* GetData(const CPPOverload* self) {
    return (Data*)sDataOffset.Get(self, CPPOverload_Type);
  }

  CPPInstance*& fSelf() const { return GetData(this)->fSelf; }
  MethodInfo_t*& fMethodInfo() const { return GetData(this)->fMethodInfo; }
  uint32_t& fFlags() const { return GetData(this)->fFlags; }
  vectorcallfunc& fVectorCall() const { return GetData(this)->fVectorCall; }

private:
  CPPOverload() = delete;
  inline static TypeDataOffset sDataOffset;
};

//- method proxy type verification --------------------------------------------
template <typename T> inline bool CPPOverload_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, CPPOverload_Type);
}

template <typename T> inline bool CPPOverload_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == CPPOverload_Type;
}

//- type initialization (at module load) --------------------------------------
bool CPPOverload_InitType(PyObject* module);

//- creation -----------------------------------------------------------------
inline CPPOverload* CPPOverload_New(const std::string& name,
                                    std::vector<PyCallable*>& methods) {
  // Create and initialize a new method proxy from the overloads.
  CPPOverload* pymeth = (CPPOverload*)NewInstance(CPPOverload_Type);
  pymeth->Set(name, methods);
  return pymeth;
}

inline CPPOverload* CPPOverload_New(const std::string& name,
                                    PyCallable* method) {
  // Create and initialize a new method proxy from the method.
  std::vector<PyCallable*> p;
  p.push_back(method);
  return CPPOverload_New(name, p);
}

} // namespace cppjit::cpyrt

#endif // !CPYRT_CPPOVERLOAD_H
