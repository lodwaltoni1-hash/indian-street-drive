#pragma once

#include <vector>
#include "../core/types.hpp"

namespace isd {

const std::vector<VehicleSpec>& getVehicleCatalog();
const VehicleSpec& getVehicleSpec(int id);
const std::vector<PaintColor>& getPaintCatalog();
const std::vector<WheelStyle>& getWheelCatalog();

} // namespace isd
