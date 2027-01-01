#pragma once

#include <vector>
#include "../math/math.hpp"
#include "../core/types.hpp"
#include "../graphics/mesh.hpp"
#include "../graphics/textures.hpp"

namespace isd {

struct BuildingBatchItem {
    Mat4 model;
    Vec4 color;
    Vec3 center;
    float radius;
};

struct SignalPole {
    Vec3 pos;
    float yaw;
    bool axisZ; // true = controls traffic moving along Z
};

struct StreetLight {
    Vec3 pos;
    float yaw;
    Vec3 bulbPos;
    bool onFlyover = false;
};

struct RoadCollider {
    AABB box;
    bool ignoreAboveY = false;
    float maxY = 100.0f;
};

struct StaticVehicleProp {
    Mat4 model;
    Vec4 color;
    int vehicleSpecId;
};

struct PedestrianProp {
    Vec3 basePos;
    Vec3 pos;
    float dir;
    float walkRange;
    float speed;
    float phase;
    Vec4 shirtColor;
};

class CityWorld {
public:
    void build();
    void destroy();
    void update(float dt);

    // Height query supporting flat roads, elevated NH44 flyover + ramps, and East-West underpass!
    float getGroundHeight(float x, float z, float refY) const;
    bool isOnFlyoverDeck(float x, float z, float refY) const;
    bool isInUnderpass(float x, float z) const;

    // Fast spatial-hashed collision resolution against buildings, flyover piers, dividers, parked cars
    bool resolveCircleCollision(float x, float y, float z, float radius, Vec3& outPush) const;

    // Traffic signal phase helper: returns true if green for given axis at world time
    bool isSignalGreen(bool axisZ) const;
    int getSignalState(bool axisZ) const; // 0=green, 1=amber, 2=red

    // City geometry accessors for Renderer
    const GpuMesh& groundMesh() const { return groundMesh_; }
    const GpuMesh& roadMesh() const { return roadMesh_; }
    const GpuMesh& highwayMesh() const { return highwayMesh_; }
    const GpuMesh& parkingMesh() const { return parkingMesh_; }
    const GpuMesh& sidewalkMesh() const { return sidewalkMesh_; }
    const GpuMesh& concreteMesh() const { return concreteMesh_; }
    const GpuMesh& curbMesh() const { return curbMesh_; }
    const GpuMesh& petrolSignMesh() const { return petrolSignMesh_; }
    const GpuMesh& roadSignMesh() const { return roadSignMesh_; }

    // Instanced city asset meshes
    const GpuMesh& aptWarmMesh() const { return aptUnitMesh_; }
    const GpuMesh& glassTowerMesh() const { return glassUnitMesh_; }
    const GpuMesh& shopUnitMesh() const { return shopUnitMesh_; }
    const GpuMesh& treeTrunkMesh() const { return treeTrunkMesh_; }
    const GpuMesh& treeCrownMesh() const { return treeCrownMesh_; }
    const GpuMesh& lampPostMesh() const { return lampPostMesh_; }
    const GpuMesh& lampBulbMesh() const { return lampBulbMesh_; }
    const GpuMesh& lightConeMesh() const { return lightConeMesh_; }
    const GpuMesh& stallMesh() const { return stallMesh_; }
    const GpuMesh& personMesh() const { return personMesh_; }
    const GpuMesh& signalHousingMesh() const { return signalHousingMesh_; }
    const GpuMesh& bulbSphereMesh() const { return bulbSphereMesh_; }

    const std::vector<BuildingBatchItem>& aptWarmItems() const { return aptWarmItems_; }
    const std::vector<BuildingBatchItem>& aptBlueItems() const { return aptBlueItems_; }
    const std::vector<BuildingBatchItem>& glassTowerItems() const { return glassTowerItems_; }
    const std::vector<BuildingBatchItem>& shopItems() const { return shopItems_; }
    const std::vector<BuildingBatchItem>& treeTrunks() const { return treeTrunks_; }
    const std::vector<BuildingBatchItem>& treeCrowns() const { return treeCrowns_; }
    const std::vector<BuildingBatchItem>& stalls() const { return stalls_; }
    const std::vector<StreetLight>& streetLights() const { return streetLights_; }
    const std::vector<SignalPole>& signalPoles() const { return signalPoles_; }
    const std::vector<StaticVehicleProp>& parkedVehicles() const { return parkedVehicles_; }
    const std::vector<PedestrianProp>& pedestrians() const { return pedestrians_; }
    const std::vector<PoiLandmark>& landmarks() const { return landmarks_; }

    const PoiLandmark* findNearestPetrolStation(const Vec3& p, float maxDist) const;
    int findNearbyPoi(const Vec3& p, float maxDist) const;

    // Spatial hash query size
    static constexpr float WORLD_HALF = 600.0f;
    static constexpr float FLYOVER_HEIGHT = 6.5f;
    static constexpr float UNDERPASS_DEPTH = -4.0f;

private:
    void addCollider(const AABB& box, bool ignoreAboveY = false, float maxY = 100.0f);
    void buildRoadNetwork();
    void buildFlyoverAndUnderpass();
    void buildDistricts();
    void buildPetrolStation(float cx, float cz, float yaw);
    void buildParkingLot();
    void buildStreetProps();
    void buildLandmarks();
    void buildInstancedUnitMeshes();

    // Static merged meshes
    GpuMesh groundMesh_;
    GpuMesh roadMesh_;
    GpuMesh highwayMesh_;
    GpuMesh parkingMesh_;
    GpuMesh sidewalkMesh_;
    GpuMesh concreteMesh_;
    GpuMesh curbMesh_;
    GpuMesh petrolSignMesh_;
    GpuMesh roadSignMesh_;

    // Instanced unit meshes
    GpuMesh aptUnitMesh_;
    GpuMesh glassUnitMesh_;
    GpuMesh shopUnitMesh_;
    GpuMesh treeTrunkMesh_;
    GpuMesh treeCrownMesh_;
    GpuMesh lampPostMesh_;
    GpuMesh lampBulbMesh_;
    GpuMesh lightConeMesh_;
    GpuMesh stallMesh_;
    GpuMesh personMesh_;
    GpuMesh signalHousingMesh_;
    GpuMesh bulbSphereMesh_;

    std::vector<BuildingBatchItem> aptWarmItems_;
    std::vector<BuildingBatchItem> aptBlueItems_;
    std::vector<BuildingBatchItem> glassTowerItems_;
    std::vector<BuildingBatchItem> shopItems_;
    std::vector<BuildingBatchItem> treeTrunks_;
    std::vector<BuildingBatchItem> treeCrowns_;
    std::vector<BuildingBatchItem> stalls_;
    std::vector<StreetLight> streetLights_;
    std::vector<SignalPole> signalPoles_;
    std::vector<StaticVehicleProp> parkedVehicles_;
    std::vector<PedestrianProp> pedestrians_;
    std::vector<PoiLandmark> landmarks_;

    // Spatial hash for collisions (cell = 40m)
    static constexpr int GRID_DIM = 32;
    static constexpr float CELL_SIZE = 40.0f;
    std::vector<RoadCollider> colliders_;
    std::vector<int> gridBuckets_[GRID_DIM * GRID_DIM];

    float signalClock_ = 0.0f;
};

} // namespace isd
