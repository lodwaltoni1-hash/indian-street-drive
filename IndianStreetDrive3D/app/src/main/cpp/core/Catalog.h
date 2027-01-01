#pragma once

#include "Types.h"
#include <vector>

namespace isd {

const std::vector<VehicleSpec>& getVehicleCatalog();
const VehicleSpec& getVehicleSpec(int id);
VehicleSpec applyUpgrades(const VehicleSpec& base, const VehicleUpgrades& upg);

const std::vector<PaintSpec>& getPaintCatalog();
const std::vector<WheelSpec>& getWheelCatalog();

int getUpgradeCost(int currentLevel); // 0->1: 150, 1->2: 250, 2->3: 400, 3->4: 600, 4->5: 850
const char* getDistrictName(DistrictId id);
const char* getGameModeName(GameMode m);
const char* getDifficultyName(RaceDifficulty d);
const char* getPersonalityName(AIPersonality p);

} // namespace isd
