// Bindings
#include "cpyrt.h"

using namespace cppjit;
#include "CPPExcInstance.h"
#include "PyStrings.h"
#include "Utility.h"

//______________________________________________________________________________
//                     Python-side exception proxy objects
//                     ===================================
//
// Python exceptions need to derive from PyException as it expects a set of
// specific data members. This class exists so that general CPPInstances need
// not carry that overhead. In use, it forwards to the embedded CPPInstance.

namespace cppjit::cpyrt {

//= cpyrt exception object proxy construction/destruction =================
static PyObject* ep_new(PyTypeObject* subtype, PyObject* args, PyObject* kwds) {
  // Create a new exception object proxy (holder only).
  PyObject* pyobj = GetSlot<newfunc>((PyTypeObject*)PyExc_Exception,
                                     Py_tp_new)(subtype, nullptr, nullptr);
  if (!pyobj)
    return nullptr;

  CPPExcInstance* excobj = (CPPExcInstance*)pyobj;
  excobj->fTopMessage() = nullptr;
  if (args) {
    PyObject* ulc =
        PyObject_GetAttr((PyObject*)subtype, PyStrings::gUnderlying);
    excobj->fCppInstance() = PyObject_Call(ulc, args, kwds);
    if (!excobj->fCppInstance()) {
      // if this fails, then the construction may have been attempted from a
      // string (e.g. from PyErr_Format); if so, drop the proxy and use
      // fTopMessage instead
      PyErr_Clear();
      if (PyTuple_GET_SIZE(args) == 1) {
        PyObject* msg = PyTuple_GET_ITEM(args, 0);
        if (PyUnicode_Check(msg)) {
          Py_INCREF(msg);
          excobj->fTopMessage() = msg;
        }
      }
    }
    Py_DECREF(ulc);
  } else
    excobj->fCppInstance() = nullptr;

  return pyobj;
}

//----------------------------------------------------------------------------
static int ep_traverse(CPPExcInstance* pyobj, visitproc visit, void* arg) {
  // Garbage collector traverse of held python member objects.
  Py_VISIT(Py_TYPE((PyObject*)pyobj));
  GetSlot<traverseproc>((PyTypeObject*)PyExc_Exception,
                        Py_tp_traverse)((PyObject*)pyobj, visit, arg);

  if (pyobj->fCppInstance())
    visit(pyobj->fCppInstance(), arg);

  if (pyobj->fTopMessage())
    visit(pyobj->fTopMessage(), arg);

  return 0;
}

//----------------------------------------------------------------------------
static PyObject* ep_str(CPPExcInstance* self) {
  if (self->fCppInstance()) {
    PyObject* what = PyObject_CallMethod((PyObject*)self, "what", nullptr);
    if (what) {
      if (self->fTopMessage()) {
        Py_INCREF(self->fTopMessage());
        PyObject* top = self->fTopMessage();
        PyUnicode_Append(&top, what);
        Py_DECREF(what);
        what = top;
      }
      return what;
    }
    PyErr_Clear();
    return PyObject_Str(self->fCppInstance());
  }

  if (self->fTopMessage()) {
    Py_INCREF(self->fTopMessage());
    return self->fTopMessage();
  }

  return GetSlot<reprfunc>(&PyType_Type, Py_tp_str)((PyObject*)self);
}

//----------------------------------------------------------------------------
static PyObject* ep_repr(CPPExcInstance* self) {
  if (self->fCppInstance())
    return PyObject_Repr(self->fCppInstance());
  return GetSlot<reprfunc>(&PyType_Type, Py_tp_repr)((PyObject*)self);
}

//----------------------------------------------------------------------------
static void ep_dealloc(CPPExcInstance* pyobj) {
  PyObject* tmp1 = pyobj->fCppInstance();
  PyObject* tmp2 = pyobj->fTopMessage();

  // a heap type releases the reference its instances hold on it
  PyTypeObject* tp = Py_TYPE((PyObject*)pyobj);
  GetSlot<destructor>((PyTypeObject*)PyExc_Exception,
                      Py_tp_dealloc)((PyObject*)pyobj);
  Py_DECREF(tp);
  Py_CLEAR(tmp1);
  Py_CLEAR(tmp2);
}

//----------------------------------------------------------------------------
static int ep_clear(CPPExcInstance* pyobj) {
  // Garbage collector clear of held python member objects.
  GetSlot<inquiry>((PyTypeObject*)PyExc_Exception,
                   Py_tp_clear)((PyObject*)pyobj);

  Py_CLEAR(pyobj->fCppInstance());
  Py_CLEAR(pyobj->fTopMessage());

  return 0;
}

//= forwarding methods =======================================================
static PyObject* ep_getattro(CPPExcInstance* self, PyObject* attr) {
  if (self->fCppInstance()) {
    PyObject* res = PyObject_GetAttr(self->fCppInstance(), attr);
    if (res)
      return res;
    PyErr_Clear();
  }

  return GetSlot<getattrofunc>((PyTypeObject*)PyExc_Exception,
                               Py_tp_getattro)((PyObject*)self, attr);
}

//----------------------------------------------------------------------------
static int ep_setattro(CPPExcInstance* self, PyObject* attr, PyObject* value) {
  if (self->fCppInstance()) {
    int res = PyObject_SetAttr(self->fCppInstance(), attr, value);
    if (!res)
      return res;
    PyErr_Clear();
  }

  return GetSlot<setattrofunc>((PyTypeObject*)PyExc_Exception,
                               Py_tp_setattro)((PyObject*)self, attr, value);
}

//----------------------------------------------------------------------------
static PyObject* ep_richcompare(CPPExcInstance* self, PyObject* other, int op) {
  return PyObject_RichCompare(self->fCppInstance(), other, op);
}

//----------------------------------------------------------------------------
static int ep_nonzero(CPPExcInstance* self) {
  if (self->fCppInstance())
    return PyObject_IsTrue(self->fCppInstance());

  return 0;
}

//= cpyrt exception object proxy type ======================================
PyTypeObject* CPPExcInstance_Type = nullptr;

static PyType_Slot ep_slots[] = {
    {Py_tp_dealloc, (void*)ep_dealloc},
    {Py_tp_repr, (void*)ep_repr},
    {Py_nb_bool, (void*)ep_nonzero},
    {Py_tp_str, (void*)ep_str},
    {Py_tp_getattro, (void*)ep_getattro},
    {Py_tp_setattro, (void*)ep_setattro},
    {Py_tp_doc, (void*)"cppjit exception object proxy (internal)"},
    {Py_tp_traverse, (void*)ep_traverse},
    {Py_tp_clear, (void*)ep_clear},
    {Py_tp_richcompare, (void*)ep_richcompare},
    {Py_tp_new, (void*)ep_new},
    {0, nullptr}};

static PyType_Spec ep_spec = {"cppjit.CPPExcInstance",
                              -(int)sizeof(CPPExcInstance::Data), 0,
                              Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE |
                                  Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_IMMUTABLETYPE,
                              ep_slots};

//----------------------------------------------------------------------------
bool CPPExcInstance_InitType(PyObject* module) {
  CPPExcInstance_Type =
      Utility::CreateType(module, &ep_spec, (PyTypeObject*)PyExc_Exception,
                          nullptr, "CPPExcInstance");
  return CPPExcInstance_Type != nullptr;
}

} // namespace cppjit::cpyrt
