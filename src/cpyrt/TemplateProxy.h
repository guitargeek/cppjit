#ifndef CPYRT_TEMPLATEPROXY_H
#define CPYRT_TEMPLATEPROXY_H

// Bindings
#include "CPPScope.h"
#include "Utility.h"

// Standard
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace cppjit::cpyrt {

class PyCallable;
class CPPOverload;

/** Template proxy object to return functions and methods
 */

typedef std::pair<uint64_t, CPPOverload*> TP_DispatchEntry_t;
typedef std::unordered_map<std::string, std::vector<TP_DispatchEntry_t>>
    TP_DispatchMap_t;

class TemplateInfo {
public:
  TemplateInfo();
  TemplateInfo(const TemplateInfo&) = delete;
  TemplateInfo& operator=(const TemplateInfo&) = delete;
  ~TemplateInfo();

public:
  std::string fCppName;
  PyObject* fPyClass;
  CPPOverload* fNonTemplated; // holder for non-template overloads
  CPPOverload* fTemplated;    // holder for templated overloads
  CPPOverload* fLowPriority;  // low priority overloads such as void*/void**

  TP_DispatchMap_t fDispatchMap;
  PyObject* fDoc;
};

typedef std::shared_ptr<TemplateInfo> TP_TInfo_t;

//- template proxy type -------------------------------------------------------
extern PyTypeObject* TemplateProxy_Type;

// A TemplateProxy pointer is the Python object itself; its data is kept in the
// type data block of TemplateProxy_Type, see TypeDataOffset.
class TemplateProxy {
private:
  friend TemplateProxy* TemplateProxy_New(const std::string& cppname,
                                          const std::string& pyname,
                                          PyObject* pyclass);
  void Set(const std::string& cppname, const std::string& pyname,
           PyObject* pyclass);

public:
  struct Data {
    PyObject* fSelf;
    PyObject* fTemplateArgs;
    PyObject* fWeakrefList;
    vectorcallfunc fVectorCall;
    TP_TInfo_t fTI;
  };

  static Data* GetData(const TemplateProxy* self) {
    return (Data*)sDataOffset.Get(self, TemplateProxy_Type);
  }

  PyObject*& fSelf() const { return GetData(this)->fSelf; }
  PyObject*& fTemplateArgs() const { return GetData(this)->fTemplateArgs; }
  vectorcallfunc& fVectorCall() const { return GetData(this)->fVectorCall; }
  TP_TInfo_t& fTI() const { return GetData(this)->fTI; }

public:
  void MergeOverload(CPPOverload* mp);
  void AdoptMethod(PyCallable* pc);
  void AdoptTemplate(PyCallable* pc);
  PyObject* Instantiate(const std::string& fname, cpyrt_PyArgs_t tmplArgs,
                        size_t nargsf, Utility::ArgPreference,
                        int* pcnt = nullptr);

private: // private, as the python C-API will handle creation
  TemplateProxy() = delete;
  inline static TypeDataOffset sDataOffset;
};

//- template proxy type verification ------------------------------------------
template <typename T> inline bool TemplateProxy_Check(T* object) {
  return object && PyObject_TypeCheck((PyObject*)object, TemplateProxy_Type);
}

template <typename T> inline bool TemplateProxy_CheckExact(T* object) {
  return object && Py_TYPE((PyObject*)object) == TemplateProxy_Type;
}

//- type initialization (at module load) --------------------------------------
bool TemplateProxy_InitType(PyObject* module);

//- creation -----------------------------------------------------------------
inline TemplateProxy* TemplateProxy_New(const std::string& cppname,
                                        const std::string& pyname,
                                        PyObject* pyclass) {
  // Create and initialize a new template method proxy for the class.
  if (!CPPScope_Check(pyclass))
    return nullptr;

  TemplateProxy* pytmpl = (TemplateProxy*)NewInstance(TemplateProxy_Type);
  pytmpl->Set(cppname, pyname, pyclass);
  return pytmpl;
}

} // namespace cppjit::cpyrt

#endif // !CPYRT_TEMPLATEPROXY_H
