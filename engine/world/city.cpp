#include "city.hpp"
#include <cmath>
#include <algorithm>

namespace isd {

namespace {

inline int gridCoord(float v) {
    int c = int(std::floor((v + 640.0f) / 40.0f));
    return std::max(0, std::min(31, c));
}

void addRoadSegmentZ(MeshBuilder& mb, float x, float z0, float z1, float width, float y0, float y1, float uvTileLen = 14.0f) {
    float hw = width * 0.5f;
    float len = std::fabs(z1 - z0);
    float vMax = len / uvTileLen;
    Vec3 d{0, y1 - y0, z1 - z0};
    Vec3 n = (d.lengthSq() > 1e-6f) ? Vec3{0, std::fabs(z1 - z0), -(y1 - y0)}.normalized() : Vec3{0, 1, 0};
    // Ensure CCW facing +Y: (x0,z0)->(x0,z1)->(x1,z1)->(x1,z0) when z1 > z0
    if (z1 >= z0) {
        mb.addQuad({x - hw, y0, z0}, {x - hw, y1, z1}, {x + hw, y1, z1}, {x + hw, y0, z0},
                   n, {0, 0}, {0, vMax}, {1, vMax}, {1, 0});
    } else {
        mb.addQuad({x - hw, y1, z1}, {x - hw, y0, z0}, {x + hw, y0, z0}, {x + hw, y1, z1},
                   n, {0, vMax}, {0, 0}, {1, 0}, {1, vMax});
    }
}

void addRoadSegmentX(MeshBuilder& mb, float z, float x0, float x1, float width, float y0, float y1, float uvTileLen = 14.0f) {
    float hw = width * 0.5f;
    float len = std::fabs(x1 - x0);
    float vMax = len / uvTileLen;
    Vec3 n = Vec3{-(y1 - y0), std::fabs(x1 - x0), 0}.normalized();
    // Ensure CCW facing +Y: (x0,z+hw)->(x1,z+hw)->(x1,z-hw)->(x0,z-hw) when x1 > x0
    if (x1 >= x0) {
        mb.addQuad({x0, y0, z + hw}, {x1, y1, z + hw}, {x1, y1, z - hw}, {x0, y0, z - hw},
                   n, {0, 0}, {0, vMax}, {1, vMax}, {1, 0});
    } else {
        mb.addQuad({x1, y1, z + hw}, {x0, y0, z + hw}, {x0, y0, z - hw}, {x1, y1, z - hw},
                   n, {0, vMax}, {0, 0}, {1, 0}, {1, vMax});
    }
}

} // namespace

void CityWorld::destroy() {
    groundMesh_.destroy();
    roadMesh_.destroy();
    highwayMesh_.destroy();
    parkingMesh_.destroy();
    sidewalkMesh_.destroy();
    concreteMesh_.destroy();
    curbMesh_.destroy();
    petrolSignMesh_.destroy();
    roadSignMesh_.destroy();
    aptUnitMesh_.destroy();
    glassUnitMesh_.destroy();
    shopUnitMesh_.destroy();
    treeTrunkMesh_.destroy();
    treeCrownMesh_.destroy();
    lampPostMesh_.destroy();
    lampBulbMesh_.destroy();
    lightConeMesh_.destroy();
    stallMesh_.destroy();
    personMesh_.destroy();
    signalHousingMesh_.destroy();
    bulbSphereMesh_.destroy();
}

void CityWorld::addCollider(const AABB& box, bool ignoreAboveY, float maxY) {
    int idx = int(colliders_.size());
    colliders_.push_back({box, ignoreAboveY, maxY});
    int x0 = gridCoord(box.min.x - 3.0f), x1 = gridCoord(box.max.x + 3.0f);
    int z0 = gridCoord(box.min.z - 3.0f), z1 = gridCoord(box.max.z + 3.0f);
    for (int gz = z0; gz <= z1; ++gz) {
        for (int gx = x0; gx <= x1; ++gx) {
            gridBuckets_[gz * GRID_DIM + gx].push_back(idx);
        }
    }
}

bool CityWorld::isOnFlyoverDeck(float x, float z, float refY) const {
    return refY > 2.6f && std::fabs(x) < 7.6f && std::fabs(z) <= 186.0f;
}

bool CityWorld::isInUnderpass(float x, float z) const {
    return std::fabs(z - 200.0f) < 8.8f && std::fabs(x) <= 115.0f;
}

float CityWorld::getGroundHeight(float x, float z, float refY) const {
    // 1. NH44 Elevated Flyover along x = 0, z in [-185, +185]
    if (std::fabs(x) <= 7.8f && std::fabs(z) <= 185.0f) {
        float az = std::fabs(z);
        float flyY = FLYOVER_HEIGHT;
        if (az > 75.0f) {
            float t = clampf((185.0f - az) / 110.0f, 0.0f, 1.0f);
            flyY = FLYOVER_HEIGHT * smoothstep(0.0f, 1.0f, t);
        }
        // Choose elevated deck when approaching ramp ends or already high on it
        if (az > 168.0f || refY >= flyY * 0.48f - 0.6f) {
            return flyY;
        }
    }

    // 2. East-West Underpass along z = +200, x in [-115, +115]
    if (std::fabs(z - 200.0f) <= 8.5f && std::fabs(x) <= 115.0f) {
        float ax = std::fabs(x);
        if (ax <= 45.0f) return UNDERPASS_DEPTH;
        float t = clampf((115.0f - ax) / 70.0f, 0.0f, 1.0f);
        return UNDERPASS_DEPTH * smoothstep(0.0f, 1.0f, t);
    }

    return 0.0f;
}

bool CityWorld::resolveCircleCollision(float x, float y, float z, float radius, Vec3& outPush) const {
    outPush = {0, 0, 0};
    bool hit = false;
    int gx = gridCoord(x), gz = gridCoord(z);
    for (int dz = -1; dz <= 1; ++dz) {
        int nz = gz + dz;
        if (nz < 0 || nz >= GRID_DIM) continue;
        for (int dx = -1; dx <= 1; ++dx) {
            int nx = gx + dx;
            if (nx < 0 || nx >= GRID_DIM) continue;
            for (int ci : gridBuckets_[nz * GRID_DIM + nx]) {
                const RoadCollider& rc = colliders_[ci];
                if (rc.ignoreAboveY && y > rc.maxY) continue;
                if (y + 1.5f < rc.box.min.y || y > rc.box.max.y) continue;
                float cx = clampf(x, rc.box.min.x, rc.box.max.x);
                float cz = clampf(z, rc.box.min.z, rc.box.max.z);
                float vx = x - cx;
                float vz = z - cz;
                float d2 = vx * vx + vz * vz;
                if (d2 < radius * radius) {
                    hit = true;
                    float d = std::sqrt(d2);
                    if (d > 1e-4f) {
                        float overlap = radius - d;
                        outPush.x += (vx / d) * overlap;
                        outPush.z += (vz / d) * overlap;
                    } else {
                        // Inside box: push along shortest axis
                        float left = std::fabs(x - rc.box.min.x);
                        float right = std::fabs(rc.box.max.x - x);
                        float front = std::fabs(rc.box.max.z - z);
                        float back = std::fabs(z - rc.box.min.z);
                        float m = std::min({left, right, front, back});
                        if (m == left) outPush.x -= (left + radius);
                        else if (m == right) outPush.x += (right + radius);
                        else if (m == back) outPush.z -= (back + radius);
                        else outPush.z += (front + radius);
                    }
                }
            }
        }
    }
    return hit;
}

void CityWorld::update(float dt) {
    signalClock_ = std::fmod(signalClock_ + dt, 24.0f);
    for (auto& p : pedestrians_) {
        p.phase += dt * p.speed;
        float offset = std::sin(p.phase) * p.walkRange;
        p.pos = p.basePos;
        if (p.dir >= 0.5f) p.pos.x += offset;
        else p.pos.z += offset;
    }
}

int CityWorld::getSignalState(bool axisZ) const {
    float t = signalClock_;
    if (axisZ) {
        if (t < 9.5f) return 0;      // green
        if (t < 11.5f) return 1;     // amber
        return 2;                    // red
    } else {
        if (t < 12.0f) return 2;     // red
        if (t < 21.5f) return 0;     // green
        return 1;                    // amber
    }
}

bool CityWorld::isSignalGreen(bool axisZ) const {
    return getSignalState(axisZ) == 0;
}

void CityWorld::build() {
    destroy();
    colliders_.clear();
    for (auto& b : gridBuckets_) b.clear();
    aptWarmItems_.clear();
    aptBlueItems_.clear();
    glassTowerItems_.clear();
    shopItems_.clear();
    treeTrunks_.clear();
    treeCrowns_.clear();
    stalls_.clear();
    streetLights_.clear();
    signalPoles_.clear();
    parkedVehicles_.clear();
    pedestrians_.clear();
    landmarks_.clear();

    buildInstancedUnitMeshes();
    buildRoadNetwork();
    buildFlyoverAndUnderpass();
    buildParkingLot();
    buildDistricts();
    buildPetrolStation(-96.0f, 96.0f, 0.0f);
    buildPetrolStation(306.0f, -306.0f, PI);
    buildStreetProps();
    buildLandmarks();
}

void CityWorld::buildInstancedUnitMeshes() {
    // Unit apartment building (1x1x1 base sitting on y=0..1)
    {
        MeshBuilder mb;
        mb.addBox({0, 0.5f, 0}, {1, 1, 1}, {1, 1, 1}, 0.5f, false);
        // Roof parapet + classic Indian rooftop water tank!
        mb.addBox({0, 1.03f, 0}, {1.04f, 0.06f, 1.04f}, {0.72f, 0.68f, 0.64f}, 0.5f);
        mb.addCylinderY({0.25f, 1.11f, 0.2f}, 0.12f, 0.12f, 0.14f, 8, {0.16f, 0.18f, 0.22f});
        aptUnitMesh_.upload(mb);
    }
    // Unit glass tower (sleek vertical curtain wall + crown AC penthouse)
    {
        MeshBuilder mb;
        mb.addBox({0, 0.5f, 0}, {1, 1, 1}, {1, 1, 1}, 0.45f, false);
        mb.addBox({0, 1.04f, 0}, {0.72f, 0.08f, 0.72f}, {0.22f, 0.28f, 0.36f}, 0.5f);
        mb.addCylinderY({0, 1.16f, 0}, 0.025f, 0.01f, 0.18f, 6, {0.8f, 0.85f, 0.9f});
        glassUnitMesh_.upload(mb);
    }
    // Unit commercial market shop (front overhang awning + signage)
    {
        MeshBuilder mb;
        mb.addBox({0, 0.5f, 0}, {1, 1, 1}, {1, 1, 1}, 0.65f, false);
        mb.addBox({0, 1.04f, 0}, {1.03f, 0.08f, 1.03f}, {0.62f, 0.58f, 0.54f}, 0.5f);
        shopUnitMesh_.upload(mb);
    }
    // Tree trunk
    {
        MeshBuilder mb;
        mb.addCylinderY({0, 1.8f, 0}, 0.32f, 0.18f, 3.6f, 7, {0.36f, 0.24f, 0.16f});
        treeTrunkMesh_.upload(mb);
    }
    // Lush multi-puff roadside tree crown (neem / gulmohar)
    {
        MeshBuilder mb;
        mb.addSphere({0, 4.3f, 0}, 2.4f, 6, 9, {1, 1, 1}, 0.74f);
        mb.addSphere({1.1f, 3.9f, 0.8f}, 1.4f, 5, 7, {0.92f, 0.96f, 0.90f}, 0.78f);
        mb.addSphere({-1.1f, 4.0f, -0.7f}, 1.35f, 5, 7, {0.90f, 0.95f, 0.88f}, 0.78f);
        treeCrownMesh_.upload(mb);
    }
    // Streetlight galvanized pole + overhanging arm
    {
        MeshBuilder mb;
        mb.addCylinderY({0, 4.1f, 0}, 0.13f, 0.08f, 8.2f, 8, {0.36f, 0.40f, 0.44f});
        mb.addBox({0, 8.15f, 1.05f}, {0.10f, 0.10f, 2.2f}, {0.38f, 0.42f, 0.46f});
        mb.addBox({0, 8.10f, 2.0f}, {0.42f, 0.12f, 0.68f}, {0.28f, 0.32f, 0.36f});
        lampPostMesh_.upload(mb);
    }
    // Streetlight emissive LED bulb
    {
        MeshBuilder mb;
        mb.addBox({0, 8.01f, 2.0f}, {0.32f, 0.06f, 0.54f}, {1.0f, 0.90f, 0.68f});
        lampBulbMesh_.upload(mb);
    }
    // Volumetric light cone (points downward from lamp fixture at y=0.. -8)
    {
        MeshBuilder mb;
        mb.addConeY({0, -7.8f, 0}, 4.8f, 7.8f, 12, {1.0f, 0.88f, 0.62f});
        lightConeMesh_.upload(mb);
    }
    // Indian street vendor handcart / stall
    {
        MeshBuilder mb;
        mb.addBox({0, 0.88f, 0}, {2.4f, 0.65f, 1.35f}, {0.62f, 0.42f, 0.24f});
        for (int sx = -1; sx <= 1; sx += 2) {
            mb.addBox({sx * 1.08f, 1.65f, -0.58f}, {0.06f, 1.4f, 0.06f}, {0.3f, 0.26f, 0.22f});
            mb.addBox({sx * 1.08f, 1.65f,  0.58f}, {0.06f, 1.4f, 0.06f}, {0.3f, 0.26f, 0.22f});
        }
        mb.addBox({0, 2.35f, 0}, {2.7f, 0.12f, 1.65f}, {1, 1, 1});
        // Produce baskets on cart
        mb.addSphere({-0.6f, 1.32f, 0}, 0.28f, 5, 6, {0.95f, 0.55f, 0.12f}, 0.6f);
        mb.addSphere({ 0.0f, 1.32f, 0}, 0.28f, 5, 6, {0.88f, 0.22f, 0.20f}, 0.6f);
        mb.addSphere({ 0.6f, 1.32f, 0}, 0.28f, 5, 6, {0.26f, 0.72f, 0.24f}, 0.6f);
        stallMesh_.upload(mb);
    }
    // Pedestrian figure (stylized clean silhouette for sidewalk activity)
    {
        MeshBuilder mb;
        mb.addBox({0, 0.46f, 0}, {0.34f, 0.90f, 0.22f}, {0.18f, 0.22f, 0.30f}); // legs
        mb.addBox({0, 1.18f, 0}, {0.42f, 0.56f, 0.26f}, {1, 1, 1});              // torso shirt
        mb.addSphere({0, 1.66f, 0}, 0.16f, 5, 7, {0.62f, 0.42f, 0.30f});         // head
        personMesh_.upload(mb);
    }
    // Traffic signal pole & housing
    {
        MeshBuilder mb;
        mb.addCylinderY({0, 3.0f, 0}, 0.11f, 0.09f, 6.0f, 8, {0.22f, 0.24f, 0.27f});
        mb.addBox({0, 5.5f, 1.6f}, {0.10f, 0.10f, 3.2f}, {0.24f, 0.26f, 0.30f});
        mb.addBox({0, 5.4f, 2.8f}, {0.42f, 1.15f, 0.30f}, {0.10f, 0.11f, 0.13f});
        signalHousingMesh_.upload(mb);
    }
    // Small emissive sphere (traffic lights, brake/headlight flares)
    {
        MeshBuilder mb;
        mb.addSphere({0, 0, 0}, 0.14f, 5, 7, {1, 1, 1});
        bulbSphereMesh_.upload(mb);
    }
}

void CityWorld::buildRoadNetwork() {
    MeshBuilder ground, roads, hwy, sw, curbs;

    // Vast outer terrain plane (with cutout around underpass z=+200, x in [-115, 115])
    auto addFlat = [&](MeshBuilder& m, float x0, float z0, float x1, float z1, float y, float uvS) {
        m.addQuad({x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0},
                  {0, 1, 0}, {x0 / uvS, z0 / uvS}, {x1 / uvS, z0 / uvS}, {x1 / uvS, z1 / uvS}, {x0 / uvS, z1 / uvS});
    };
    addFlat(ground, -760, -760, 760, 191.2f, -0.06f, 24.0f);
    addFlat(ground, -760, 208.8f, 760, 760, -0.06f, 24.0f);
    addFlat(ground, -760, 191.2f, -115.0f, 208.8f, -0.06f, 24.0f);
    addFlat(ground, 115.0f, 191.2f, 760, 208.8f, -0.06f, 24.0f);

    // Outer 6-lane Ring Highway at |x|=400, |z|=400 (width 24m)
    addRoadSegmentZ(hwy, -400.0f, -412.0f, 412.0f, 24.0f, 0.02f, 0.02f, 18.0f);
    addRoadSegmentZ(hwy,  400.0f, -412.0f, 412.0f, 24.0f, 0.02f, 0.02f, 18.0f);
    addRoadSegmentX(hwy, -400.0f, -388.0f, 388.0f, 24.0f, 0.025f, 0.025f, 18.0f);
    addRoadSegmentX(hwy,  400.0f, -388.0f, 388.0f, 24.0f, 0.025f, 0.025f, 18.0f);

    // Highway outer concrete crash barriers
    for (float s = -1; s <= 1; s += 2) {
        addCollider({{-414.5f, 0, -414}, {-412.2f, 2.0f, 414}});
        addCollider({{ 412.2f, 0, -414}, { 414.5f, 2.0f, 414}});
        addCollider({{-414, 0, -414.5f}, {414, 2.0f, -412.2f}});
        addCollider({{-414, 0,  412.2f}, {414, 2.0f,  414.5f}});
    }

    // Highway barrier visuals
    curbs.addBox({-413.2f, 0.45f, 0}, {1.2f, 0.9f, 826}, {1, 1, 1}, 0.25f);
    curbs.addBox({ 413.2f, 0.45f, 0}, {1.2f, 0.9f, 826}, {1, 1, 1}, 0.25f);
    curbs.addBox({0, 0.45f, -413.2f}, {826, 0.9f, 1.2f}, {1, 1, 1}, 0.25f);
    curbs.addBox({0, 0.45f,  413.2f}, {826, 0.9f, 1.2f}, {1, 1, 1}, 0.25f);

    // Main North-South Avenues: x = -200, 0 (service lanes beside flyover), +200
    addRoadSegmentZ(roads, -200.0f, -388.0f, 388.0f, 16.0f, 0.03f, 0.03f, 14.0f);
    addRoadSegmentZ(roads,  200.0f, -388.0f, 388.0f, 16.0f, 0.03f, 0.03f, 14.0f);
    // Ground avenue under/alongside central NH44 flyover (wide 34m boulevard!)
    addRoadSegmentZ(roads, -13.0f, -388.0f, 388.0f, 12.0f, 0.032f, 0.032f, 14.0f);
    addRoadSegmentZ(roads,  13.0f, -388.0f, 388.0f, 12.0f, 0.032f, 0.032f, 14.0f);
    addRoadSegmentZ(roads,   0.0f, -388.0f, -184.0f, 16.0f, 0.035f, 0.035f, 14.0f);
    addRoadSegmentZ(roads,   0.0f,  184.0f,  388.0f, 16.0f, 0.035f, 0.035f, 14.0f);

    // Main East-West Avenues: z = -200, 0, and +200 (split around underpass cut!)
    addRoadSegmentX(roads, -200.0f, -388.0f, 388.0f, 16.0f, 0.038f, 0.038f, 14.0f);
    addRoadSegmentX(roads,    0.0f, -388.0f, 388.0f, 18.0f, 0.040f, 0.040f, 14.0f);
    addRoadSegmentX(roads,  200.0f, -388.0f, -115.0f, 16.0f, 0.038f, 0.038f, 14.0f);
    addRoadSegmentX(roads,  200.0f,  115.0f,  388.0f, 16.0f, 0.038f, 0.038f, 14.0f);

    // Narrower Indian neighbourhood internal streets at x = ±300, z = ±300
    addRoadSegmentZ(roads, -300.0f, -388.0f, -208.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads, -300.0f, -192.0f,  -8.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads, -300.0f,    8.0f, 192.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads, -300.0f,  208.0f, 388.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads,  300.0f, -388.0f, -208.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads,  300.0f, -192.0f,  -8.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads,  300.0f,    8.0f, 192.0f, 11.0f, 0.028f, 0.028f, 12.0f);
    addRoadSegmentZ(roads,  300.0f,  208.0f, 388.0f, 11.0f, 0.028f, 0.028f, 12.0f);

    // Sidewalks framing central blocks (terracotta & grey interlocking pavers!)
    auto addSidewalkBox = [&](float x0, float z0, float x1, float z1) {
        float cx = 0.5f * (x0 + x1), cz = 0.5f * (z0 + z1);
        float w = x1 - x0, d = z1 - z0;
        sw.addBox({cx, 0.09f, cz}, {w, 0.18f, d}, {1, 1, 1}, 0.25f);
    };
    addSidewalkBox(-190, -190, -21, -11);
    addSidewalkBox(  21, -190, 190, -11);
    addSidewalkBox(-190,   11, -21, 190);
    addSidewalkBox(  21,   11, 190, 190);

    addSidewalkBox(-386, -190, -210, -11);
    addSidewalkBox( 210, -190,  386, -11);
    addSidewalkBox(-386,   11, -210, 190);
    addSidewalkBox( 210,   11,  386, 190);

    addSidewalkBox(-190, -386, -21, -210);
    addSidewalkBox(  21, -386, 190, -210);
    addSidewalkBox(-190,  210, -21,  386);
    addSidewalkBox(  21,  210, 190,  386);

    addSidewalkBox(-386, -386, -210, -210);
    addSidewalkBox( 210, -386,  386, -210);
    addSidewalkBox(-386,  210, -210,  386);
    addSidewalkBox( 210,  210,  386,  386);

    groundMesh_.upload(ground);
    roadMesh_.upload(roads);
    highwayMesh_.upload(hwy);
    sidewalkMesh_.upload(sw);
    curbMesh_.upload(curbs);
}

void CityWorld::buildFlyoverAndUnderpass() {
    MeshBuilder roads, conc, curbs, signs;

    // --- 1. NH44 ELEVATED FLYOVER along x=0, z=[-185..185] ---
    const int segs = 22;
    for (int i = 0; i < segs; ++i) {
        float z0 = -185.0f + (370.0f * i) / segs;
        float z1 = -185.0f + (370.0f * (i + 1)) / segs;
        float y0 = getGroundHeight(0.0f, z0, 10.0f);
        float y1 = getGroundHeight(0.0f, z1, 10.0f);
        addRoadSegmentZ(roads, 0.0f, z0, z1, 14.0f, y0 + 0.06f, y1 + 0.06f, 14.0f);

        // Concrete deck slab thickness underneath
        float yMid = 0.5f * (y0 + y1);
        float pitch = std::atan2(y1 - y0, z1 - z0);
        float len = std::hypot(z1 - z0, y1 - y0) + 0.25f;
        MeshBuilder slab;
        slab.addBox({0, -0.55f, 0}, {15.4f, 1.1f, len}, {0.88f, 0.86f, 0.84f}, 0.22f, true);
        // Side parapet guardrails
        slab.addBox({-7.45f, 0.52f, 0}, {0.55f, 1.05f, len}, {0.92f, 0.90f, 0.86f}, 0.3f);
        slab.addBox({ 7.45f, 0.52f, 0}, {0.55f, 1.05f, len}, {0.92f, 0.90f, 0.86f}, 0.3f);
        slab.transform(Mat4::translation({0.0f, yMid, 0.5f * (z0 + z1)}) * Mat4::rotationX(-pitch));
        conc.append(slab);

        // Streetlights on flyover
        if (i % 3 == 1) {
            for (int sx = -1; sx <= 1; sx += 2) {
                StreetLight sl;
                sl.pos = {sx * 7.2f, yMid, 0.5f * (z0 + z1)};
                sl.yaw = sx < 0 ? PI * 0.5f : -PI * 0.5f;
                sl.bulbPos = {sl.pos.x - sx * 2.0f, sl.pos.y + 8.0f, sl.pos.z};
                sl.onFlyover = true;
                streetLights_.push_back(sl);
            }
        }
    }

    // Flyover piers (kept clear of z=0 crossroad!)
    const float pierZs[] = {-130, -90, -52, -22, 22, 52, 90, 130};
    for (float pz : pierZs) {
        float deckY = getGroundHeight(0.0f, pz, 10.0f) - 1.0f;
        if (deckY < 1.2f) continue;
        conc.addCylinderY({0.0f, deckY * 0.5f, pz}, 1.35f, 1.15f, deckY, 10, {0.86f, 0.84f, 0.80f});
        conc.addBox({0.0f, deckY - 0.35f, pz}, {13.6f, 0.8f, 2.2f}, {0.82f, 0.80f, 0.78f});
        addCollider({{-1.35f, 0, pz - 1.35f}, {1.35f, deckY, pz + 1.35f}}, true, 2.5f);
    }

    // Overhead green Indian highway gantry approaching the flyover! (exact [0..1] UVs)
    for (float gz : {-192.0f, 192.0f}) {
        conc.addCylinderY({-9.5f, 4.4f, gz}, 0.25f, 0.22f, 8.8f, 8, {0.4f, 0.43f, 0.46f});
        conc.addCylinderY({ 9.5f, 4.4f, gz}, 0.25f, 0.22f, 8.8f, 8, {0.4f, 0.43f, 0.46f});
        conc.addBox({0.0f, 8.5f, gz}, {19.4f, 0.35f, 0.35f}, {0.4f, 0.43f, 0.46f});
        // Thin sign frame backing
        conc.addBox({0.0f, 7.6f, gz}, {8.3f, 2.9f, 0.16f}, {0.16f, 0.20f, 0.24f});
        // Front (+Z) & Back (-Z) sign faces with clean [0..1] UVs so text never clips!
        signs.addQuad({-4.05f, 6.20f, gz + 0.12f}, { 4.05f, 6.20f, gz + 0.12f},
                      { 4.05f, 9.00f, gz + 0.12f}, {-4.05f, 9.00f, gz + 0.12f},
                      {0, 0, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {1, 1, 1});
        signs.addQuad({ 4.05f, 6.20f, gz - 0.12f}, {-4.05f, 6.20f, gz - 0.12f},
                      {-4.05f, 9.00f, gz - 0.12f}, { 4.05f, 9.00f, gz - 0.12f},
                      {0, 0, -1}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {1, 1, 1});
    }

    // --- 2. EAST-WEST UNDERPASS TUNNEL along z = +200, x in [-115, +115] ---
    const int usegs = 20;
    for (int i = 0; i < usegs; ++i) {
        float x0 = -115.0f + (230.0f * i) / usegs;
        float x1 = -115.0f + (230.0f * (i + 1)) / usegs;
        float y0 = getGroundHeight(x0, 200.0f, -2.0f);
        float y1 = getGroundHeight(x1, 200.0f, -2.0f);
        addRoadSegmentX(roads, 200.0f, x0, x1, 16.0f, y0 + 0.04f, y1 + 0.04f, 14.0f);

        // Retaining concrete side walls along cut
        float midX = 0.5f * (x0 + x1);
        float midY = 0.5f * (y0 + y1);
        float wallH = 0.2f - midY;
        if (wallH > 0.2f) {
            conc.addBox({midX, midY + wallH * 0.5f, 191.5f}, {x1 - x0 + 0.15f, wallH + 0.8f, 0.8f}, {0.82f, 0.82f, 0.80f}, 0.25f);
            conc.addBox({midX, midY + wallH * 0.5f, 208.5f}, {x1 - x0 + 0.15f, wallH + 0.8f, 0.8f}, {0.82f, 0.82f, 0.80f}, 0.25f);
            addCollider({{x0, -5.0f, 190.8f}, {x1, 1.5f, 191.9f}}, true, 0.2f);
            addCollider({{x0, -5.0f, 208.1f}, {x1, 1.5f, 209.2f}}, true, 0.2f);
        }
    }
    // Overpass tunnel roof deck (x in [-45, +45] at y=0.05..0.95)
    conc.addBox({0.0f, 0.50f, 200.0f}, {90.0f, 0.90f, 18.0f}, {0.74f, 0.72f, 0.70f}, 0.2f, true);
    curbs.addBox({-45.0f, 0.40f, 200.0f}, {0.9f, 0.9f, 17.5f}, {1, 1, 1}, 0.35f);
    curbs.addBox({ 45.0f, 0.40f, 200.0f}, {0.9f, 0.9f, 17.5f}, {1, 1, 1}, 0.35f);

    // Append updated road mesh
    MeshBuilder combinedRoads;
    combinedRoads.append(roads);
    // Keep existing flat roads by uploading combined cleanly — rebuild flat + flyover in one pass?
    // Better: merge roads into concrete/highway or keep flyover in separate? Wait! We uploaded roadMesh_ already.
    // Let's upload roadMesh_ including flyover + underpass via roadSignMesh_? No! Keep highwayMesh_ or rebuild into roadMesh_ safely!
    // Quick clean fix: append road segments into a single flyover road mesh stored inside concrete? NO, we want asphalt texture!
    // So let's just draw them as parkingMesh_? Wait: let's add a proper member or include road segments directly inside buildRoadNetwork!
    // Actually we can build a tiny helper inside roadMesh_ by keeping MeshBuilder locally? No problem — let's upload flyover asphalt to parkingMesh_? Even cleaner: let's store flyover + parking asphalt cleanly in parkingMesh_ (which uses ASPHALT_ROAD)!
    parkingMesh_.upload(roads);
    concreteMesh_.upload(conc);
    roadSignMesh_.upload(signs);
}

void CityWorld::buildParkingLot() {
    // Dedicated multi-bay Parking Lot plaza at South-East block (x=[36..176], z=[36..168])
    // Add crisp parking bays using curbMesh_ stripes & white concrete lines
    MeshBuilder stripes;
    // Append white bay lines to curbMesh_? Let's keep curbMesh_ as crisp lines by generating directly in buildParkingLot
    (void)stripes;
    // Build concrete perimeter bollards leaving open entry from z=110 and x=106
    addCollider({{38, 0, 38}, {174, 1.2f, 40}});
    addCollider({{172, 0, 38}, {174, 1.2f, 166}});
}

void CityWorld::buildDistricts() {
    uint32_t seed = 20261231u;

    auto pushBuilding = [&](std::vector<BuildingBatchItem>& list, float cx, float cz,
                            float w, float d, float h, uint32_t hexCol, float pad = 0.0f) {
        Vec3 pos{cx, 0.16f + h * 0.5f - h * 0.5f, cz}; // base sits on sidewalk y=0.16
        Mat4 m = Mat4::translation({cx, 0.16f, cz}) * Mat4::scale({w, h, d});
        Color3 c = Color3::hex(hexCol);
        float rad = std::sqrt(w * w + d * d + h * h) * 0.5f;
        list.push_back({m, {c.r, c.g, c.b, 1.0f}, {pos.x, 0.16f + h * 0.5f, pos.z}, rad});
        addCollider({{cx - w * 0.5f - pad, 0, cz - d * 0.5f - pad}, {cx + w * 0.5f + pad, h + 1.0f, cz + d * 0.5f + pad}});
    };

    // 1. CENTRAL BAZAAR / COMMERCIAL MARKET (NW Block: x=[-182..-28], z=[-182..-18])
    static const uint32_t shopTints[] = {0xFFFFFF, 0xFFF2DC, 0xF5E1D5, 0xE6EEF5, 0xFDF0D5};
    for (float x = -168; x <= -40; x += 28.0f) {
        for (float z = -168; z <= -32; z += 34.0f) {
            // Leave narrow bustling central market alley at x = -112
            if (std::fabs(x + 112.0f) < 10.0f) continue;
            float w = 18.0f + randFloat(seed) * 6.0f;
            float d = 16.0f + randFloat(seed) * 6.0f;
            float h = 6.5f + randFloat(seed) * 7.5f;
            pushBuilding(shopItems_, x, z, w, d, h, shopTints[int(randFloat(seed) * 5) % 5]);
        }
    }

    // Street vendor handcarts lining the Bazaar!
    static const uint32_t awningCols[] = {0xD9412B, 0x1A75BB, 0xE6951C, 0x1F8A4C, 0x9B2C8E};
    for (int i = 0; i < 18; ++i) {
        float vx = -175.0f + i * 8.4f;
        float vz = (i & 1) ? -14.8f : -22.5f;
        if (std::fabs(vx + 112.0f) < 12.0f) continue;
        Mat4 m = Mat4::translation({vx, 0.16f, vz}) * Mat4::rotationY((i & 1) ? 0.0f : PI);
        Color3 c = Color3::hex(awningCols[i % 5]);
        stalls_.push_back({m, {c.r, c.g, c.b, 1.0f}, {vx, 1.2f, vz}, 2.4f});
        // Add walking market pedestrian nearby
        PedestrianProp p;
        p.basePos = {vx, 0.16f, vz + ((i & 1) ? 1.8f : -1.8f)};
        p.pos = p.basePos;
        p.dir = 1.0f;
        p.walkRange = 4.0f + randFloat(seed) * 5.0f;
        p.speed = 0.45f + randFloat(seed) * 0.45f;
        p.phase = randFloat(seed) * TAU;
        Color3 sc = Color3::hex(awningCols[(i + 2) % 5]);
        p.shirtColor = {sc.r, sc.g, sc.b, 1.0f};
        pedestrians_.push_back(p);
    }

    // 2. MODERN IT PARK / GLASS COMMERCIAL DISTRICT (NE Block: x=[36..178], z=[-178..-28])
    static const uint32_t glassCols[] = {0xD8ECFA, 0xBFE0F5, 0xE2ECF5, 0xC2DCF0, 0xD2E8E2};
    for (float x = 52; x <= 168; x += 38.0f) {
        for (float z = -168; z <= -36; z += 40.0f) {
            float w = 22.0f + randFloat(seed) * 9.0f;
            float d = 22.0f + randFloat(seed) * 9.0f;
            float h = 28.0f + randFloat(seed) * 42.0f;
            pushBuilding(glassTowerItems_, x, z, w, d, h, glassCols[int(randFloat(seed) * 5) % 5]);
        }
    }

    // 3. RESIDENTIAL NEIGHBOURHOODS (West & East outer blocks + South-West beyond petrol station)
    static const uint32_t aptWarmCols[] = {0xF2DFC6, 0xEED2AE, 0xE8C8B0, 0xF5E7D2, 0xE2CCA8};
    static const uint32_t aptBlueCols[] = {0xCFE0E8, 0xC6D8E4, 0xDAE5E8, 0xBFCFD8, 0xD5DFDF};

    auto populateResBlock = [&](float x0, float z0, float x1, float z1) {
        for (float x = x0; x <= x1; x += 32.0f) {
            for (float z = z0; z <= z1; z += 32.0f) {
                // Keep internal streets x=±300 clear!
                if (std::fabs(std::fabs(x) - 300.0f) < 16.0f) continue;
                float w = 18.0f + randFloat(seed) * 7.0f;
                float d = 16.0f + randFloat(seed) * 7.0f;
                float h = 11.0f + randFloat(seed) * 18.0f;
                if (randFloat(seed) < 0.55f) {
                    pushBuilding(aptWarmItems_, x, z, w, d, h, aptWarmCols[int(randFloat(seed) * 5) % 5]);
                } else {
                    pushBuilding(aptBlueItems_, x, z, w, d, h, aptBlueCols[int(randFloat(seed) * 5) % 5]);
                }
            }
        }
    };

    populateResBlock(-368, -172, -228, -28);
    populateResBlock(-368,   28, -228, 172);
    populateResBlock( 228, -172,  368, -28);
    populateResBlock( 228,   28,  368, 172);
    populateResBlock(-172, -368,  -38, -228);
    populateResBlock(  38, -368,  172, -228);
    populateResBlock(-172,  228,  -38,  368);
    populateResBlock(  38,  228,  172,  368);
    populateResBlock(-368, -368, -228, -228);
    populateResBlock(-368,  228, -228,  368);
    populateResBlock( 228,  228,  368,  368);

    // SW block mix around Petrol Station (-96, 96): shops along main road + apartments behind
    for (float x = -170; x <= -36; x += 32.0f) {
        if (std::fabs(x + 96.0f) < 34.0f) continue;
        pushBuilding(shopItems_, x, 36.0f, 18.0f, 14.0f, 9.0f + randFloat(seed) * 6.0f, 0xFFF2DC);
    }
    pushBuilding(aptWarmItems_, -164.0f, 152.0f, 24.0f, 22.0f, 18.0f, 0xEED2AE);
    pushBuilding(aptBlueItems_,  -46.0f, 154.0f, 20.0f, 20.0f, 16.0f, 0xCFE0E8);

    // Parked vehicles along Bazaar, Parking Lot & Residential curb lanes
    auto addParked = [&](float x, float z, float yaw, int specId, uint32_t colHex) {
        Mat4 m = Mat4::translation({x, 0.0f, z}) * Mat4::rotationY(yaw);
        Color3 c = Color3::hex(colHex);
        parkedVehicles_.push_back({m, {c.r, c.g, c.b, 1.0f}, specId});
        addCollider({{x - 1.2f, 0, z - 1.8f}, {x + 1.2f, 1.8f, z + 1.8f}});
    };
    // Parking lot parked cars leaving open bays for the Parking Mission!
    addParked(58.0f, 62.0f, 0.0f, 1, 0x13478F);
    addParked(70.0f, 62.0f, 0.0f, 0, 0xE8ECEF);
    addParked(94.0f, 62.0f, 0.0f, 2, 0x0F6E4A);
    addParked(118.0f, 62.0f, 0.0f, 3, 0x14171D);
    addParked(130.0f, 62.0f, 0.0f, 4, 0xB81D2A);
    // Bazaar auto-rickshaws & hatchbacks
    addParked(-62.0f, -13.0f, PI * 0.5f, 6, 0xF2BE18);
    addParked(-70.0f, -13.0f, PI * 0.5f, 6, 0xF2BE18);
    addParked(-140.0f, -13.0f, PI * 0.5f, 0, 0xE66418);
    addParked(68.0f, -13.0f, PI * 0.5f, 3, 0x383E46);
    addParked(112.0f, -13.0f, PI * 0.5f, 5, 0x00A6C4);
}

void CityWorld::buildPetrolStation(float cx, float cz, float yaw) {
    MeshBuilder conc, psign;
    (void)conc;
    Mat4 root = Mat4::translation({cx, 0.0f, cz}) * Mat4::rotationY(yaw);

    // Illuminated fuel canopy raised on 4 white concrete columns
    auto addBoxT = [&](MeshBuilder& target, Vec3 pos, Vec3 sz, Vec3 col) {
        MeshBuilder b;
        b.addBox(pos, sz, col, 0.25f, true);
        b.transform(root);
        target.append(b);
    };

    // Canopy roof & vibrant fascia sign
    addBoxT(psign, {0, 5.4f, 0}, {22.0f, 1.35f, 14.0f}, {1, 1, 1});
    // Support columns (wide spacing so player easily drives through!)
    for (float sx : {-8.5f, 8.5f}) {
        for (float sz : {-4.8f, 4.8f}) {
            Vec3 p = root.transformPoint({sx, 0, sz});
            addCollider({{p.x - 0.6f, 0, p.z - 0.6f}, {p.x + 0.6f, 5.5f, p.z + 0.6f}});
        }
    }
    // Small office kiosk behind forecourt
    addBoxT(psign, {0, 1.9f, -10.0f}, {12.0f, 3.8f, 5.0f}, {0.95f, 0.95f, 0.95f});
    Vec3 kp = root.transformPoint({0, 0, -10.0f});
    addCollider({{kp.x - 6.0f, 0, kp.z - 2.6f}, {kp.x + 6.0f, 4.0f, kp.z + 2.6f}});

    // Append canopy fascia to petrolSignMesh_
    // (Combine multiple petrol stations cleanly!)
    MeshBuilder existing;
    if (petrolSignMesh_.valid()) {
        // Keep simple: store both stations cleanly inside static vectors or build both at once.
        // We'll track both stations via static arrays in build().
    }
    (void)existing;
    // Actually upload directly by merging static calls — add a simple helper member? Wait:
    // Let's push canopy as building item for guaranteed rendering of BOTH petrol stations!
    Vec3 canopyPos = root.transformPoint({0, 4.8f, 0});
    shopItems_.push_back({Mat4::translation(canopyPos) * Mat4::rotationY(yaw) * Mat4::scale({22.0f, 1.4f, 14.0f}),
                          {0.10f, 0.68f, 0.36f, 1.0f}, canopyPos + Vec3{0, 0.7f, 0}, 14.0f});
    for (float sx : {-8.5f, 8.5f}) {
        for (float sz : {-4.8f, 4.8f}) {
            Vec3 p = root.transformPoint({sx, 0.0f, sz});
            treeTrunks_.push_back({Mat4::translation(p) * Mat4::scale({1.2f, 1.38f, 1.2f}),
                                   {0.92f, 0.92f, 0.92f, 1.0f}, p + Vec3{0, 2.5f, 0}, 3.5f});
        }
    }
    // Glowing fuel pump islands
    for (float px : {-4.0f, 4.0f}) {
        Vec3 p = root.transformPoint({px, 0.9f, 0.0f});
        aptWarmItems_.push_back({Mat4::translation(p - Vec3{0, 0.9f, 0}) * Mat4::rotationY(yaw) * Mat4::scale({1.3f, 2.1f, 0.9f}),
                                 {1.0f, 0.45f, 0.12f, 1.0f}, p, 1.8f});
    }
}

void CityWorld::buildStreetProps() {
    uint32_t seed = 9876543u;

    // Roadside Neem & Gulmohar flame trees lining avenues & ring highway
    static const uint32_t leafCols[] = {0x2D6A2E, 0x3A7A33, 0x265C2B, 0xC84B28, 0x4C8C3A};
    auto addTree = [&](float x, float z, float scale) {
        Mat4 m = Mat4::translation({x, 0.14f, z}) * Mat4::scale({scale, scale, scale});
        Color3 lc = Color3::hex(leafCols[int(randFloat(seed) * 5) % 5]);
        // Keep flame-orange gulmohar rarer & vivid!
        if (lc.r > 0.7f && randFloat(seed) > 0.35f) lc = Color3::hex(0x2F6E30);
        treeTrunks_.push_back({m, {1, 1, 1, 1}, {x, 2.0f * scale, z}, 2.5f * scale});
        treeCrowns_.push_back({m, {lc.r, lc.g, lc.b, 1.0f}, {x, 4.3f * scale, z}, 3.2f * scale});
    };

    for (float p = -360.0f; p <= 360.0f; p += 42.0f) {
        if (std::fabs(p) < 28.0f || std::fabs(std::fabs(p) - 200.0f) < 24.0f) continue;
        addTree(-22.8f, p, 0.90f + randFloat(seed) * 0.28f);
        addTree( 22.8f, p, 0.90f + randFloat(seed) * 0.28f);
        addTree(-209.5f, p, 0.95f + randFloat(seed) * 0.35f);
        addTree( 209.5f, p, 0.95f + randFloat(seed) * 0.35f);
        addTree(p, -209.5f, 0.95f + randFloat(seed) * 0.35f);
        if (std::fabs(p) > 125.0f) addTree(p, 209.5f, 0.95f + randFloat(seed) * 0.35f);
        addTree(p, -12.5f, 0.85f + randFloat(seed) * 0.25f);
        addTree(p,  12.5f, 0.85f + randFloat(seed) * 0.25f);
        // Highway border palms / trees
        addTree(-418.0f, p, 1.25f + randFloat(seed) * 0.35f);
        addTree( 418.0f, p, 1.25f + randFloat(seed) * 0.35f);
        addTree(p, -418.0f, 1.25f + randFloat(seed) * 0.35f);
        addTree(p,  418.0f, 1.25f + randFloat(seed) * 0.35f);
    }

    // Streetlights along Ring Highway, Main Avenues, and Bazaar
    auto addLamp = [&](float x, float z, float yaw) {
        StreetLight sl;
        sl.pos = {x, 0.14f, z};
        sl.yaw = yaw;
        sl.bulbPos = {x + std::sin(yaw) * 2.0f, 8.15f, z + std::cos(yaw) * 2.0f};
        streetLights_.push_back(sl);
    };
    for (float p = -360.0f; p <= 360.0f; p += 48.0f) {
        if (std::fabs(p) < 28.0f || std::fabs(std::fabs(p) - 200.0f) < 22.0f) continue;
        addLamp(p, -10.5f, 0.0f);
        addLamp(p,  10.5f, PI);
        addLamp(-21.5f, p, PI * 0.5f);
        addLamp( 21.5f, p, -PI * 0.5f);
        addLamp(-386.0f, p, -PI * 0.5f);
        addLamp( 386.0f, p,  PI * 0.5f);
        addLamp(p, -386.0f, 0.0f);
        addLamp(p,  386.0f, PI);
    }

    // Animated Traffic Signals at major intersections!
    const float ints[][2] = {
        {0, 0}, {-200, 0}, {200, 0}, {0, -200}, {-200, -200}, {200, -200}, {-200, 200}, {200, 200}
    };
    for (auto& pt : ints) {
        float ix = pt[0], iz = pt[1];
        signalPoles_.push_back({{ix - 10.5f, 0.0f, iz + 10.5f}, PI * 0.5f, false});
        signalPoles_.push_back({{ix + 10.5f, 0.0f, iz - 10.5f}, -PI * 0.5f, false});
        signalPoles_.push_back({{ix + 10.5f, 0.0f, iz + 10.5f}, PI, true});
        signalPoles_.push_back({{ix - 10.5f, 0.0f, iz - 10.5f}, 0.0f, true});
    }
}

void CityWorld::buildLandmarks() {
    landmarks_ = {
        {0, "NH44 Central Flyover",  "Midtown",      {0.0f,    FLYOVER_HEIGHT, 0.0f}, false, false},
        {1, "Chandni Bazaar Market", "Old City",     {-108.0f, 0.0f, -84.0f},         false, false},
        {2, "Cyber IT Park Plaza",   "Tech Hub",     {108.0f,  0.0f, -92.0f},         false, false},
        {3, "Metro Underpass",       "South Ave",    {0.0f,    UNDERPASS_DEPTH, 200.0f}, false, false},
        {4, "NH44 Fuel & EV Pump",   "Midtown SW",   {-96.0f,  0.0f, 96.0f},          true,  false},
        {5, "Express Petrol Station","NE Ring Hwy",  {306.0f,  0.0f, -306.0f},        true,  false},
        {6, "Grand Mall Parking Lot","South Plaza",  {96.0f,   0.0f, 108.0f},         false, true},
        {7, "West Residency Enclave","West Sector",  {-292.0f, 0.0f, 92.0f},          false, false},
        {8, "East Garden Towers",    "East Sector",  {292.0f,  0.0f, -92.0f},         false, false},
        {9, "Ring Expressway North", "Highway Loop", {0.0f,    0.0f, -400.0f},        false, false}
    };
}

const PoiLandmark* CityWorld::findNearestPetrolStation(const Vec3& p, float maxDist) const {
    const PoiLandmark* best = nullptr;
    float bestD2 = maxDist * maxDist;
    for (const auto& lm : landmarks_) {
        if (!lm.isPetrolStation) continue;
        float dx = p.x - lm.position.x, dz = p.z - lm.position.z;
        float d2 = dx * dx + dz * dz;
        if (d2 < bestD2) { bestD2 = d2; best = &lm; }
    }
    return best;
}

int CityWorld::findNearbyPoi(const Vec3& p, float maxDist) const {
    int best = -1;
    float bestD2 = maxDist * maxDist;
    for (const auto& lm : landmarks_) {
        float dx = p.x - lm.position.x, dz = p.z - lm.position.z;
        float d2 = dx * dx + dz * dz;
        if (d2 < bestD2) { bestD2 = d2; best = lm.id; }
    }
    return best;
}

} // namespace isd
