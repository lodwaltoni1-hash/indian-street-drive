#pragma once

#include "Types.h"
#include "MeshData.h"
#include <vector>

namespace isd {

struct ElevationRamp {
    Vec3 p0;
    Vec3 p1;
    float halfWidth;
    float grip = 1.0f;
    float roughness = 0.0f;
};

struct RoadSegment {
    Vec3 a;
    Vec3 b;
    float halfWidth;
    int lanesPerSide = 2;
    bool isHighway = false;
    bool isCircuit = false;
    bool isDirt = false;
    bool elevated = false;
};

struct TrafficLaneNode {
    Vec3 pos;
    int nextIdx[3] = {-1, -1, -1};
    int nextCount = 0;
    bool nsAxis = true;          // For intersection signal obeying
    bool isSignalStop = false;
    float speedLimitMs = 13.0f;
    bool isCircuit = false;
};

struct PedestrianPath {
    Vec3 a;
    Vec3 b;
    DistrictId district = DistrictId::CommercialMarket;
};

struct ParkingBay {
    Vec3 center;
    float yaw = 0.0f;
    float width = 3.2f;
    float length = 6.2f;
};

struct StuntCheckpoint {
    Vec3 pos;
    float radius = 7.5f;
};

class CityWorld {
public:
    static constexpr float kWorldHalfExtent = 460.0f;

    void build();
    void update(float dt);

    // Queries
    float getGroundHeight(float x, float z, float refY, float* outGrip = nullptr, float* outRoughness = nullptr) const;
    bool resolveCircleCollision(float x, float z, float y, float radius, Vec3& outPush) const;
    DistrictId getDistrictAt(float x, float z) const;
    bool getSignalGreen(bool nsAxis) const;
    int getSignalPhase(bool nsAxis) const; // 0=red, 1=amber, 2=green
    const PoiLandmark* findNearestPoi(const Vec3& pos, float maxDist) const;
    const PoiLandmark* findNearestPetrol(const Vec3& pos, float maxDist) const;

    // World geometry for renderers
    const std::vector<CpuMesh>& staticMeshes() const { return staticMeshes_; }
    const std::vector<InstancedPropGroup>& instancedGroups() const { return instancedGroups_; }
    const std::vector<PoiLandmark>& pois() const { return pois_; }
    const std::vector<TrafficLaneNode>& trafficNodes() const { return trafficNodes_; }
    const std::vector<PedestrianPath>& pedestrianPaths() const { return pedestrianPaths_; }
    const std::vector<Vec3>& circuitWaypoints() const { return circuitWaypoints_; }
    const std::vector<Vec3>& streetRaceWaypoints() const { return streetRaceWaypoints_; }
    const std::vector<Vec3>& quickRaceWaypoints() const { return quickRaceWaypoints_; }
    const std::vector<Vec3>& checkpointRoute() const { return checkpointRoute_; }
    const std::vector<StuntCheckpoint>& stuntCheckpoints() const { return stuntCheckpoints_; }
    const std::vector<ParkingBay>& parkingBays() const { return parkingBays_; }
    const std::vector<AABB>& colliders() const { return colliders_; }
    const std::vector<RoadSegment>& roadSegments() const { return roads_; }
    float signalTimer() const { return signalTimer_; }
    uint32_t worldVersion() const { return version_; }

private:
    void addCollider(const AABB& box, bool blockElevated = false);
    void addRoadVisual(const Vec3& a, const Vec3& b, float width, TexId tex, bool isCircuit = false, bool isDirt = false, bool addKerbs = true);
    void buildGroundAndRoads();
    void buildFlyoverAndUnderpass();
    void buildResidentialDistrict();
    void buildMarketDistrict();
    void buildCityCentreDistrict();
    void buildIndustrialDistrict();
    void buildVillageOutskirts();
    void buildPetrolStations();
    void buildRacingCircuit();
    void buildStuntAndParkourArena();
    void buildParkingLot();
    void buildStreetProps();
    void buildTrafficGraph();
    void buildPedestrianPaths();
    void buildLandmarks();

    std::vector<CpuMesh> staticMeshes_;
    std::vector<InstancedPropGroup> instancedGroups_;
    std::vector<ElevationRamp> ramps_;
    struct FlatDeck { AABB box; float y; float grip; float roughness; };
    std::vector<FlatDeck> decks_;
    std::vector<AABB> colliders_;
    std::vector<RoadSegment> roads_;
    std::vector<PoiLandmark> pois_;
    std::vector<TrafficLaneNode> trafficNodes_;
    std::vector<PedestrianPath> pedestrianPaths_;
    std::vector<Vec3> circuitWaypoints_;
    std::vector<Vec3> streetRaceWaypoints_;
    std::vector<Vec3> quickRaceWaypoints_;
    std::vector<Vec3> checkpointRoute_;
    std::vector<StuntCheckpoint> stuntCheckpoints_;
    std::vector<ParkingBay> parkingBays_;
    float signalTimer_ = 0.0f;
    uint32_t version_ = 1;
};

} // namespace isd
