// Bindings
#include "cpyrt.h"

using namespace cppjit;
#include "CPPInstance.h"
#include "Converters.h"
#include "CustomPyTypes.h"
#include "ProxyWrappers.h"
#include "PyStrings.h"
#include "Utility.h"

namespace cppjit::cpyrt {

//- custom type representing typedef to pointer of class ---------------------
static PyObject* tptc_call(typedefpointertoclassobject* self, PyObject* args,
                           PyObject* /* kwds */) {
  long long addr = 0;
  if (!PyArg_ParseTuple(args, const_cast<char*>("|L"), &addr))
    return nullptr;
  return BindCppObjectNoCast(interop::TCppObject_t((void*)addr),
                             self->fCppType());
}

//-----------------------------------------------------------------------------
static PyObject* tptc_getcppname(typedefpointertoclassobject* self, void*) {
  return PyUnicode_FromString(
      (interop::GetScopedFinalName(self->fCppType()) + "*").c_str());
}

//-----------------------------------------------------------------------------
static PyObject* tptc_name(typedefpointertoclassobject* self, void*) {
  PyObject* pyclass = cpyrt::GetScopeProxy(self->fCppType());
  if (pyclass) {
    PyObject* pyname = PyObject_GetAttr(pyclass, PyStrings::gName);
    Py_DECREF(pyclass);
    return pyname;
  }

  return PyUnicode_FromString("<unknown>*");
}

//-----------------------------------------------------------------------------
static PyGetSetDef tptc_getset[] = {
    {"__name__", (getter)tptc_name, nullptr, nullptr, nullptr},
    {"__cpp_name__", (getter)tptc_getcppname, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr}};

PyTypeObject* TypedefPointerToClass_Type = nullptr;

static PyType_Slot tptc_slots[] = {
    {Py_tp_call, (void*)tptc_call},
    {Py_tp_getattro, (void*)PyObject_GenericGetAttr},
    {Py_tp_setattro, (void*)PyObject_GenericSetAttr},
    {Py_tp_getset, (void*)tptc_getset},
    {0, nullptr}};

static PyType_Spec tptc_spec = {
    "cppjit.TypedefPointerToClass",
    -(int)sizeof(typedefpointertoclassobject::Data), 0,
    Py_TPFLAGS_DEFAULT | Py_TPFLAGS_IMMUTABLETYPE, tptc_slots};

//= cpyrt custom iterator for performance =================================
static void indexiter_dealloc(indexiterobject* ii) {
  PyTypeObject* tp = Py_TYPE((PyObject*)ii);
  PyObject_GC_UnTrack(ii);
  Py_XDECREF(ii->ii_container());
  PyObject_GC_Del(ii);
  Py_DECREF(tp);
}

static int indexiter_traverse(indexiterobject* ii, visitproc visit, void* arg) {
  Py_VISIT(Py_TYPE((PyObject*)ii));
  Py_VISIT(ii->ii_container());
  return 0;
}

static PyObject* indexiter_iternext(indexiterobject* ii) {
  if (ii->ii_pos() >= ii->ii_len())
    return nullptr;

  PyObject* pyindex = PyLong_FromSsize_t(ii->ii_pos());
  PyObject* result = PyObject_CallMethodOneArg((PyObject*)ii->ii_container(),
                                               PyStrings::gGetItem, pyindex);
  Py_DECREF(pyindex);

  ii->ii_pos() += 1;
  return result;
}

PyTypeObject* IndexIter_Type = nullptr;

static PyType_Slot indexiter_slots[] = {
    {Py_tp_dealloc, (void*)indexiter_dealloc},
    {Py_tp_traverse, (void*)indexiter_traverse},
    {Py_tp_iter, (void*)PyObject_SelfIter},
    {Py_tp_iternext, (void*)indexiter_iternext},
    {0, nullptr}};

static PyType_Spec indexiter_spec = {
    "cppjit.indexiter", -(int)sizeof(indexiterobject::Data), 0,
    Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_BASETYPE |
        Py_TPFLAGS_IMMUTABLETYPE,
    indexiter_slots};

static void vectoriter_dealloc(vectoriterobject* vi) {
  if (vi->vi_converter() && vi->vi_converter()->HasState())
    delete vi->vi_converter();
  indexiter_dealloc(vi);
}

static PyObject* vectoriter_iternext(vectoriterobject* vi) {
  if (vi->ii_pos() >= vi->ii_len())
    return nullptr;

  PyObject* result = nullptr;

  if (vi->vi_data() && vi->vi_converter()) {
    void* location =
        (void*)((ptrdiff_t)vi->vi_data() + vi->vi_stride() * vi->ii_pos());
    result = vi->vi_converter()->FromMemory(location);
  } else if (vi->vi_data() && vi->vi_klass()) {
    // The CPPInstance::kNoMemReg by-passes the memory regulator; the assumption
    // here is that objects in vectors are simple and thus do not need to
    // maintain object identity (or at least not during the loop anyway). This
    // gains 2x in performance.
    interop::TCppObject_t cppobj(
        (void*)((ptrdiff_t)vi->vi_data() + vi->vi_stride() * vi->ii_pos()));
    if (vi->vi_flags() & vectoriterobject::kIsPolymorphic)
      result = cpyrt::BindCppObject(*(void**)cppobj.data, vi->vi_klass(),
                                    cpyrt::CPPInstance::kNoMemReg);
    else
      result = cpyrt::BindCppObjectNoCast(cppobj, vi->vi_klass(),
                                          cpyrt::CPPInstance::kNoMemReg);
    if ((vi->vi_flags() & vectoriterobject::kNeedLifeLine) && result)
      PyObject_SetAttr(result, PyStrings::gLifeLine, vi->ii_container());
  } else {
    PyObject* pyindex = PyLong_FromSsize_t(vi->ii_pos());
    result = PyObject_CallMethodOneArg((PyObject*)vi->ii_container(),
                                       PyStrings::gGetNoCheck, pyindex);
    Py_DECREF(pyindex);
  }

  vi->ii_pos() += 1;
  return result;
}

PyTypeObject* VectorIter_Type = nullptr;

static PyType_Slot vectoriter_slots[] = {
    {Py_tp_dealloc, (void*)vectoriter_dealloc},
    {Py_tp_traverse, (void*)indexiter_traverse},
    {Py_tp_iter, (void*)PyObject_SelfIter},
    {Py_tp_iternext, (void*)vectoriter_iternext},
    {0, nullptr}};

static PyType_Spec vectoriter_spec = {
    "cppjit.vectoriter", -(int)sizeof(vectoriterobject::Data), 0,
    Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_IMMUTABLETYPE,
    vectoriter_slots};

//----------------------------------------------------------------------------
bool CustomPyTypes_InitTypes(PyObject* module) {
  TypedefPointerToClass_Type = Utility::CreateType(module, &tptc_spec);
  if (!TypedefPointerToClass_Type)
    return false;

  IndexIter_Type = Utility::CreateType(module, &indexiter_spec);
  if (!IndexIter_Type)
    return false;

  VectorIter_Type =
      Utility::CreateType(module, &vectoriter_spec, IndexIter_Type);
  return VectorIter_Type != nullptr;
}

} // namespace cppjit::cpyrt
