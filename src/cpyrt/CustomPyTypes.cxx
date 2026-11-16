// Bindings
#include "cpyrt.h"

using namespace cppjit;
#include "CPPInstance.h"
#include "Converters.h"
#include "CustomPyTypes.h"
#include "ProxyWrappers.h"
#include "PyStrings.h"
#include "Utility.h"

// As of Python 3.12, we can't use the PyMethod_GET_FUNCTION and
// PyMethod_GET_SELF macros anymore, as the contain asserts that check if the
// Python type is actually PyMethod_Type. If the Python type is
// CustomInstanceMethod_Type, we need our own macros. Technically they do they
// same, because the actual C++ type of the PyObject is PyMethodObject anyway.
#define CustomInstanceMethod_GET_SELF(meth)                                    \
  reinterpret_cast<PyMethodObject*>(meth)->im_self
#define CustomInstanceMethod_GET_FUNCTION(meth)                                \
  reinterpret_cast<PyMethodObject*>(meth)->im_func
// TODO: this will break functionality
#define CustomInstanceMethod_GET_CLASS(meth) Py_None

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

//= instancemethod object with a more efficient call function ================
static PyMethodObject* free_list;
static int numfree = 0;
#ifndef PyMethod_MAXFREELIST
#define PyMethod_MAXFREELIST 256
#endif

//-----------------------------------------------------------------------------
PyObject* CustomInstanceMethod_New(PyObject* func, PyObject* self, PyObject*) {
  // from instancemethod, but with custom type (at issue is that instancemethod
  // is not meant to be derived from)
  PyMethodObject* im;
  if (!PyCallable_Check(func)) {
    PyErr_Format(PyExc_SystemError, "%s:%d: bad argument to internal function",
                 __FILE__, __LINE__);
    return nullptr;
  }

  im = free_list;
  if (im != nullptr) {
    free_list = (PyMethodObject*)(im->im_self);
    (void)PyObject_INIT(im, &CustomInstanceMethod_Type);
  } else {
    im = PyObject_GC_New(PyMethodObject, &CustomInstanceMethod_Type);
    if (im == nullptr)
      return nullptr;
  }

  im->im_weakreflist = nullptr;
  Py_INCREF(func);
  im->im_func = func;
  Py_XINCREF(self);
  im->im_self = self;
  PyObject_GC_Track(im);
  return (PyObject*)im;
}

//-----------------------------------------------------------------------------
static void im_dealloc(PyMethodObject* im) {
  // from instancemethod, but with custom type (at issue is that instancemethod
  // is not meant to be derived from)
  PyObject_GC_UnTrack(im);

  if (im->im_weakreflist != nullptr)
    PyObject_ClearWeakRefs((PyObject*)im);

  Py_DECREF(im->im_func);
  Py_XDECREF(im->im_self);

  if (numfree < PyMethod_MAXFREELIST) {
    im->im_self = (PyObject*)free_list;
    free_list = im;
    numfree++;
  } else {
    PyObject_GC_Del(im);
  }
}

//-----------------------------------------------------------------------------
static PyObject* im_call(PyObject* meth, PyObject* args, PyObject* kw) {
  // The mapping from a method to a function involves reshuffling of self back
  // into the list of arguments. However, the pythonized methods will then have
  // to undo that shuffling, which is inefficient. This method is the same as
  // the one for the instancemethod object, except for the shuffling.
  PyObject* self = CustomInstanceMethod_GET_SELF(meth);

  if (!self) {
    // unbound methods must be called with an instance of the class (or a
    // derived class) as first argument
    Py_ssize_t argc = PyTuple_GET_SIZE(args);
    PyObject* pyclass = CustomInstanceMethod_GET_CLASS(meth);
    if (1 <= argc &&
        PyObject_IsInstance(PyTuple_GET_ITEM(args, 0), pyclass) == 1) {
      self = PyTuple_GET_ITEM(args, 0);

      PyObject* newArgs = PyTuple_New(argc - 1);
      for (int i = 1; i < argc; ++i) {
        PyObject* v = PyTuple_GET_ITEM(args, i);
        Py_INCREF(v);
        PyTuple_SET_ITEM(newArgs, i - 1, v);
      }

      args = newArgs;

    } else
      return PyMethod_Type.tp_call(meth, args, kw); // will set proper error msg

  } else
    Py_INCREF(args);

  PyCFunctionObject* func =
      (PyCFunctionObject*)CustomInstanceMethod_GET_FUNCTION(meth);

  // the function is globally shared, so set and reset its "self" (ok, b/c of
  // GIL)
  Py_INCREF(self);
  func->m_self = self;
  PyObject* result = PyObject_Call((PyObject*)func, args, kw);
  func->m_self = nullptr;
  Py_DECREF(self);
  Py_DECREF(args);
  return result;
}

//-----------------------------------------------------------------------------
static PyObject* im_descr_get(PyObject* meth, PyObject* obj,
                              PyObject* pyclass) {
  // from instancemethod: don't rebind an already bound method, or an unbound
  // method of a class that's not a base class of pyclass
  if (CustomInstanceMethod_GET_SELF(meth)) {
    Py_INCREF(meth);
    return meth;
  }

  if (obj == Py_None)
    obj = nullptr;

  return CustomInstanceMethod_New(CustomInstanceMethod_GET_FUNCTION(meth), obj,
                                  pyclass);
}

//= cpyrt custom instance method type =====================================
PyTypeObject CustomInstanceMethod_Type = {
    PyVarObject_HEAD_INIT(&PyType_Type,
                          0) "cppjit.InstanceMethod", // tp_name
    0,
    0,
    (destructor)im_dealloc, // tp_dealloc
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    im_call, // tp_call
    0,
    0,
    0,
    0,
    Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,  // tp_flags
    "cpyrt custom instance method (internal)", // tp_doc
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    &PyMethod_Type, // tp_base
    0,
    im_descr_get, // tp_descr_get
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0, // tp_del
    0, // tp_version_tag
    0, // tp_finalize
    0  // tp_vectorcall
    CPYRT_PYTYPE_TAIL};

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
