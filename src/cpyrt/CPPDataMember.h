#ifndef CPYRT_CPPDATAMEMBER_H
#define CPYRT_CPPDATAMEMBER_H

// Bindings
#include "Converters.h"

// Standard
#include <string>

namespace cppjit::cpyrt {

class CPPInstance;

//- data member proxy type -----------------------------------------------------
extern PyTypeObject* CPPDataMember_Type;

// A CPPDataMember pointer is the Python object itself; its data is kept in the
// type data block of CPPDataMember_Type, see TypeDataOffset.
class CPPDataMember {
public:
  void Set(interop::TCppScope_t scope, interop::TCppScope_t var);
  void Set(interop::TCppScope_t scope, const std::string& name, void* address);

  std::string GetName();
  void* GetAddress(CPPInstance* pyobj /* owner */);

public:
  struct Data {
    intptr_t fOffset;
    long fFlags;
    Converter* fConverter;
    interop::TCppScope_t fScope;
    interop::TCppScope_t fEnclosingScope;
    PyObject* fDescription;
    PyObject* fDoc;

    // TODO: data members should have a unique identifier, just like methods,
    // so that reflection information can be recovered post-initialization
    std::string fFullType;
  };

  static Data* GetData(const CPPDataMember* self) {
    return (Data*)sDataOffset.Get(self, CPPDataMember_Type);
  }

  intptr_t& fOffset() const { return GetData(this)->fOffset; }
  long& fFlags() const { return GetData(this)->fFlags; }
  Converter*& fConverter() const { return GetData(this)->fConverter; }
  interop::TCppScope_t& fScope() const { return GetData(this)->fScope; }
  interop::TCppScope_t& fEnclosingScope() const {
    return GetData(this)->fEnclosingScope;
  }
  PyObject*& fDescription() const { return GetData(this)->fDescription; }
  PyObject*& fDoc() const { return GetData(this)->fDoc; }
  std::string& fFullType() const { return GetData(this)->fFullType; }

private: // private, as the python C-API will handle creation
  CPPDataMember() = delete;
  inline static TypeDataOffset sDataOffset;
};

//- property proxy for C++ data members, type verification ---------------------
template <typename T> inline bool CPPDataMember_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, CPPDataMember_Type);
}

template <typename T> inline bool CPPDataMember_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == CPPDataMember_Type;
}

//- type initialization (at module load) --------------------------------------
bool CPPDataMember_InitType(PyObject* module);

inline CPPDataMember* CPPDataMember_New(interop::TCppScope_t scope,
                                        interop::TCppScope_t var) {
  // Create an initialize a new property descriptor, given the C++ datum.
  CPPDataMember* pyprop = (CPPDataMember*)NewInstance(CPPDataMember_Type);
  pyprop->Set(scope, var);
  return pyprop;
}

inline CPPDataMember* CPPDataMember_NewConstant(interop::TCppScope_t scope,
                                                const std::string& name,
                                                void* address) {
  // Create an initialize a new property descriptor, given the C++ datum.
  CPPDataMember* pyprop = (CPPDataMember*)NewInstance(CPPDataMember_Type);
  pyprop->Set(scope, name, address);
  return pyprop;
}

} // namespace cppjit::cpyrt

#endif // !CPYRT_CPPDATAMEMBER_H
