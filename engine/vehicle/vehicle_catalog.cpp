#include "vehicle_catalog.hpp"

namespace isd {

const std::vector<PaintColor>& getPaintCatalog() {
    static const std::vector<PaintColor> paints = {
        {"Pearl White",      0xE8ECEF, 0.25f, 0.22f},
        {"Saffron Flame",    0xE66418, 0.55f, 0.20f},
        {"Imperial Blue",    0x13478F, 0.68f, 0.18f},
        {"Emerald Metallic", 0x0F6E4A, 0.62f, 0.20f},
        {"Ruby Red",         0xB81D2A, 0.65f, 0.18f},
        {"Graphite Matte",   0x383E46, 0.20f, 0.56f},
        {"Auto Yellow",      0xF2BE18, 0.18f, 0.30f},
        {"Obsidian Black",   0x14171D, 0.72f, 0.16f},
        {"Champagne Gold",   0xC8A45D, 0.78f, 0.22f},
        {"Cyan Electric",    0x00A6C4, 0.70f, 0.17f}
    };
    return paints;
}

const std::vector<WheelStyle>& getWheelCatalog() {
    static const std::vector<WheelStyle> wheels = {
        {"Classic 5-Spoke", 5, 0xC8CDD2, 0xB81D2A},
        {"Sport 8-Spoke",   8, 0x262A30, 0xE66418},
        {"Aero Chrome",     6, 0xE2E6EA, 0x13478F},
        {"Bronze Forged",   10, 0x9C7A45, 0xF2BE18},
        {"Stealth Black",   5, 0x1A1D22, 0x00B8D4}
    };
    return wheels;
}

const std::vector<VehicleSpec>& getVehicleCatalog() {
    static const std::vector<VehicleSpec> catalog = []() {
        std::vector<VehicleSpec> v;

        // 0: Everyday Indian Hatchback
        {
            VehicleSpec s;
            s.id = 0; s.name = "Kite Hatch"; s.subtitle = "Everyday Hatchback • FWD";
            s.category = VehicleCategory::HATCHBACK;
            s.drivetrain = Drivetrain::FWD;
            s.massKg = 1040; s.length = 3.92f; s.width = 1.76f; s.height = 1.50f;
            s.wheelbase = 2.48f; s.wheelRadius = 0.32f; s.wheelWidth = 0.21f;
            s.groundClearance = 0.20f;
            s.hoodLength = 0.92f; s.cabinLength = 1.85f; s.cabinHeight = 0.64f; s.trunkLength = 0.22f;
            s.maxPowerKw = 72; s.maxTorqueNm = 148; s.maxSpeedKmh = 166; s.redlineRpm = 6400;
            s.brakeForceN = 10200; s.tireGrip = 1.08f; s.driftFactor = 0.80f;
            s.suspensionStiffness = 26000; s.suspensionDamping = 3400;
            s.dragCoeff = 0.32f; s.downforceCoeff = 0.08f;
            s.enginePitchBase = 56.0f; s.engineCylinders = 4; s.turboLevel = 0.0f;
            s.defaultPaintIndex = 0; s.defaultWheelIndex = 0; s.unlockCost = 0; s.fuelCapacityL = 37;
            v.push_back(s);
        }

        // 1: Everyday Indian Compact Sedan
        {
            VehicleSpec s;
            s.id = 1; s.name = "Vayu Sedan"; s.subtitle = "City Sedan • FWD";
            s.category = VehicleCategory::EVERYDAY_SEDAN;
            s.drivetrain = Drivetrain::FWD;
            s.massKg = 1210; s.length = 4.46f; s.width = 1.78f; s.height = 1.46f;
            s.wheelbase = 2.66f; s.wheelRadius = 0.33f; s.wheelWidth = 0.22f;
            s.groundClearance = 0.19f;
            s.hoodLength = 1.08f; s.cabinLength = 1.78f; s.cabinHeight = 0.58f; s.trunkLength = 0.66f;
            s.maxPowerKw = 92; s.maxTorqueNm = 185; s.maxSpeedKmh = 192; s.redlineRpm = 6600;
            s.brakeForceN = 12000; s.tireGrip = 1.12f; s.driftFactor = 0.82f;
            s.suspensionStiffness = 29500; s.suspensionDamping = 3900;
            s.dragCoeff = 0.29f; s.downforceCoeff = 0.14f;
            s.enginePitchBase = 52.0f; s.engineCylinders = 4; s.turboLevel = 0.15f;
            s.defaultPaintIndex = 2; s.defaultWheelIndex = 2; s.unlockCost = 0; s.fuelCapacityL = 44;
            v.push_back(s);
        }

        // 2: Iconic Indian SUV
        {
            VehicleSpec s;
            s.id = 2; s.name = "Aravali 4x4"; s.subtitle = "Rugged Indian SUV • AWD";
            s.category = VehicleCategory::SUV;
            s.drivetrain = Drivetrain::AWD;
            s.massKg = 1880; s.length = 4.62f; s.width = 1.94f; s.height = 1.84f;
            s.wheelbase = 2.74f; s.wheelRadius = 0.40f; s.wheelWidth = 0.26f;
            s.groundClearance = 0.28f;
            s.hoodLength = 1.14f; s.cabinLength = 2.38f; s.cabinHeight = 0.78f; s.trunkLength = 0.22f;
            s.isSUV = true;
            s.maxPowerKw = 148; s.maxTorqueNm = 390; s.maxSpeedKmh = 198; s.redlineRpm = 4800;
            s.brakeForceN = 16500; s.tireGrip = 1.18f; s.driftFactor = 0.72f;
            s.suspensionStiffness = 38000; s.suspensionDamping = 4800;
            s.dragCoeff = 0.40f; s.downforceCoeff = 0.10f;
            s.enginePitchBase = 42.0f; s.engineCylinders = 4; s.turboLevel = 0.35f;
            s.defaultPaintIndex = 3; s.defaultWheelIndex = 1; s.unlockCost = 0; s.fuelCapacityL = 62;
            v.push_back(s);
        }

        // 3: Luxury Executive Sedan
        {
            VehicleSpec s;
            s.id = 3; s.name = "Monarch S8"; s.subtitle = "Luxury Sedan • AWD";
            s.category = VehicleCategory::LUXURY_SEDAN;
            s.drivetrain = Drivetrain::AWD;
            s.massKg = 1920; s.length = 4.96f; s.width = 1.92f; s.height = 1.44f;
            s.wheelbase = 2.94f; s.wheelRadius = 0.36f; s.wheelWidth = 0.25f;
            s.groundClearance = 0.16f;
            s.hoodLength = 1.32f; s.cabinLength = 1.92f; s.cabinHeight = 0.54f; s.trunkLength = 0.76f;
            s.maxPowerKw = 265; s.maxTorqueNm = 520; s.maxSpeedKmh = 258; s.redlineRpm = 6800;
            s.brakeForceN = 20000; s.tireGrip = 1.24f; s.driftFactor = 0.88f;
            s.suspensionStiffness = 39000; s.suspensionDamping = 5200;
            s.dragCoeff = 0.25f; s.downforceCoeff = 0.26f;
            s.enginePitchBase = 46.0f; s.engineCylinders = 6; s.turboLevel = 0.45f;
            s.defaultPaintIndex = 7; s.defaultWheelIndex = 2; s.unlockCost = 0; s.fuelCapacityL = 70;
            v.push_back(s);
        }

        // 4: Sports Coupe
        {
            VehicleSpec s;
            s.id = 4; s.name = "Ghat GT"; s.subtitle = "Sports Coupe • RWD";
            s.category = VehicleCategory::SPORTS;
            s.drivetrain = Drivetrain::RWD;
            s.massKg = 1420; s.length = 4.52f; s.width = 1.96f; s.height = 1.28f;
            s.wheelbase = 2.62f; s.wheelRadius = 0.35f; s.wheelWidth = 0.28f;
            s.groundClearance = 0.14f;
            s.hoodLength = 1.38f; s.cabinLength = 1.56f; s.cabinHeight = 0.46f; s.trunkLength = 0.58f;
            s.hasSpoiler = true;
            s.maxPowerKw = 355; s.maxTorqueNm = 610; s.maxSpeedKmh = 296; s.redlineRpm = 7800;
            s.brakeForceN = 21500; s.tireGrip = 1.32f; s.driftFactor = 1.18f;
            s.suspensionStiffness = 46000; s.suspensionDamping = 5600;
            s.dragCoeff = 0.27f; s.downforceCoeff = 0.55f;
            s.enginePitchBase = 58.0f; s.engineCylinders = 6; s.turboLevel = 0.65f;
            s.defaultPaintIndex = 4; s.defaultWheelIndex = 3; s.unlockCost = 0; s.fuelCapacityL = 58;
            v.push_back(s);
        }

        // 5: Flagship Supercar
        {
            VehicleSpec s;
            s.id = 5; s.name = "Agni V12"; s.subtitle = "Hyper Supercar • AWD";
            s.category = VehicleCategory::SUPERCAR;
            s.drivetrain = Drivetrain::AWD;
            s.massKg = 1380; s.length = 4.68f; s.width = 2.06f; s.height = 1.15f;
            s.wheelbase = 2.70f; s.wheelRadius = 0.35f; s.wheelWidth = 0.31f;
            s.groundClearance = 0.11f;
            s.hoodLength = 1.24f; s.cabinLength = 1.52f; s.cabinHeight = 0.40f; s.trunkLength = 0.88f;
            s.hasSpoiler = true;
            s.maxPowerKw = 580; s.maxTorqueNm = 780; s.maxSpeedKmh = 342; s.redlineRpm = 8800;
            s.brakeForceN = 26000; s.tireGrip = 1.48f; s.driftFactor = 1.05f;
            s.suspensionStiffness = 58000; s.suspensionDamping = 6800;
            s.dragCoeff = 0.26f; s.downforceCoeff = 0.95f;
            s.enginePitchBase = 74.0f; s.engineCylinders = 12; s.turboLevel = 0.85f;
            s.defaultPaintIndex = 1; s.defaultWheelIndex = 4; s.unlockCost = 0; s.fuelCapacityL = 65;
            v.push_back(s);
        }

        // 6: Iconic Indian Auto-Rickshaw
        {
            VehicleSpec s;
            s.id = 6; s.name = "Chakri Auto"; s.subtitle = "Classic 3-Wheeler • RWD";
            s.category = VehicleCategory::AUTO_RICKSHAW;
            s.drivetrain = Drivetrain::RWD;
            s.massKg = 440; s.length = 2.68f; s.width = 1.32f; s.height = 1.72f;
            s.wheelbase = 1.98f; s.wheelRadius = 0.25f; s.wheelWidth = 0.14f;
            s.groundClearance = 0.18f;
            s.hoodLength = 0.40f; s.cabinLength = 1.70f; s.cabinHeight = 0.86f; s.trunkLength = 0.15f;
            s.isThreeWheeler = true;
            s.maxPowerKw = 12; s.maxTorqueNm = 28; s.maxSpeedKmh = 72; s.redlineRpm = 5400;
            s.brakeForceN = 4200; s.tireGrip = 0.96f; s.driftFactor = 0.78f;
            s.suspensionStiffness = 14000; s.suspensionDamping = 1900;
            s.dragCoeff = 0.48f; s.downforceCoeff = 0.0f;
            s.enginePitchBase = 68.0f; s.engineCylinders = 3; s.turboLevel = 0.0f;
            s.defaultPaintIndex = 6; s.defaultWheelIndex = 0; s.unlockCost = 0; s.fuelCapacityL = 12;
            v.push_back(s);
        }

        return v;
    }();
    return catalog;
}

const VehicleSpec& getVehicleSpec(int id) {
    const auto& cat = getVehicleCatalog();
    if (id < 0 || id >= static_cast<int>(cat.size())) return cat[0];
    return cat[id];
}

} // namespace isd
