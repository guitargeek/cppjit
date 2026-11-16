// Bindings
#include "cppjit_interop.h"
#include "cpyrt.h"

using namespace cppjit;
#include "ProxyWrappers.h"
#include "TupleOfInstances.h"
#include "Utility.h"

namespace cppjit::cpyrt {
PyTypeObject* InstanceArrayIter_Type = nullptr;
PyTypeObject* TupleOfInstances_Type = nullptr;
} // namespace cppjit::cpyrt

namespace {

// An ia_iterobject pointer is the Python object itself; its data is kept in the
// type data block of InstanceArrayIter_Type, see TypeDataOffset.
struct ia_iterobject {
  struct Data {
    interop::TCppScope_t ia_klass;
    void* ia_array_start;
    Py_ssize_t ia_pos;
    Py_ssize_t ia_len;
    Py_ssize_t ia_stride;
  };

  static Data* GetData(const ia_iterobject* self) {
    return (Data*)sDataOffset.Get(self, cpyrt::InstanceArrayIter_Type);
  }

  interop::TCppScope_t& ia_klass() const { return GetData(this)->ia_klass; }
  void*& ia_array_start() const { return GetData(this)->ia_array_start; }
  Py_ssize_t& ia_pos() const { return GetData(this)->ia_pos; }
  Py_ssize_t& ia_len() const { return GetData(this)->ia_len; }
  Py_ssize_t& ia_stride() const { return GetData(this)->ia_stride; }

  inline static cpyrt::TypeDataOffset sDataOffset;
};

static void ia_dealloc(ia_iterobject* ia) {
  // a heap type releases the reference its instances hold on it
  PyTypeObject* tp = Py_TYPE((PyObject*)ia);
  PyObject_GC_UnTrack(ia);
  PyObject_GC_Del(ia);
  Py_DECREF(tp);
}

static PyObject* ia_iternext(ia_iterobject* ia) {
  if (ia->ia_len() != (Py_ssize_t)-1 && ia->ia_pos() >= ia->ia_len()) {
    ia->ia_pos() = 0; // debatable, but since the iterator is cached, this
    return nullptr;   //   allows for multiple conversions to e.g. a tuple
  } else if (ia->ia_stride() == 0 && ia->ia_pos() != 0) {
    PyErr_SetString(PyExc_ReferenceError, "no stride available for indexing");
    return nullptr;
  }
  PyObject* result = cpyrt::BindCppObjectNoCast(
      (char*)ia->ia_array_start() + ia->ia_pos() * ia->ia_stride(),
      ia->ia_klass());
  ia->ia_pos() += 1;
  return result;
}

static int ia_traverse(ia_iterobject* ia, visitproc visit, void* arg) {
  Py_VISIT(Py_TYPE((PyObject*)ia));
  return 0;
}

static PyObject* ia_getsize(ia_iterobject* ia, void*) {
  return PyLong_FromSsize_t(ia->ia_len());
}

static int ia_setsize(ia_iterobject* ia, PyObject* pysize, void*) {
  Py_ssize_t size = PyLong_AsSsize_t(pysize);
  if (size == (Py_ssize_t)-1 && PyErr_Occurred())
    return -1;
  ia->ia_len() = size;
  return 0;
}

static PyGetSetDef ia_getset[] = {
    {"size", (getter)ia_getsize, (setter)ia_setsize,
     "set size of array to which this iterator refers", nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr}};

static Py_ssize_t ia_length(ia_iterobject* ia) { return ia->ia_len(); }

static PyObject* ia_subscript(ia_iterobject* ia, PyObject* pyidx) {
  // Subscripting the iterator allows direct access through indexing on arrays
  // that do not have a defined length. This way, the return from accessing such
  // an array as a data member can both be used in a loop and directly.
  Py_ssize_t idx = PyLong_AsSsize_t(pyidx);
  if (idx == (Py_ssize_t)-1 && PyErr_Occurred())
    return nullptr;

  if (ia->ia_len() != (Py_ssize_t)-1 && (idx < 0 || ia->ia_len() <= idx)) {
    PyErr_SetString(PyExc_IndexError, "index out of range");
    return nullptr;
  }

  return cpyrt::BindCppObjectNoCast((char*)ia->ia_array_start() +
                                        ia->ia_pos() * ia->ia_stride(),
                                    ia->ia_klass());
}

} // unnamed namespace

namespace cppjit::cpyrt {

static PyType_Slot ia_slots[] = {{Py_tp_dealloc, (void*)ia_dealloc},
                                 {Py_mp_length, (void*)ia_length},
                                 {Py_mp_subscript, (void*)ia_subscript},
                                 {Py_tp_traverse, (void*)ia_traverse},
                                 {Py_tp_iter, (void*)PyObject_SelfIter},
                                 {Py_tp_iternext, (void*)ia_iternext},
                                 {Py_tp_getset, (void*)ia_getset},
                                 {0, nullptr}};

static PyType_Spec ia_spec = {
    "cppjit.instancearrayiter", -(int)sizeof(ia_iterobject::Data), 0,
    Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_IMMUTABLETYPE,
    ia_slots};

//= support for C-style arrays of objects ====================================
PyObject* TupleOfInstances_New(interop::TCppObject_t address,
                               interop::TCppScope_t klass, cdims_t dims) {
  // recursively set up tuples of instances on all dimensions
  if (dims.ndim() == UNKNOWN_SIZE ||
      dims[0] == UNKNOWN_SIZE /* unknown shape or size */) {
    // no known length ... return an iterable object and let the user figure it
    // out
    ia_iterobject* ia = PyObject_GC_New(ia_iterobject, InstanceArrayIter_Type);
    if (!ia)
      return nullptr;

    ia->ia_klass() = klass;
    ia->ia_array_start() = address.data;
    ia->ia_pos() = 0;
    ia->ia_len() = -1;
    ia->ia_stride() = interop::SizeOf(klass);

    PyObject_GC_Track(ia);
    return (PyObject*)ia;
  } else if (1 < dims.ndim()) {
    // not the innermost dimension, descend one level
    size_t block_size = 1;
    for (Py_ssize_t i = 1; i < dims.ndim(); ++i) {
      if (dims[i] != 0)
        block_size *= (size_t)dims[i];
    }
    block_size *= interop::SizeOf(klass);

    Py_ssize_t nelems = dims[0];
    PyObject* tup = PyTuple_New(nelems);
    for (Py_ssize_t i = 0; i < nelems; ++i) {
      PyTuple_SetItem(
          tup, i,
          TupleOfInstances_New(((char*)address.data) + i * block_size, klass,
                               dims.sub()));
    }
    return tup;
  } else {
    // innermost dimension: construct tuple
    int nelems = (int)dims[0];
    size_t block_size = interop::SizeOf(klass);
    if (block_size == 0) {
      PyErr_Format(PyExc_TypeError,
                   "can not determine size of type \"%s\" for array indexing",
                   interop::GetScopedFinalName(klass).c_str());
      return nullptr;
    }

    // TODO: the extra copy is inefficient, but it appears that the only way to
    // initialize a subclass of a tuple is through a sequence
    PyObject* tup = PyTuple_New(nelems);
    for (int i = 0; i < nelems; ++i) {
      // TODO: there's an assumption here that there is no padding, which is
      // bound to be incorrect in certain cases
      PyTuple_SetItem(
          tup, i,
          BindCppObjectNoCast(((char*)address.data) + i * block_size, klass));
      // Note: objects are bound as pointers, yet since the pointer value stays
      // in place, updates propagate just as if they were bound by-reference
    }

    PyObject* args = PyTuple_New(1);
    Py_INCREF(tup);
    PyTuple_SET_ITEM(args, 0, tup);
    PyObject* arr = GetSlot<newfunc>(&PyTuple_Type, Py_tp_new)(
        TupleOfInstances_Type, args, nullptr);

    Py_DECREF(args);
    // tup ref eaten by SET_ITEM on args

    return arr;
  }

  // never get here
  return nullptr;
}

//= cpyrt custom tuple-like array type ====================================
static PyType_Slot toi_slots[] = {{Py_tp_doc, (void*)"array of C++ instances"},
                                  {0, nullptr}};

// a subclass of tuple without data of its own (so not variable-sized itself)
static PyType_Spec toi_spec = {"cppjit.InstancesArray", 0, 0,
                               Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE |
                                   Py_TPFLAGS_IMMUTABLETYPE,
                               toi_slots};

//----------------------------------------------------------------------------
bool TupleOfInstances_InitTypes(PyObject* module) {
  InstanceArrayIter_Type = Utility::CreateType(module, &ia_spec);
  if (!InstanceArrayIter_Type)
    return false;

  TupleOfInstances_Type = Utility::CreateType(module, &toi_spec, &PyTuple_Type,
                                              nullptr, "InstanceArray");
  return TupleOfInstances_Type != nullptr;
}

} // namespace cppjit::cpyrt
