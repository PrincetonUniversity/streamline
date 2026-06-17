/// @file
/// Pybind11 module entry point that exposes the streamline hydro helpers to Python.
/// @cond DOXYGEN_SKIP_INTERNAL

#include <pybind11/buffer_info.h>
#include <pybind11/cast.h>
#include <pybind11/detail/common.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>
#include <pybind11/stl.h>  // NOLINT(misc-include-cleaner,clang-diagnostic-unused-include)

#include <array>
#include <cstddef>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "decs.hpp"
#include "hydro.hpp"

namespace py = pybind11;

namespace {

  using Extents4 = std::array<int, 4>;
  using Strides4 = std::array<std::size_t, 4>;

  class OwnedArrayView4 {
   public:
    explicit OwnedArrayView4(StateArray array) : array_(std::move(array)) {}

    [[nodiscard]] ConstStateView view() const { return array_.ConstView(); }
    [[nodiscard]] const Extents4& extents() const { return array_.extents(); }

   private:
    StateArray array_;
  };

  void ValidateDirection(const int dir) {
    if (dir < 0 || dir >= sim::ndim) {
      throw py::value_error("dir must be between 0 and sim::ndim - 1");
    }
  }

  void ValidateRank4Array(const py::array& array) {
    if (array.ndim() != 4) {
      std::ostringstream message;
      message << "expected a rank-4 array shaped (n, k, j, i), got ndim=" << array.ndim();
      throw py::value_error(message.str());
    }
    if (!py::isinstance<py::array_t<Real>>(array)) {
      throw py::type_error("expected a numpy.float64 array");
    }
    if ((array.flags() & py::array::c_style) == 0) {
      throw py::value_error("expected a C-contiguous array");
    }
  }

  Extents4 ExtentsFromArray(
      const py::array_t<Real, py::array::c_style | py::array::forcecast>& array) {
    Extents4 extents{};
    for (int dim = 0; dim < 4; ++dim) {
      extents[ArrayIndex(dim)] = static_cast<int>(array.shape(dim));
    }
    return extents;
  }

  Strides4 RowMajorStrides(const Extents4& extents) {
    Strides4 strides{};
    strides[3] = 1;
    for (int dim = 2; dim >= 0; --dim) {
      strides[ArrayIndex(dim)] = strides[ArrayIndex(dim + 1)] *
                                 static_cast<std::size_t>(extents[ArrayIndex(dim + 1)]);
    }
    return strides;
  }

  ConstStateView NumpyToConstArrayView4(
      const py::array_t<Real, py::array::c_style | py::array::forcecast>& array) {
    const Extents4 extents = ExtentsFromArray(array);
    return {array.data(), extents, RowMajorStrides(extents)};
  }

  HydroState VectorToState(const std::vector<Real>& values) {
    if (static_cast<int>(values.size()) != sim::nvar) {
      std::ostringstream message;
      message << "expected " << sim::nvar << " values, got " << values.size();
      throw py::value_error(message.str());
    }
    HydroState state{};
    for (int n = 0; n < sim::nvar; ++n) {
      state[ArrayIndex(n)] = values[ArrayIndex(n)];
    }
    return state;
  }

  std::vector<Real> StateToVector(const HydroState& state) {
    return {state.begin(), state.end()};
  }

  py::array_t<Real> StreamArrayToNumpy(const StateArray& array) {
    const auto& extents = array.extents();
    py::array_t<Real> result({extents[0], extents[1], extents[2], extents[3]});
    py::buffer_info info = result.request();
    auto* destination = static_cast<Real*>(info.ptr);
    const Real* source = array.data();
    for (std::size_t index = 0; index < array.size(); ++index) {
      destination[index] = source[index];
    }
    return result;
  }

  py::array_t<Real> ArrayViewToNumpyCopy(const ConstStateView& view) {
    const auto& extents = view.extents();
    StateArray array(extents);
    StateView writable = array.View();
    for (int n = 0; n < extents[0]; ++n) {
      for (int k = 0; k < extents[1]; ++k) {
        for (int j = 0; j < extents[2]; ++j) {
          for (int i = 0; i < extents[3]; ++i) {
            writable(n, k, j, i) = view(n, k, j, i);
          }
        }
      }
    }
    return StreamArrayToNumpy(array);
  }

  py::array_t<Real> OwnedArrayViewToNumpy(const OwnedArrayView4& array_view) {
    return ArrayViewToNumpyCopy(array_view.view());
  }

  void ValidateHydroArrayExtents(const Extents4& extents,
                                 const std::string& argument_name) {
    const Extents4 expected{sim::nvar, block::total_nx3, block::total_nx2,
                            block::total_nx1};
    if (extents != expected) {
      std::ostringstream message;
      message << argument_name << " must have shape (" << expected[0] << ", "
              << expected[1] << ", " << expected[2] << ", " << expected[3] << "), got ("
              << extents[0] << ", " << extents[1] << ", " << extents[2] << ", "
              << extents[3] << ")";
      throw py::value_error(message.str());
    }
  }

  StateArray CopyStateArrayFromNumpy(
      const py::array_t<Real, py::array::c_style | py::array::forcecast>& array,
      const std::string& argument_name) {
    (void)argument_name;
    const Extents4 extents = ExtentsFromArray(array);
    StateArray result(extents);
    Real* destination = result.data();
    const Real* source = array.data();
    for (std::size_t index = 0; index < result.size(); ++index) {
      destination[index] = source[index];
    }
    return result;
  }

  py::array_t<Real> MakeOwnedNumpyFromStateArray(const StateArray& array) {
    auto owner = std::make_unique<StateArray>(array);
    StateArray* owner_ptr = owner.release();
    const auto& extents = owner_ptr->extents();
    return py::array_t<Real>(
        {extents[0], extents[1], extents[2], extents[3]},
        {static_cast<py::ssize_t>(owner_ptr->ConstView().strides()[0] * sizeof(Real)),
         static_cast<py::ssize_t>(owner_ptr->ConstView().strides()[1] * sizeof(Real)),
         static_cast<py::ssize_t>(owner_ptr->ConstView().strides()[2] * sizeof(Real)),
         static_cast<py::ssize_t>(owner_ptr->ConstView().strides()[3] * sizeof(Real))},
        owner_ptr->data(), py::capsule(owner_ptr, [](void* pointer) {
          delete static_cast<StateArray*>(pointer);
        }));
  }

  py::dict ModuleMetadata() {
    py::dict metadata;
    metadata["ndim"] = sim::ndim;
    metadata["nvar"] = sim::nvar;
    metadata["nghost"] = sim::nghost;
    metadata["block_nx1"] = block::nx1;
    metadata["block_nx2"] = block::nx2;
    metadata["block_nx3"] = block::nx3;
    metadata["total_nx1"] = block::total_nx1;
    metadata["total_nx2"] = block::total_nx2;
    metadata["total_nx3"] = block::total_nx3;
    metadata["density_floor"] = sim::density_floor;
    metadata["pressure_floor"] = sim::pressure_floor;
    metadata["gamma"] = eos::gamma;
    metadata["flux_name"] = hydro::FluxName();
    return metadata;
  }

}  // namespace

PYBIND11_MODULE(_streamline_hydro, module) {
  module.doc() = "Pybind11 wrappers for streamline hydro helpers.";

  module.attr("ndim") = sim::ndim;
  module.attr("nvar") = sim::nvar;
  module.attr("nghost") = sim::nghost;
  module.attr("block_nx1") = block::nx1;
  module.attr("block_nx2") = block::nx2;
  module.attr("block_nx3") = block::nx3;
  module.attr("total_nx1") = block::total_nx1;
  module.attr("total_nx2") = block::total_nx2;
  module.attr("total_nx3") = block::total_nx3;
  module.attr("density_floor") = sim::density_floor;
  module.attr("pressure_floor") = sim::pressure_floor;
  module.attr("gamma") = eos::gamma;

  py::dict hydro_index_dict;
  hydro_index_dict["idn"] = hydro_index::idn;
  hydro_index_dict["iv1"] = hydro_index::iv1;
  hydro_index_dict["iv2"] = hydro_index::iv2;
  hydro_index_dict["iv3"] = hydro_index::iv3;
  hydro_index_dict["ien"] = hydro_index::ien;
  module.attr("hydro_index") = hydro_index_dict;

  py::class_<OwnedArrayView4>(module, "ArrayView4")
      .def_property_readonly("shape",
                             [](const OwnedArrayView4& array_view) {
                               const Extents4& extents = array_view.extents();
                               return py::make_tuple(extents[0], extents[1], extents[2],
                                                     extents[3]);
                             })
      .def("to_numpy", &OwnedArrayViewToNumpy);

  module.def("metadata", &ModuleMetadata);
  module.def("flux_name", []() { return std::string(hydro::FluxName()); });
  module.def("primitive_to_conserved", [](const std::vector<Real>& primitive) {
    return StateToVector(hydro::PrimitiveToConserved(VectorToState(primitive)));
  });
  module.def("conserved_to_primitive", [](const std::vector<Real>& conserved) {
    return StateToVector(hydro::ConservedToPrimitive(VectorToState(conserved)));
  });
  module.def("pressure_from_conserved", [](const std::vector<Real>& conserved) {
    return hydro::PressureFromConserved(VectorToState(conserved));
  });
  module.def("interface_flux", [](const std::vector<Real>& left,
                                  const std::vector<Real>& right, const int dir) {
    ValidateDirection(dir);
    return StateToVector(
        hydro::InterfaceFlux(VectorToState(left), VectorToState(right), dir));
  });
  module.def("reconstruct_face", [](const py::array& primitive, const int dir,
                                    const int k, const int j, const int i_face) {
    ValidateRank4Array(primitive);
    ValidateDirection(dir);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(primitive);
    const Extents4 extents = ExtentsFromArray(typed);
    ValidateHydroArrayExtents(extents, "primitive");
    HydroState left{};
    HydroState right{};
    hydro::ReconstructFaces(NumpyToConstArrayView4(typed), dir, k, j, i_face, &left,
                            &right);
    return py::make_tuple(StateToVector(left), StateToVector(right));
  });
  module.def("estimate_dt", [](const py::array& conserved,
                               const std::array<Real, 3>& dx) {
    ValidateRank4Array(conserved);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(conserved);
    const Extents4 extents = ExtentsFromArray(typed);
    ValidateHydroArrayExtents(extents, "conserved");
    return hydro::EstimateDt(NumpyToConstArrayView4(typed), dx);
  });
  module.def("numpy_to_array_view_4", [](const py::array& array) {
    ValidateRank4Array(array);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(array);
    return OwnedArrayView4(CopyStateArrayFromNumpy(typed, "array"));
  });
  module.def("state_array_to_numpy", [](const py::array& array) {
    ValidateRank4Array(array);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(array);
    const StateArray state = CopyStateArrayFromNumpy(typed, "array");
    return StreamArrayToNumpy(state);
  });
  module.def("array_view_to_numpy_copy", [](const py::array& array) {
    ValidateRank4Array(array);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(array);
    return ArrayViewToNumpyCopy(NumpyToConstArrayView4(typed));
  });
  module.def("array_view_to_numpy_copy", [](const OwnedArrayView4& array_view) {
    return OwnedArrayViewToNumpy(array_view);
  });
  module.def("state_array_to_numpy", [](const OwnedArrayView4& array_view) {
    return OwnedArrayViewToNumpy(array_view);
  });
  module.def("numpy_to_state_array", [](const py::array& array) {
    ValidateRank4Array(array);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(array);
    return OwnedArrayView4(CopyStateArrayFromNumpy(typed, "array"));
  });
  module.def("compute_flux_x1", [](const py::array& conserved) {
    ValidateRank4Array(conserved);
    auto typed = py::array_t<Real, py::array::c_style | py::array::forcecast>(conserved);
    ValidateHydroArrayExtents(ExtentsFromArray(typed), "conserved");
    const StateArray source = CopyStateArrayFromNumpy(typed, "conserved");
    StateArray flux(source.extents());
    hydro::ComputeFluxX1(source.ConstView(), flux.View());
    return MakeOwnedNumpyFromStateArray(flux);
  });
}
/// @endcond
