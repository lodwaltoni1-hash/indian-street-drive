#include "Catalog.h"
#include "Math3D.h"

namespace isd {

const std::vector<VehicleSpec>& getVehicleCatalog() {
    static const std::vector<VehicleSpec> catalog = [] {
        std::vector<VehicleSpec> v;

        // 0: Starter Hatchback (Original)
        {
            VehicleSpec s;
            s.id = 0; s.name = "Kite Hatch"; s.category = "Everyday Hatchback";
            s.vClass = VehicleClass::Hatchback; s.driveType = DriveType::FWD;
            s.unlockCost = 0;
            s.length = 3.85f; s.width = 1.72f; s.height = 1.50f;
            s.groundClearance = 0.17f; s.wheelbase = 2.45f; s.trackWidth = 1.50f;
            s.wheelRadius = 0.30f; s.wheelWidth = 0.19f; s.wheelCount = 4;
            s.massKg = 980.0f; s.cogHeight = 0.52f;
            s.maxTorqueNm = 165.0f; s.peakRpm = 5200.0f; s.redlineRpm = 6400.0f; s.idleRpm = 850.0f;
            s.maxSpeedKmh = 158.0f; s.brakeForceN = 9200.0f; s.dragCoeff = 0.34f; s.frontalArea = 2.15f;
            s.suspensionRest = 0.28f; s.suspensionStiffness = 34000.0f; s.suspensionDamping = 3800.0f;
            s.tireGrip = 1.12f; s.lateralGrip = 1.24f; s.driftStability = 0.65f;
            s.steerMaxRad = 0.62f; s.steerSpeed = 3.4f; s.numGears = 5; s.finalDrive = 4.05f;
            s.nitroPower = 1.38f;
            s.statTopSpeed = 48; s.statAccel = 52; s.statHandling = 70; s.statBraking = 64; s.statGrip = 66;
            v.push_back(s);
        }
        // 1: Starter Auto-Rickshaw (Original)
        {
            VehicleSpec s;
            s.id = 1; s.name = "Chakri Auto"; s.category = "Classic 3-Wheeler";
            s.vClass = VehicleClass::AutoRickshaw; s.driveType = DriveType::RWD;
            s.unlockCost = 0;
            s.length = 2.75f; s.width = 1.38f; s.height = 1.72f;
            s.groundClearance = 0.20f; s.wheelbase = 2.00f; s.trackWidth = 1.18f;
            s.wheelRadius = 0.23f; s.wheelWidth = 0.14f; s.wheelCount = 3;
            s.massKg = 410.0f; s.cogHeight = 0.68f;
            s.maxTorqueNm = 82.0f; s.peakRpm = 4500.0f; s.redlineRpm = 5600.0f; s.idleRpm = 950.0f;
            s.maxSpeedKmh = 92.0f; s.brakeForceN = 4500.0f; s.dragCoeff = 0.56f; s.frontalArea = 2.05f;
            s.suspensionRest = 0.25f; s.suspensionStiffness = 22000.0f; s.suspensionDamping = 2600.0f;
            s.tireGrip = 0.96f; s.lateralGrip = 0.98f; s.driftStability = 0.48f;
            s.steerMaxRad = 0.72f; s.steerSpeed = 3.9f; s.numGears = 4; s.finalDrive = 4.6f;
            s.nitroPower = 1.35f;
            s.statTopSpeed = 24; s.statAccel = 36; s.statHandling = 74; s.statBraking = 46; s.statGrip = 50;
            v.push_back(s);
        }
        // 2: City Sedan (Original)
        {
            VehicleSpec s;
            s.id = 2; s.name = "Vayu Sedan"; s.category = "City Sedan";
            s.vClass = VehicleClass::Sedan; s.driveType = DriveType::FWD;
            s.unlockCost = 1000;
            s.length = 4.48f; s.width = 1.80f; s.height = 1.46f;
            s.groundClearance = 0.16f; s.wheelbase = 2.66f; s.trackWidth = 1.56f;
            s.wheelRadius = 0.32f; s.wheelWidth = 0.21f; s.wheelCount = 4;
            s.massKg = 1240.0f; s.cogHeight = 0.49f;
            s.maxTorqueNm = 240.0f; s.peakRpm = 5600.0f; s.redlineRpm = 6700.0f; s.idleRpm = 800.0f;
            s.maxSpeedKmh = 196.0f; s.brakeForceN = 12000.0f; s.dragCoeff = 0.30f; s.frontalArea = 2.20f;
            s.suspensionRest = 0.27f; s.suspensionStiffness = 41000.0f; s.suspensionDamping = 4600.0f;
            s.tireGrip = 1.22f; s.lateralGrip = 1.34f; s.driftStability = 0.72f;
            s.steerMaxRad = 0.56f; s.steerSpeed = 3.2f; s.numGears = 5; s.finalDrive = 3.85f;
            s.nitroPower = 1.45f;
            s.statTopSpeed = 62; s.statAccel = 63; s.statHandling = 74; s.statBraking = 72; s.statGrip = 74;
            v.push_back(s);
        }
        // 3: Rugged Indian SUV (Original)
        {
            VehicleSpec s;
            s.id = 3; s.name = "Aravali 4x4"; s.category = "Rugged Indian SUV";
            s.vClass = VehicleClass::SUV; s.driveType = DriveType::AWD;
            s.unlockCost = 1000;
            s.length = 4.66f; s.width = 1.94f; s.height = 1.84f;
            s.groundClearance = 0.24f; s.wheelbase = 2.75f; s.trackWidth = 1.66f;
            s.wheelRadius = 0.39f; s.wheelWidth = 0.26f; s.wheelCount = 4;
            s.massKg = 1920.0f; s.cogHeight = 0.72f;
            s.maxTorqueNm = 410.0f; s.peakRpm = 4400.0f; s.redlineRpm = 5400.0f; s.idleRpm = 780.0f;
            s.maxSpeedKmh = 188.0f; s.brakeForceN = 16500.0f; s.dragCoeff = 0.42f; s.frontalArea = 3.10f;
            s.suspensionRest = 0.36f; s.suspensionStiffness = 56000.0f; s.suspensionDamping = 6400.0f;
            s.tireGrip = 1.28f; s.lateralGrip = 1.18f; s.driftStability = 0.62f;
            s.steerMaxRad = 0.54f; s.steerSpeed = 2.8f; s.numGears = 6; s.finalDrive = 4.10f;
            s.nitroPower = 1.42f;
            s.statTopSpeed = 59; s.statAccel = 66; s.statHandling = 58; s.statBraking = 70; s.statGrip = 82;
            v.push_back(s);
        }
        // 4: Urban Scooter (New Indian Street Vehicle)
        {
            VehicleSpec s;
            s.id = 4; s.name = "Chetak EV"; s.category = "Urban Scooter";
            s.vClass = VehicleClass::Scooter; s.driveType = DriveType::RWD;
            s.unlockCost = 1000;
            s.length = 1.92f; s.width = 0.72f; s.height = 1.18f;
            s.groundClearance = 0.16f; s.wheelbase = 1.32f; s.trackWidth = 0.0f;
            s.wheelRadius = 0.22f; s.wheelWidth = 0.11f; s.wheelCount = 2;
            s.massKg = 148.0f; s.cogHeight = 0.58f;
            s.maxTorqueNm = 52.0f; s.peakRpm = 5000.0f; s.redlineRpm = 7200.0f; s.idleRpm = 600.0f;
            s.maxSpeedKmh = 105.0f; s.brakeForceN = 2300.0f; s.dragCoeff = 0.48f; s.frontalArea = 0.90f;
            s.suspensionRest = 0.18f; s.suspensionStiffness = 14000.0f; s.suspensionDamping = 1800.0f;
            s.tireGrip = 1.10f; s.lateralGrip = 1.16f; s.driftStability = 0.62f;
            s.steerMaxRad = 0.64f; s.steerSpeed = 4.2f; s.numGears = 4; s.finalDrive = 4.3f;
            s.nitroPower = 1.40f;
            s.statTopSpeed = 30; s.statAccel = 56; s.statHandling = 88; s.statBraking = 58; s.statGrip = 60;
            v.push_back(s);
        }
        // 5: Street Motorcycle (New Indian Road Icon)
        {
            VehicleSpec s;
            s.id = 5; s.name = "Deccan 350"; s.category = "Cruiser Motorcycle";
            s.vClass = VehicleClass::Motorcycle; s.driveType = DriveType::RWD;
            s.unlockCost = 1000;
            s.length = 2.18f; s.width = 0.84f; s.height = 1.15f;
            s.groundClearance = 0.17f; s.wheelbase = 1.44f; s.trackWidth = 0.0f;
            s.wheelRadius = 0.30f; s.wheelWidth = 0.13f; s.wheelCount = 2;
            s.massKg = 235.0f; s.cogHeight = 0.60f;
            s.maxTorqueNm = 112.0f; s.peakRpm = 6200.0f; s.redlineRpm = 8000.0f; s.idleRpm = 1100.0f;
            s.maxSpeedKmh = 185.0f; s.brakeForceN = 4100.0f; s.dragCoeff = 0.40f; s.frontalArea = 0.85f;
            s.suspensionRest = 0.22f; s.suspensionStiffness = 19000.0f; s.suspensionDamping = 2200.0f;
            s.tireGrip = 1.24f; s.lateralGrip = 1.32f; s.driftStability = 0.68f;
            s.steerMaxRad = 0.56f; s.steerSpeed = 4.0f; s.numGears = 5; s.finalDrive = 3.85f;
            s.nitroPower = 1.45f;
            s.statTopSpeed = 58; s.statAccel = 78; s.statHandling = 86; s.statBraking = 72; s.statGrip = 72;
            v.push_back(s);
        }
        // 6: Luxury Sedan (Original)
        {
            VehicleSpec s;
            s.id = 6; s.name = "Monarch S8"; s.category = "Luxury Sedan";
            s.vClass = VehicleClass::LuxurySedan; s.driveType = DriveType::AWD;
            s.unlockCost = 1000;
            s.length = 4.92f; s.width = 1.90f; s.height = 1.45f;
            s.groundClearance = 0.14f; s.wheelbase = 2.92f; s.trackWidth = 1.64f;
            s.wheelRadius = 0.35f; s.wheelWidth = 0.24f; s.wheelCount = 4;
            s.massKg = 1680.0f; s.cogHeight = 0.46f;
            s.maxTorqueNm = 480.0f; s.peakRpm = 5400.0f; s.redlineRpm = 6800.0f; s.idleRpm = 720.0f;
            s.maxSpeedKmh = 250.0f; s.brakeForceN = 18500.0f; s.dragCoeff = 0.26f; s.frontalArea = 2.28f;
            s.suspensionRest = 0.25f; s.suspensionStiffness = 52000.0f; s.suspensionDamping = 5900.0f;
            s.tireGrip = 1.38f; s.lateralGrip = 1.48f; s.driftStability = 0.80f;
            s.steerMaxRad = 0.52f; s.steerSpeed = 3.1f; s.numGears = 6; s.finalDrive = 3.55f;
            s.nitroPower = 1.48f;
            s.statTopSpeed = 79; s.statAccel = 78; s.statHandling = 79; s.statBraking = 84; s.statGrip = 86;
            v.push_back(s);
        }
        // 7: Sports Coupe (Original)
        {
            VehicleSpec s;
            s.id = 7; s.name = "Ghat GT"; s.category = "Sports Coupe";
            s.vClass = VehicleClass::SportsCoupe; s.driveType = DriveType::RWD;
            s.unlockCost = 1000;
            s.length = 4.46f; s.width = 1.94f; s.height = 1.29f;
            s.groundClearance = 0.12f; s.wheelbase = 2.60f; s.trackWidth = 1.68f;
            s.wheelRadius = 0.34f; s.wheelWidth = 0.26f; s.wheelCount = 4;
            s.massKg = 1360.0f; s.cogHeight = 0.40f;
            s.maxTorqueNm = 515.0f; s.peakRpm = 6400.0f; s.redlineRpm = 7800.0f; s.idleRpm = 900.0f;
            s.maxSpeedKmh = 285.0f; s.brakeForceN = 21500.0f; s.dragCoeff = 0.28f; s.frontalArea = 2.00f;
            s.suspensionRest = 0.22f; s.suspensionStiffness = 62000.0f; s.suspensionDamping = 6800.0f;
            s.tireGrip = 1.46f; s.lateralGrip = 1.54f; s.driftStability = 0.84f;
            s.steerMaxRad = 0.50f; s.steerSpeed = 3.5f; s.numGears = 6; s.finalDrive = 3.65f;
            s.nitroPower = 1.55f;
            s.statTopSpeed = 89; s.statAccel = 87; s.statHandling = 90; s.statBraking = 90; s.statGrip = 88;
            v.push_back(s);
        }
        // 8: Hyper Supercar (Original)
        {
            VehicleSpec s;
            s.id = 8; s.name = "Agni V12"; s.category = "Hyper Supercar";
            s.vClass = VehicleClass::Hypercar; s.driveType = DriveType::AWD;
            s.unlockCost = 1000;
            s.length = 4.62f; s.width = 2.06f; s.height = 1.15f;
            s.groundClearance = 0.10f; s.wheelbase = 2.70f; s.trackWidth = 1.78f;
            s.wheelRadius = 0.36f; s.wheelWidth = 0.30f; s.wheelCount = 4;
            s.massKg = 1410.0f; s.cogHeight = 0.36f;
            s.maxTorqueNm = 760.0f; s.peakRpm = 7200.0f; s.redlineRpm = 8800.0f; s.idleRpm = 1050.0f;
            s.maxSpeedKmh = 345.0f; s.brakeForceN = 28000.0f; s.dragCoeff = 0.25f; s.frontalArea = 1.88f;
            s.suspensionRest = 0.20f; s.suspensionStiffness = 78000.0f; s.suspensionDamping = 8200.0f;
            s.tireGrip = 1.62f; s.lateralGrip = 1.74f; s.driftStability = 0.88f;
            s.steerMaxRad = 0.48f; s.steerSpeed = 3.7f; s.numGears = 6; s.finalDrive = 3.45f;
            s.nitroPower = 1.60f;
            s.statTopSpeed = 98; s.statAccel = 97; s.statHandling = 95; s.statBraking = 97; s.statGrip = 96;
            v.push_back(s);
        }
        // 9: Track GT Edition (New)
        {
            VehicleSpec s;
            s.id = 9; s.name = "Vajra RS"; s.category = "Circuit Track GT";
            s.vClass = VehicleClass::Hypercar; s.driveType = DriveType::RWD;
            s.unlockCost = 1000;
            s.length = 4.68f; s.width = 2.04f; s.height = 1.18f;
            s.groundClearance = 0.09f; s.wheelbase = 2.68f; s.trackWidth = 1.76f;
            s.wheelRadius = 0.35f; s.wheelWidth = 0.30f; s.wheelCount = 4;
            s.massKg = 1260.0f; s.cogHeight = 0.34f;
            s.maxTorqueNm = 690.0f; s.peakRpm = 7500.0f; s.redlineRpm = 9000.0f; s.idleRpm = 1150.0f;
            s.maxSpeedKmh = 330.0f; s.brakeForceN = 29500.0f; s.dragCoeff = 0.29f; s.frontalArea = 1.92f;
            s.suspensionRest = 0.18f; s.suspensionStiffness = 86000.0f; s.suspensionDamping = 9000.0f;
            s.tireGrip = 1.72f; s.lateralGrip = 1.85f; s.driftStability = 0.90f;
            s.steerMaxRad = 0.49f; s.steerSpeed = 3.9f; s.numGears = 6; s.finalDrive = 3.70f;
            s.nitroPower = 1.58f;
            s.statTopSpeed = 95; s.statAccel = 96; s.statHandling = 99; s.statBraking = 99; s.statGrip = 99;
            v.push_back(s);
        }
        // 10: Indian City Bus (New playable heavy vehicle)
        {
            VehicleSpec s;
            s.id = 10; s.name = "Mahanagar Bus"; s.category = "City Transit Bus";
            s.vClass = VehicleClass::Bus; s.driveType = DriveType::RWD;
            s.unlockCost = 1000;
            s.length = 9.4f; s.width = 2.48f; s.height = 2.95f;
            s.groundClearance = 0.28f; s.wheelbase = 5.40f; s.trackWidth = 2.15f;
            s.wheelRadius = 0.48f; s.wheelWidth = 0.30f; s.wheelCount = 4;
            s.massKg = 7800.0f; s.cogHeight = 1.12f;
            s.maxTorqueNm = 1050.0f; s.peakRpm = 2400.0f; s.redlineRpm = 3400.0f; s.idleRpm = 620.0f;
            s.maxSpeedKmh = 112.0f; s.brakeForceN = 48000.0f; s.dragCoeff = 0.65f; s.frontalArea = 6.80f;
            s.suspensionRest = 0.38f; s.suspensionStiffness = 145000.0f; s.suspensionDamping = 18000.0f;
            s.tireGrip = 1.02f; s.lateralGrip = 0.94f; s.driftStability = 0.50f;
            s.steerMaxRad = 0.56f; s.steerSpeed = 1.9f; s.numGears = 6; s.finalDrive = 4.65f;
            s.nitroPower = 1.35f;
            s.statTopSpeed = 34; s.statAccel = 30; s.statHandling = 36; s.statBraking = 56; s.statGrip = 62;
            v.push_back(s);
        }
        // 11: Highway Cargo Truck (New playable heavy vehicle)
        {
            VehicleSpec s;
            s.id = 11; s.name = "Bharat Hauler"; s.category = "Highway Cargo Truck";
            s.vClass = VehicleClass::Truck; s.driveType = DriveType::RWD;
            s.unlockCost = 1000;
            s.length = 8.1f; s.width = 2.42f; s.height = 3.05f;
            s.groundClearance = 0.32f; s.wheelbase = 4.70f; s.trackWidth = 2.08f;
            s.wheelRadius = 0.50f; s.wheelWidth = 0.32f; s.wheelCount = 4;
            s.massKg = 6800.0f; s.cogHeight = 1.18f;
            s.maxTorqueNm = 1220.0f; s.peakRpm = 2300.0f; s.redlineRpm = 3300.0f; s.idleRpm = 600.0f;
            s.maxSpeedKmh = 124.0f; s.brakeForceN = 45000.0f; s.dragCoeff = 0.68f; s.frontalArea = 6.90f;
            s.suspensionRest = 0.40f; s.suspensionStiffness = 138000.0f; s.suspensionDamping = 17000.0f;
            s.tireGrip = 1.00f; s.lateralGrip = 0.90f; s.driftStability = 0.46f;
            s.steerMaxRad = 0.54f; s.steerSpeed = 1.8f; s.numGears = 6; s.finalDrive = 4.45f;
            s.nitroPower = 1.40f;
            s.statTopSpeed = 38; s.statAccel = 34; s.statHandling = 34; s.statBraking = 52; s.statGrip = 60;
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

VehicleSpec applyUpgrades(const VehicleSpec& base, const VehicleUpgrades& upg) {
    VehicleSpec s = base;
    int e = std::clamp(upg.engine, 0, 5);
    int b = std::clamp(upg.brakes, 0, 5);
    int su = std::clamp(upg.suspension, 0, 5);
    int h = std::clamp(upg.handling, 0, 5);
    int n = std::clamp(upg.nitro, 0, 5);

    s.maxTorqueNm *= (1.0f + 0.08f * e);
    s.maxSpeedKmh *= (1.0f + 0.055f * e);
    s.brakeForceN *= (1.0f + 0.09f * b);
    s.suspensionStiffness *= (1.0f + 0.07f * su);
    s.suspensionDamping *= (1.0f + 0.08f * su);
    s.tireGrip *= (1.0f + 0.05f * h);
    s.lateralGrip *= (1.0f + 0.06f * h);
    s.steerSpeed *= (1.0f + 0.05f * h);
    s.driftStability = clampf(s.driftStability + 0.03f * h, 0.3f, 0.98f);
    s.nitroPower += 0.07f * n;
    s.nitroCapacity += 18.0f * n;
    s.nitroRechargeRate += 2.2f * n;

    s.statTopSpeed = clampf(s.statTopSpeed + 4.5f * e, 0, 100);
    s.statAccel = clampf(s.statAccel + 5.2f * e + 1.2f * n, 0, 100);
    s.statHandling = clampf(s.statHandling + 4.0f * h + 2.5f * su, 0, 100);
    s.statBraking = clampf(s.statBraking + 5.5f * b, 0, 100);
    s.statGrip = clampf(s.statGrip + 4.2f * h + 2.0f * su, 0, 100);
    return s;
}

const std::vector<PaintSpec>& getPaintCatalog() {
    static const std::vector<PaintSpec> paints = {
        {"Pearl White",      {0.93f, 0.93f, 0.91f, 1.0f}, 0.25f, 0.24f, 0.9f},
        {"Obsidian Black",   {0.07f, 0.08f, 0.09f, 1.0f}, 0.55f, 0.19f, 1.0f},
        {"Ruby Red",         {0.78f, 0.08f, 0.10f, 1.0f}, 0.65f, 0.20f, 1.0f},
        {"Imperial Blue",    {0.08f, 0.24f, 0.72f, 1.0f}, 0.70f, 0.21f, 1.0f},
        {"Saffron Flame",    {0.94f, 0.40f, 0.07f, 1.0f}, 0.60f, 0.22f, 1.0f},
        {"Emerald Metallic", {0.06f, 0.48f, 0.28f, 1.0f}, 0.68f, 0.22f, 0.95f},
        {"Champagne Gold",   {0.82f, 0.68f, 0.40f, 1.0f}, 0.80f, 0.24f, 0.95f},
        {"Cyan Electric",    {0.06f, 0.72f, 0.88f, 1.0f}, 0.72f, 0.18f, 1.0f},
        {"Graphite Matte",   {0.23f, 0.25f, 0.28f, 1.0f}, 0.35f, 0.58f, 0.2f},
        {"Auto Yellow",      {0.96f, 0.76f, 0.08f, 1.0f}, 0.22f, 0.28f, 0.8f},
        {"Peacock Teal",     {0.03f, 0.45f, 0.54f, 1.0f}, 0.76f, 0.19f, 1.0f},
        {"Royal Maroon",     {0.44f, 0.07f, 0.14f, 1.0f}, 0.70f, 0.21f, 1.0f}
    };
    return paints;
}

const std::vector<WheelSpec>& getWheelCatalog() {
    static const std::vector<WheelSpec> wheels = {
        {"Classic 5-Spoke",    {0.78f, 0.80f, 0.83f, 1.0f}, 0.88f, 0.24f, 5},
        {"Sport 8-Spoke",      {0.18f, 0.19f, 0.21f, 1.0f}, 0.78f, 0.28f, 8},
        {"Aero Chrome",        {0.92f, 0.93f, 0.96f, 1.0f}, 0.96f, 0.12f, 6},
        {"Bronze Forged",      {0.66f, 0.49f, 0.26f, 1.0f}, 0.86f, 0.25f, 7},
        {"Twin Gunmetal",      {0.34f, 0.37f, 0.42f, 1.0f}, 0.85f, 0.22f, 10},
        {"Gold Track Spec",    {0.85f, 0.68f, 0.20f, 1.0f}, 0.90f, 0.20f, 9}
    };
    return wheels;
}

int getUpgradeCost(int currentLevel) {
    static const int costs[5] = {150, 250, 400, 600, 850};
    if (currentLevel < 0 || currentLevel >= 5) return 0;
    return costs[currentLevel];
}

const char* getDistrictName(DistrictId id) {
    switch (id) {
        case DistrictId::Residential:      return "West Residency Enclave";
        case DistrictId::CommercialMarket: return "Chandni Bazaar Market";
        case DistrictId::CityCentre:       return "Cyber IT Park Plaza";
        case DistrictId::Industrial:       return "Peenya Industrial Area";
        case DistrictId::Highway:          return "NH44 Ring Expressway";
        case DistrictId::VillageOutskirts: return "Sonpur Village Outskirts";
        case DistrictId::FlyoverDistrict:  return "NH44 Central Flyover";
        case DistrictId::RacingCircuit:    return "Buddh City Circuit";
        case DistrictId::StuntArena:       return "Skyline Stunt Arena";
        default:                           return "Midtown";
    }
}

const char* getGameModeName(GameMode m) {
    switch (m) {
        case GameMode::FreeRoam:         return "Free Roam";
        case GameMode::QuickRace:        return "Quick Race";
        case GameMode::StreetRace:       return "Street Race";
        case GameMode::CircuitRace:      return "Circuit Race";
        case GameMode::TimeTrial:        return "Time Trial";
        case GameMode::CheckpointRace:   return "Checkpoint Race";
        case GameMode::AIChampionship:   return "AI Championship";
        case GameMode::DriftChallenge:   return "Drift Challenge";
        case GameMode::ParkingChallenge: return "Parking Challenge";
        case GameMode::StuntParkour:     return "Stunt & Parkour";
        case GameMode::Garage:           return "Garage";
        default:                         return "Free Roam";
    }
}

const char* getDifficultyName(RaceDifficulty d) {
    switch (d) {
        case RaceDifficulty::Easy:   return "Easy (1:2)";
        case RaceDifficulty::Normal: return "Normal (1:5)";
        case RaceDifficulty::Hard:   return "Hard (1:10)";
        case RaceDifficulty::Expert: return "Expert";
        default:                     return "Normal";
    }
}

const char* getPersonalityName(AIPersonality p) {
    switch (p) {
        case AIPersonality::Beginner:     return "Beginner";
        case AIPersonality::Balanced:     return "Balanced";
        case AIPersonality::Aggressive:   return "Aggressive";
        case AIPersonality::Professional: return "Professional";
        case AIPersonality::Expert:       return "Expert";
        default:                          return "Balanced";
    }
}

} // namespace isd
