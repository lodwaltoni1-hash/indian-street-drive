#include "CityWorld.h"
#include "Math3D.h"
#include <cmath>
#include <algorithm>
#include <map>

namespace isd {

namespace {
// Helper: append a mesh chunk into a batch list keyed by TexId + key flags
struct MeshBucket {
    CpuMesh mesh;
};

class BatchCollector {
public:
    CpuMesh& get(TexId tex, float metallic, float roughness, float emissive = 0.0f,
                 bool isRoad = false, bool isGlass = false, bool castShadow = true, bool doubleSided = false,
                 Vec4 baseCol = {1, 1, 1, 1}, TexId emissiveTex = TexId::White, TexId normalTex = TexId::White) {
        int key = (int(tex) << 12) | (isRoad ? 1 : 0) | (isGlass ? 2 : 0) | (castShadow ? 4 : 0) | (doubleSided ? 8 : 0)
                | (int(emissive * 10.0f) << 4) | (int(metallic * 5.0f) << 18) | (int(emissiveTex) << 22);
        auto it = buckets.find(key);
        if (it == buckets.end()) {
            CpuMesh m;
            m.mat.albedoTex = tex;
            m.mat.normalTex = normalTex;
            m.mat.emissiveTex = emissiveTex;
            m.mat.baseColor = baseCol;
            m.mat.metallic = metallic;
            m.mat.roughness = roughness;
            m.mat.emissiveScale = emissive;
            m.mat.isRoad = isRoad;
            m.mat.isGlass = isGlass;
            m.mat.castShadow = castShadow;
            m.mat.doubleSided = doubleSided;
            auto res = buckets.emplace(key, std::move(m));
            return res.first->second;
        }
        return it->second;
    }

    void flushInto(std::vector<CpuMesh>& out) {
        for (auto& kv : buckets) {
            if (!kv.second.empty()) {
                kv.second.computeBounds();
                out.push_back(std::move(kv.second));
            }
        }
        buckets.clear();
    }

private:
    std::map<int, CpuMesh> buckets;
};

// Distance from point (x,z) to segment (p0,p1) in XZ + projection t in [0,1]
float closestPointOnSegXZ(float x, float z, const Vec3& a, const Vec3& b, float& outT, Vec3& outClosest) {
    float abx = b.x - a.x, abz = b.z - a.z;
    float len2 = abx * abx + abz * abz;
    if (len2 < 1e-6f) { outT = 0.0f; outClosest = a; return distXZ({x, 0, z}, a); }
    float t = clampf(((x - a.x) * abx + (z - a.z) * abz) / len2, 0.0f, 1.0f);
    outT = t;
    outClosest = {a.x + abx * t, lerpf(a.y, b.y, t), a.z + abz * t};
    float dx = x - outClosest.x, dz = z - outClosest.z;
    return std::sqrt(dx * dx + dz * dz);
}
} // namespace

void CityWorld::addCollider(const AABB& box, bool /*blockElevated*/) {
    colliders_.push_back(box);
}

void CityWorld::addRoadVisual(const Vec3& a, const Vec3& b, float width, TexId tex, bool isCircuit, bool isDirt, bool addKerbs) {
    Vec3 dir = b - a;
    float len = std::sqrt(dir.x * dir.x + dir.z * dir.z);
    if (len < 0.1f) return;
    Vec3 f = norm3({dir.x, 0, dir.z});
    Vec3 r = cross3(f, {0, 1, 0});
    float hw = width * 0.5f;
    float yOff = isCircuit ? 0.04f : (isDirt ? 0.02f : 0.03f);
    Vec3 p0 = a + Vec3{0, yOff, 0} - r * hw;
    Vec3 p1 = a + Vec3{0, yOff, 0} + r * hw;
    Vec3 p2 = b + Vec3{0, yOff, 0} + r * hw;
    Vec3 p3 = b + Vec3{0, yOff, 0} - r * hw;

    CpuMesh m;
    m.mat.albedoTex = tex;
    m.mat.normalTex = isDirt ? TexId::White : TexId::AsphaltNormal;
    m.mat.metallic = 0.05f;
    m.mat.roughness = isDirt ? 0.92f : 0.58f;
    m.mat.isRoad = !isDirt;
    m.mat.castShadow = false;
    Vec4 col = isDirt ? Vec4{0.72f, 0.54f, 0.36f, 1.0f} : Vec4{1.0f, 1.0f, 1.0f, 1.0f};
    m.addQuad(p0, p1, p2, p3, {0, 1, 0}, col, 0.0f, 0.0f, 1.0f, len / 18.0f);
    m.computeBounds();
    staticMeshes_.push_back(std::move(m));

    if (addKerbs && !isDirt) {
        CpuMesh k;
        k.mat.albedoTex = isCircuit ? TexId::CheckerKerb : TexId::Footpath;
        k.mat.roughness = 0.78f;
        k.mat.castShadow = false;
        float kw = isCircuit ? 1.1f : 2.2f;
        float kh = isCircuit ? 0.08f : 0.14f;
        Vec4 kc = isCircuit ? Vec4{1, 1, 1, 1} : Vec4{0.85f, 0.84f, 0.80f, 1.0f};
        Vec3 kp0 = a - r * (hw + kw * 0.5f) + Vec3{0, kh * 0.5f, 0};
        Vec3 kp1 = b - r * (hw + kw * 0.5f) + Vec3{0, kh * 0.5f, 0};
        Vec3 kp2 = a + r * (hw + kw * 0.5f) + Vec3{0, kh * 0.5f, 0};
        Vec3 kp3 = b + r * (hw + kw * 0.5f) + Vec3{0, kh * 0.5f, 0};
        float uvL = len / 4.0f;
        k.addQuad(kp0 - r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0},
                  kp0 + r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0},
                  kp1 + r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0},
                  kp1 - r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0}, {0, 1, 0}, kc, 0, 0, 1, uvL);
        k.addQuad(kp2 - r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0},
                  kp2 + r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0},
                  kp3 + r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0},
                  kp3 - r * (kw * 0.5f) + Vec3{0, kh * 0.5f, 0}, {0, 1, 0}, kc, 0, 0, 1, uvL);
        k.computeBounds();
        staticMeshes_.push_back(std::move(k));
    }

    RoadSegment seg;
    seg.a = a; seg.b = b; seg.halfWidth = hw;
    seg.isCircuit = isCircuit; seg.isDirt = isDirt;
    seg.isHighway = (width >= 20.0f);
    roads_.push_back(seg);
}

void CityWorld::build() {
    staticMeshes_.clear();
    instancedGroups_.clear();
    ramps_.clear();
    decks_.clear();
    colliders_.clear();
    roads_.clear();
    pois_.clear();
    trafficNodes_.clear();
    pedestrianPaths_.clear();
    circuitWaypoints_.clear();
    streetRaceWaypoints_.clear();
    quickRaceWaypoints_.clear();
    checkpointRoute_.clear();
    stuntCheckpoints_.clear();
    parkingBays_.clear();

    buildGroundAndRoads();
    buildFlyoverAndUnderpass();
    buildResidentialDistrict();
    buildMarketDistrict();
    buildCityCentreDistrict();
    buildIndustrialDistrict();
    buildVillageOutskirts();
    buildPetrolStations();
    buildRacingCircuit();
    buildStuntAndParkourArena();
    buildParkingLot();
    buildStreetProps();
    buildTrafficGraph();
    buildPedestrianPaths();
    buildLandmarks();
    version_++;
}

void CityWorld::update(float dt) {
    signalTimer_ += dt;
    if (signalTimer_ >= 24.0f) signalTimer_ -= 24.0f;
}

int CityWorld::getSignalPhase(bool nsAxis) const {
    // 24s cycle: NS green 0..9, amber 9..11.5, red 11.5..24; EW green 12..21, amber 21..23.5, red else
    float t = signalTimer_;
    if (nsAxis) {
        if (t < 9.0f) return 2;
        if (t < 11.5f) return 1;
        return 0;
    } else {
        if (t >= 12.0f && t < 21.0f) return 2;
        if (t >= 21.0f && t < 23.5f) return 1;
        return 0;
    }
}

bool CityWorld::getSignalGreen(bool nsAxis) const {
    return getSignalPhase(nsAxis) == 2;
}

DistrictId CityWorld::getDistrictAt(float x, float z) const {
    if (x > 368.0f && z > 125.0f) return DistrictId::StuntArena;
    if (x > 368.0f && z <= 125.0f) return DistrictId::RacingCircuit;
    if (std::fabs(x) > 318.0f || std::fabs(z) > 318.0f) return DistrictId::Highway;
    if (std::fabs(x) < 18.0f && z > -185.0f && z < 185.0f) return DistrictId::FlyoverDistrict;
    if (x < -248.0f) return DistrictId::VillageOutskirts;
    if (x < -128.0f && z > 128.0f) return DistrictId::Industrial;
    if (x < -128.0f) return DistrictId::Residential;
    if (x < -8.0f && z > 8.0f && z < 128.0f) return DistrictId::CommercialMarket;
    return DistrictId::CityCentre;
}

float CityWorld::getGroundHeight(float x, float z, float refY, float* outGrip, float* outRoughness) const {
    float bestY = 0.0f;
    float bestGrip = 1.0f;
    float bestRough = 0.0f;

    // Default village dirt roughness
    if (x < -248.0f && x > -328.0f && std::fabs(z) < 230.0f) {
        bestGrip = 0.84f;
        bestRough = 0.85f;
    }

    // Check elevated decks (flyover, stunt decks, circuit aprons)
    float candidateAbove = -1000.0f;
    float cGrip = 1.0f, cRough = 0.0f;
    for (const auto& d : decks_) {
        if (x >= d.box.min.x && x <= d.box.max.x && z >= d.box.min.z && z <= d.box.max.z) {
            if (d.y <= refY + 1.8f && d.y > candidateAbove) {
                candidateAbove = d.y;
                cGrip = d.grip;
                cRough = d.roughness;
            }
        }
    }
    if (candidateAbove > -500.0f) {
        bestY = candidateAbove;
        bestGrip = cGrip;
        bestRough = cRough;
    }

    // Check sloped ramps (flyover approaches, underpass dips, stunt jumps)
    for (const auto& rm : ramps_) {
        float t = 0.0f;
        Vec3 cp;
        float dist = closestPointOnSegXZ(x, z, rm.p0, rm.p1, t, cp);
        if (dist <= rm.halfWidth) {
            // Allow smooth entry from either bottom or top
            if (cp.y < -0.1f) {
                // Underpass dip overrides ground=0 only when inside tunnel zone
                if (refY <= 1.6f) {
                    bestY = cp.y;
                    bestGrip = rm.grip;
                    bestRough = rm.roughness;
                }
            } else if (cp.y <= refY + 1.9f && cp.y >= bestY - 0.1f) {
                bestY = cp.y;
                bestGrip = rm.grip;
                bestRough = rm.roughness;
            }
        }
    }

    // Higher grip on dedicated racing circuit
    if (x > 372.0f && z < 120.0f) {
        bestGrip = std::max(bestGrip, 1.12f);
        bestRough = 0.0f;
    }

    if (outGrip) *outGrip = bestGrip;
    if (outRoughness) *outRoughness = bestRough;
    return bestY;
}

bool CityWorld::resolveCircleCollision(float x, float z, float y, float radius, Vec3& outPush) const {
    outPush = {0, 0, 0};
    bool hit = false;

    // Expanded outer world boundary (covers ring road, racing circuit & stunt arena!)
    const float minX = -380.0f, maxX = 568.0f, minZ = -380.0f, maxZ = 390.0f;
    if (x - radius < minX) { outPush.x += (minX - (x - radius)); hit = true; }
    if (x + radius > maxX) { outPush.x -= ((x + radius) - maxX); hit = true; }
    if (z - radius < minZ) { outPush.z += (minZ - (z - radius)); hit = true; }
    if (z + radius > maxZ) { outPush.z -= ((z + radius) - maxZ); hit = true; }

    for (const auto& b : colliders_) {
        if (y + 1.4f < b.min.y || y > b.max.y) continue;
        float cx = clampf(x, b.min.x, b.max.x);
        float cz = clampf(z, b.min.z, b.max.z);
        float dx = x - cx, dz = z - cz;
        float d2 = dx * dx + dz * dz;
        if (d2 < radius * radius) {
            hit = true;
            if (d2 > 1e-6f) {
                float d = std::sqrt(d2);
                float pen = radius - d;
                outPush.x += (dx / d) * pen;
                outPush.z += (dz / d) * pen;
            } else {
                // Inside box: push out along shallowest axis
                float dl = x - b.min.x, dr = b.max.x - x;
                float df = z - b.min.z, db = b.max.z - z;
                float m = std::min({dl, dr, df, db});
                if (m == dl) outPush.x -= (dl + radius);
                else if (m == dr) outPush.x += (dr + radius);
                else if (m == df) outPush.z -= (df + radius);
                else outPush.z += (db + radius);
            }
        }
    }
    return hit;
}

void CityWorld::buildGroundAndRoads() {
    // Huge city base plane (grass/earth)
    {
        CpuMesh g;
        g.mat.albedoTex = TexId::GroundGrass;
        g.mat.roughness = 0.90f;
        g.mat.castShadow = false;
        g.addQuad({-760, -0.02f, -760}, {760, -0.02f, -760}, {760, -0.02f, 760}, {-760, -0.02f, 760},
                  {0, 1, 0}, {0.96f, 0.96f, 0.92f, 1.0f}, 0, 0, 56, 56);
        g.computeBounds();
        staticMeshes_.push_back(std::move(g));
    }

    // 360-degree Forza-Horizon distant sunlit mountain range (Aravalli / Western Ghats silhouette)
    {
        CpuMesh mt;
        mt.mat.albedoTex = TexId::GroundDirt;
        mt.mat.roughness = 0.94f;
        mt.mat.castShadow = false;
        const int segs = 64;
        for (int i = 0; i < segs; ++i) {
            float a0 = kTwoPi * float(i) / float(segs);
            float a1 = kTwoPi * float(i + 1) / float(segs);
            float rIn0 = 610.0f + 42.0f * std::sin(a0 * 5.0f + 0.6f);
            float rIn1 = 610.0f + 42.0f * std::sin(a1 * 5.0f + 0.6f);
            float rPk0 = 705.0f + 50.0f * std::cos(a0 * 3.0f);
            float rPk1 = 705.0f + 50.0f * std::cos(a1 * 3.0f);
            float h0 = 38.0f + 52.0f * std::fabs(std::sin(a0 * 4.5f + 0.3f)) + 26.0f * std::fabs(std::cos(a0 * 9.0f));
            float h1 = 38.0f + 52.0f * std::fabs(std::sin(a1 * 4.5f + 0.3f)) + 26.0f * std::fabs(std::cos(a1 * 9.0f));
            Vec3 b0{std::cos(a0) * rIn0, -1.0f, std::sin(a0) * rIn0};
            Vec3 b1{std::cos(a1) * rIn1, -1.0f, std::sin(a1) * rIn1};
            Vec3 p0{std::cos(a0) * rPk0, h0, std::sin(a0) * rPk0};
            Vec3 p1{std::cos(a1) * rPk1, h1, std::sin(a1) * rPk1};
            Vec3 n = norm3(cross3(p0 - b0, b1 - b0));
            Vec4 col{0.62f, 0.54f, 0.50f, 1.0f};
            mt.addQuad(b0, b1, p1, p0, n, col, float(i) * 0.5f, 0, float(i + 1) * 0.5f, 1);
        }
        mt.computeBounds();
        staticMeshes_.push_back(std::move(mt));
    }

    // Village dusty earth patch
    {
        CpuMesh d;
        d.mat.albedoTex = TexId::GroundDirt;
        d.mat.roughness = 0.95f;
        d.mat.castShadow = false;
        d.addQuad({-328, 0.0f, -230}, {-248, 0.0f, -230}, {-248, 0.0f, 230}, {-328, 0.0f, 230},
                  {0, 1, 0}, {0.96f, 0.86f, 0.72f, 1.0f}, 0, 0, 12, 24);
        d.computeBounds();
        staticMeshes_.push_back(std::move(d));
    }

    // Stunt arena tarmac apron
    {
        CpuMesh a;
        a.mat.albedoTex = TexId::StuntGrid;
        a.mat.roughness = 0.70f;
        a.mat.castShadow = false;
        a.addQuad({370, 0.01f, 130}, {560, 0.01f, 130}, {560, 0.01f, 380}, {370, 0.01f, 380},
                  {0, 1, 0}, {0.92f, 0.92f, 0.95f, 1.0f}, 0, 0, 18, 22);
        a.computeBounds();
        staticMeshes_.push_back(std::move(a));
    }

    // Inner city main grid roads (North-South & East-West)
    const float coords[5] = {-240.0f, -120.0f, 0.0f, 120.0f, 240.0f};
    for (float c : coords) {
        addRoadVisual({c, 0, -340}, {c, 0, 340}, 16.0f, TexId::Asphalt);
        addRoadVisual({-340, 0, c}, {340, 0, c}, 16.0f, TexId::Asphalt);
    }

    // Outer NH44 Ring Expressway (wide 22m dual carriageway)
    addRoadVisual({-340, 0, -350}, {-340, 0, 350}, 22.0f, TexId::Asphalt);
    addRoadVisual({ 340, 0, -350}, { 340, 0, 350}, 22.0f, TexId::Asphalt);
    addRoadVisual({-350, 0, -340}, { 350, 0, -340}, 22.0f, TexId::Asphalt);
    addRoadVisual({-350, 0,  340}, { 350, 0,  340}, 22.0f, TexId::Asphalt);

    // Connector spurs to Buddh City Circuit & Skyline Stunt Arena
    addRoadVisual({340, 0, -80}, {392, 0, -80}, 16.0f, TexId::Asphalt);
    addRoadVisual({340, 0, 220}, {380, 0, 220}, 18.0f, TexId::Asphalt);

    // Dusty village lane
    addRoadVisual({-288, 0, -220}, {-288, 0, 220}, 9.0f, TexId::GroundDirt, false, true, false);
    addRoadVisual({-328, 0, 40}, {-240, 0, 40}, 8.0f, TexId::GroundDirt, false, true, false);
}

void CityWorld::buildFlyoverAndUnderpass() {
    BatchCollector bc;
    const float flyW = 13.0f;
    const float deckY = 6.5f;

    // North approach ramp: z = -180 (y=0) -> z = -110 (y=6.5)
    auto& roadM = bc.get(TexId::Asphalt, 0.05f, 0.56f, 0, true, false, true);
    roadM.addRampSlope({0, 0.02f, -180}, {0, deckY, -110}, flyW, 0.85f, {0.95f, 0.95f, 0.96f, 1.0f}, 0.08f);
    // Flat elevated deck: z = -110 -> +110
    roadM.addBox({0, deckY - 0.45f, 0}, {flyW, 0.9f, 220.0f}, {0.95f, 0.95f, 0.96f, 1.0f}, 0.05f);
    // South approach ramp: z = +110 (y=6.5) -> z = +180 (y=0)
    roadM.addRampSlope({0, deckY, 110}, {0, 0.02f, 180}, flyW, 0.85f, {0.95f, 0.95f, 0.96f, 1.0f}, 0.08f);

    // Register ramps & deck physics
    ramps_.push_back({{0, 0.0f, -180}, {0, deckY, -110}, flyW * 0.5f, 1.05f, 0.0f});
    ramps_.push_back({{0, deckY, 110}, {0, 0.0f, 180}, flyW * 0.5f, 1.05f, 0.0f});
    decks_.push_back({{{-flyW * 0.5f, deckY - 1.0f, -110.5f}, {flyW * 0.5f, deckY + 0.5f, 110.5f}}, deckY, 1.05f, 0.0f});

    // Concrete piers & Jersey side barriers
    auto& conc = bc.get(TexId::Footpath, 0.05f, 0.82f, 0, false, false, true);
    for (float z = -100.0f; z <= 100.0f; z += 40.0f) {
        if (std::fabs(z) < 12.0f) continue; // Keep z=0 intersection completely open!
        conc.addBox({-4.5f, deckY * 0.5f - 0.4f, z}, {1.6f, deckY - 0.8f, 1.6f}, {0.72f, 0.72f, 0.70f, 1.0f}, 0.3f);
        conc.addBox({ 4.5f, deckY * 0.5f - 0.4f, z}, {1.6f, deckY - 0.8f, 1.6f}, {0.72f, 0.72f, 0.70f, 1.0f}, 0.3f);
        addCollider({{-5.3f, 0.0f, z - 0.8f}, {-3.7f, deckY - 0.8f, z + 0.8f}});
        addCollider({{ 3.7f, 0.0f, z - 0.8f}, { 5.3f, deckY - 0.8f, z + 0.8f}});
    }
    // Flyover side guardrails + blue overhead sign
    conc.addBox({-flyW * 0.5f + 0.25f, deckY + 0.55f, 0}, {0.45f, 1.1f, 220.0f}, {0.82f, 0.82f, 0.80f, 1.0f}, 0.2f);
    conc.addBox({ flyW * 0.5f - 0.25f, deckY + 0.55f, 0}, {0.45f, 1.1f, 220.0f}, {0.82f, 0.82f, 0.80f, 1.0f}, 0.2f);
    addCollider({{-flyW * 0.5f, deckY, -110.0f}, {-flyW * 0.5f + 0.5f, deckY + 1.5f, 110.0f}});
    addCollider({{ flyW * 0.5f - 0.5f, deckY, -110.0f}, { flyW * 0.5f, deckY + 1.5f, 110.0f}});

    // Overhead NH44 gantry sign at north entry
    auto& sign = bc.get(TexId::BuildingGlass, 0.25f, 0.4f, 0.25f, false, false, true);
    sign.addBox({0, 10.6f, 128}, {14.5f, 2.2f, 0.4f}, {0.06f, 0.42f, 0.24f, 1.0f}, 0.2f);
    conc.addBox({-7.2f, 5.5f, 128}, {0.5f, 11.0f, 0.5f}, {0.55f, 0.58f, 0.62f, 1.0f});
    conc.addBox({ 7.2f, 5.5f, 128}, {0.5f, 11.0f, 0.5f}, {0.55f, 0.58f, 0.62f, 1.0f});

    // Metro Underpass along z = 120 (x from -60 to +60 dips smoothly to y = -3.6m)
    roadM.addRampSlope({-60, 0.0f, 120}, {-28, -3.6f, 120}, 12.0f, 0.6f, {0.88f, 0.88f, 0.90f, 1.0f}, 0.1f);
    roadM.addBox({0, -3.9f, 120}, {56.0f, 0.6f, 12.0f}, {0.86f, 0.86f, 0.88f, 1.0f}, 0.1f);
    roadM.addRampSlope({28, -3.6f, 120}, {60, 0.0f, 120}, 12.0f, 0.6f, {0.88f, 0.88f, 0.90f, 1.0f}, 0.1f);
    ramps_.push_back({{-60, 0.0f, 120}, {-28, -3.6f, 120}, 6.0f, 1.0f, 0.0f});
    ramps_.push_back({{ 28, -3.6f, 120}, { 60, 0.0f, 120}, 6.0f, 1.0f, 0.0f});
    decks_.push_back({{{-28.0f, -4.5f, 114.0f}, {28.0f, -2.5f, 126.0f}}, -3.6f, 1.0f, 0.0f});
    // Underpass retaining walls
    conc.addBox({0, -1.5f, 113.4f}, {112.0f, 4.2f, 1.0f}, {0.68f, 0.68f, 0.66f, 1.0f}, 0.25f);
    conc.addBox({0, -1.5f, 126.6f}, {112.0f, 4.2f, 1.0f}, {0.68f, 0.68f, 0.66f, 1.0f}, 0.25f);

    bc.flushInto(staticMeshes_);
}

void CityWorld::buildResidentialDistrict() {
    // West Residency Enclave: x in [-220..-140], z in [-100..-22] and [22..100]
    BatchCollector bc;
    auto& resM = bc.get(TexId::BuildingResidential, 0.08f, 0.72f, 0.35f, false, false, true, false,
                        {1, 1, 1, 1}, TexId::EmissiveWindows);
    auto& conc = bc.get(TexId::Footpath, 0.02f, 0.86f);
    Vec4 palette[5] = {
        {0.93f, 0.82f, 0.68f, 1.0f},
        {0.84f, 0.89f, 0.82f, 1.0f},
        {0.92f, 0.74f, 0.66f, 1.0f},
        {0.88f, 0.86f, 0.78f, 1.0f},
        {0.76f, 0.84f, 0.90f, 1.0f}
    };

    int idx = 0;
    for (float bz : {-86.0f, -46.0f, 46.0f, 86.0f}) {
        for (float bx : {-208.0f, -176.0f, -148.0f}) {
            float w = 18.0f + hashRange(idx * 17 + 1, -2.0f, 3.0f);
            float d = 16.0f + hashRange(idx * 23 + 2, -2.0f, 3.0f);
            float h = 11.0f + hashRange(idx * 31 + 3, 0.0f, 16.0f);
            Vec4 col = palette[idx % 5];
            resM.addBox({bx, h * 0.5f, bz}, {w, h, d}, col, 0.14f);
            // Rooftop parapet & Indian Sintex water tank!
            conc.addBox({bx, h + 0.5f, bz}, {w + 0.4f, 1.0f, d + 0.4f}, {0.72f, 0.70f, 0.66f, 1.0f}, 0.2f);
            conc.addCylinder({bx + w * 0.2f, h + 1.8f, bz - d * 0.15f}, 0.9f, 1.8f, 8, {0.10f, 0.12f, 0.16f, 1.0f});
            conc.addBox({bx, 0.9f, bz + d * 0.5f + 2.2f}, {w + 3.0f, 1.8f, 0.4f}, {0.82f, 0.78f, 0.72f, 1.0f}, 0.25f);
            addCollider({{bx - w * 0.5f, 0, bz - d * 0.5f}, {bx + w * 0.5f, h, bz + d * 0.5f}});
            idx++;
        }
    }
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildMarketDistrict() {
    // Chandni Bazaar Market: x in [-105..-20], z in [20..100]
    BatchCollector bc;
    auto& mkt = bc.get(TexId::BuildingMarket, 0.06f, 0.74f, 0.45f, false, false, true, false,
                       {1, 1, 1, 1}, TexId::EmissiveWindows);
    auto& chai = bc.get(TexId::ShopSignChai, 0.05f, 0.6f, 0.65f);
    auto& dhaba = bc.get(TexId::ShopSignDhaba, 0.05f, 0.6f, 0.65f);
    auto& mart = bc.get(TexId::ShopSignMart, 0.05f, 0.6f, 0.65f);
    auto& sweets = bc.get(TexId::ShopSignSweets, 0.05f, 0.6f, 0.65f);
    auto& awning = bc.get(TexId::White, 0.0f, 0.85f);

    TexId signs[4] = {TexId::ShopSignChai, TexId::ShopSignDhaba, TexId::ShopSignMart, TexId::ShopSignSweets};
    Vec4 awningCols[4] = {
        {0.88f, 0.28f, 0.12f, 1.0f},
        {0.12f, 0.56f, 0.34f, 1.0f},
        {0.92f, 0.66f, 0.10f, 1.0f},
        {0.16f, 0.38f, 0.76f, 1.0f}
    };
    Vec4 bldgCols[4] = {
        {0.96f, 0.80f, 0.52f, 1.0f},
        {0.92f, 0.58f, 0.46f, 1.0f},
        {0.94f, 0.88f, 0.70f, 1.0f},
        {0.86f, 0.74f, 0.62f, 1.0f}
    };

    // North & South Bazaar rows flanking a lively pedestrian arcade at z=60
    int sIdx = 0;
    for (float bx : {-94.0f, -68.0f, -42.0f}) {
        for (float bz : {34.0f, 86.0f}) {
            float w = 19.0f, d = 14.0f, h = 9.0f + (sIdx % 3) * 3.5f;
            mkt.addBox({bx, h * 0.5f, bz}, {w, h, d}, bldgCols[sIdx % 4], 0.16f);
            float faceDir = (bz < 60.0f) ? 1.0f : -1.0f;
            float sz = bz + faceDir * (d * 0.5f + 0.18f);
            CpuMesh& sm = (signs[sIdx % 4] == TexId::ShopSignChai) ? chai
                        : (signs[sIdx % 4] == TexId::ShopSignDhaba) ? dhaba
                        : (signs[sIdx % 4] == TexId::ShopSignMart) ? mart : sweets;
            sm.addBox({bx, 4.1f, sz}, {7.5f, 2.0f, 0.32f}, {1, 1, 1, 1}, 0.12f);
            // Sloped colorful shop awning + street stall counter
            awning.addBox({bx, 3.0f, bz + faceDir * (d * 0.5f + 1.8f)}, {15.0f, 0.25f, 3.4f}, awningCols[sIdx % 4]);
            // Tea / Fruit vendor stall on sidewalk!
            float stX = bx + ((sIdx % 2 == 0) ? -4.5f : 4.5f);
            float stZ = bz + faceDir * (d * 0.5f + 4.4f);
            awning.addBox({stX, 0.95f, stZ}, {3.2f, 1.0f, 1.6f}, {0.52f, 0.34f, 0.18f, 1.0f});
            awning.addBox({stX, 2.25f, stZ}, {3.5f, 0.2f, 2.0f}, awningCols[(sIdx + 1) % 4]);
            addCollider({{bx - w * 0.5f, 0, bz - d * 0.5f}, {bx + w * 0.5f, h, bz + d * 0.5f}});
            sIdx++;
        }
    }
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildCityCentreDistrict() {
    // Cyber IT Park Plaza & Midtown Towers
    BatchCollector bc;
    auto& glass = bc.get(TexId::BuildingGlass, 0.68f, 0.18f, 0.55f, false, false, true, false,
                         {1, 1, 1, 1}, TexId::EmissiveWindows);
    auto& conc = bc.get(TexId::White, 0.12f, 0.72f);

    struct Tower { float x, z, w, d, h; Vec4 col; };
    Tower towers[] = {
        { 58, -62, 26, 26, 62, {0.42f, 0.62f, 0.80f, 1.0f}},
        { 90, -48, 20, 20, 48, {0.55f, 0.72f, 0.86f, 1.0f}},
        { 46, -28, 18, 18, 34, {0.36f, 0.56f, 0.74f, 1.0f}},
        { 62,  58, 24, 24, 52, {0.48f, 0.66f, 0.82f, 1.0f}},
        { 92,  74, 18, 18, 38, {0.58f, 0.66f, 0.76f, 1.0f}},
        {160, -68, 28, 24, 72, {0.32f, 0.54f, 0.76f, 1.0f}},
        {198, -62, 22, 22, 58, {0.50f, 0.70f, 0.84f, 1.0f}},
        {162,  58, 26, 22, 46, {0.40f, 0.62f, 0.78f, 1.0f}},
        {198,  68, 24, 24, 66, {0.36f, 0.52f, 0.70f, 1.0f}},
        { -62, -64, 24, 24, 54, {0.44f, 0.64f, 0.82f, 1.0f}},
        { -92, -46, 18, 20, 36, {0.52f, 0.68f, 0.80f, 1.0f}},
        { -62, 180, 26, 22, 44, {0.46f, 0.60f, 0.74f, 1.0f}},
        { 176, -180, 28, 24, 48, {0.38f, 0.58f, 0.78f, 1.0f}}
    };
    for (const auto& t : towers) {
        glass.addBox({t.x, t.h * 0.5f, t.z}, {t.w, t.h, t.d}, t.col, 0.08f);
        // Podium & crown accent
        conc.addBox({t.x, 3.0f, t.z}, {t.w + 3.0f, 6.0f, t.d + 3.0f}, {0.62f, 0.65f, 0.70f, 1.0f}, 0.2f);
        conc.addBox({t.x, t.h + 1.5f, t.z}, {t.w * 0.65f, 3.0f, t.d * 0.65f}, {0.30f, 0.34f, 0.40f, 1.0f}, 0.2f);
        // Aviation warning spire
        conc.addCylinder({t.x, t.h + 6.5f, t.z}, 0.25f, 7.0f, 6, {0.82f, 0.16f, 0.12f, 1.0f});
        addCollider({{t.x - t.w * 0.5f - 1.2f, 0, t.z - t.d * 0.5f - 1.2f},
                     {t.x + t.w * 0.5f + 1.2f, t.h, t.z + t.d * 0.5f + 1.2f}});
    }
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildIndustrialDistrict() {
    // Peenya Industrial Area: x in [-220..-140], z in [140..220]
    BatchCollector bc;
    auto& ind = bc.get(TexId::BuildingIndustrial, 0.42f, 0.56f);
    auto& metal = bc.get(TexId::MetalBrushed, 0.72f, 0.36f);
    auto& solid = bc.get(TexId::White, 0.25f, 0.62f);

    float wx[2] = {-200.0f, -156.0f};
    float wz[2] = {158.0f, 202.0f};
    for (int i = 0; i < 4; ++i) {
        float x = wx[i % 2], z = wz[i / 2];
        ind.addBox({x, 5.5f, z}, {28.0f, 11.0f, 18.0f}, {0.68f, 0.70f, 0.72f, 1.0f}, 0.18f);
        addCollider({{x - 14.0f, 0, z - 9.0f}, {x + 14.0f, 11.0f, z + 9.0f}});
    }
    // Storage silos
    metal.addCylinder({-180.0f, 9.0f, 182.0f}, 4.5f, 18.0f, 14, {0.78f, 0.80f, 0.82f, 1.0f});
    metal.addCylinder({-168.0f, 9.0f, 182.0f}, 4.5f, 18.0f, 14, {0.74f, 0.76f, 0.78f, 1.0f});
    addCollider({{-184.5f, 0, 177.5f}, {-175.5f, 18.0f, 186.5f}});
    addCollider({{-172.5f, 0, 177.5f}, {-163.5f, 18.0f, 186.5f}});

    // Stacked shipping containers
    Vec4 cCols[3] = {{0.76f, 0.18f, 0.16f, 1.0f}, {0.14f, 0.36f, 0.68f, 1.0f}, {0.82f, 0.56f, 0.12f, 1.0f}};
    for (int c = 0; c < 6; ++c) {
        float cx = -212.0f + (c % 3) * 7.2f;
        float cz = 180.0f;
        float cy = 1.4f + (c >= 3 ? 2.8f : 0.0f);
        solid.addBox({cx, cy, cz}, {6.2f, 2.8f, 2.6f}, cCols[c % 3]);
        if (c < 3) addCollider({{cx - 3.1f, 0, cz - 1.3f}, {cx + 3.1f, 6.0f, cz + 1.3f}});
    }
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildVillageOutskirts() {
    // Sonpur Village Outskirts: x in [-322..-258], z in [-200..200]
    BatchCollector bc;
    auto& vil = bc.get(TexId::BuildingVillage, 0.02f, 0.88f);
    auto& roof = bc.get(TexId::White, 0.02f, 0.84f);

    int i = 0;
    for (float z = -170.0f; z <= 170.0f; z += 48.0f) {
        if (std::fabs(z - 40.0f) < 18.0f || std::fabs(z) < 20.0f || std::fabs(z - 120.0f) < 20.0f || std::fabs(z + 120.0f) < 20.0f) continue;
        float x = (i % 2 == 0) ? -306.0f : -268.0f;
        float w = 10.0f + (i % 3) * 2.0f;
        float d = 9.0f + (i % 2) * 2.5f;
        float h = 4.2f + (i % 2) * 1.4f;
        vil.addBox({x, h * 0.5f, z}, {w, h, d}, {0.92f, 0.78f, 0.58f, 1.0f}, 0.25f);
        roof.addBox({x, h + 0.5f, z}, {w + 1.2f, 1.0f, d + 1.2f}, {0.72f, 0.30f, 0.18f, 1.0f});
        addCollider({{x - w * 0.5f, 0, z - d * 0.5f}, {x + w * 0.5f, h, z + d * 0.5f}});
        i++;
    }

    // Iconic village overhead water tower
    roof.addCylinder({-312.0f, 6.0f, 68.0f}, 1.2f, 12.0f, 8, {0.76f, 0.74f, 0.70f, 1.0f});
    roof.addCylinder({-312.0f, 13.5f, 68.0f}, 4.5f, 3.6f, 12, {0.88f, 0.86f, 0.82f, 1.0f});
    addCollider({{-314.5f, 0, 65.5f}, {-309.5f, 15.0f, 70.5f}});

    // Temple / Mandap stepped dome landmark
    vil.addBox({-308.0f, 3.5f, -72.0f}, {14.0f, 7.0f, 14.0f}, {0.94f, 0.62f, 0.32f, 1.0f}, 0.2f);
    roof.addDome({-308.0f, 7.0f, -72.0f}, 5.5f, 6.2f, 5.5f, 12, 8, {0.94f, 0.52f, 0.18f, 1.0f});
    roof.addCylinder({-308.0f, 14.0f, -72.0f}, 0.35f, 2.2f, 8, {0.96f, 0.78f, 0.18f, 1.0f});
    addCollider({{-315.0f, 0, -79.0f}, {-301.0f, 12.0f, -65.0f}});

    bc.flushInto(staticMeshes_);
}

void CityWorld::buildPetrolStations() {
    BatchCollector bc;
    auto& sign = bc.get(TexId::ShopSignPetrol, 0.1f, 0.45f, 0.6f);
    auto& conc = bc.get(TexId::Footpath, 0.08f, 0.7f);
    auto& accent = bc.get(TexId::White, 0.25f, 0.4f);

    Vec3 pumps[3] = {
        {148.0f, 0, 266.0f},   // Express Petrol Station
        {-206.0f, 0, -268.0f}, // NH44 Fuel & EV Pump
        {-56.0f, 0, -158.0f}   // Midtown Fuel Stop
    };
    for (const auto& p : pumps) {
        // Canopy
        sign.addBox({p.x, 5.4f, p.z}, {18.0f, 1.1f, 11.0f}, {1, 1, 1, 1}, 0.12f);
        accent.addBox({p.x, 6.0f, p.z}, {18.4f, 0.4f, 11.4f}, {0.94f, 0.42f, 0.08f, 1.0f});
        // Columns & pump islands
        for (float ox : {-6.5f, 6.5f}) {
            conc.addBox({p.x + ox, 2.7f, p.z - 3.6f}, {0.6f, 5.4f, 0.6f}, {0.82f, 0.84f, 0.86f, 1.0f});
            conc.addBox({p.x + ox, 2.7f, p.z + 3.6f}, {0.6f, 5.4f, 0.6f}, {0.82f, 0.84f, 0.86f, 1.0f});
        }
        accent.addBox({p.x - 3.0f, 1.0f, p.z}, {1.2f, 2.0f, 0.8f}, {0.10f, 0.36f, 0.78f, 1.0f});
        accent.addBox({p.x + 3.0f, 1.0f, p.z}, {1.2f, 2.0f, 0.8f}, {0.08f, 0.56f, 0.32f, 1.0f});
        // Fuel booth behind canopy
        conc.addBox({p.x, 2.1f, p.z - 8.5f}, {12.0f, 4.2f, 5.0f}, {0.90f, 0.90f, 0.88f, 1.0f}, 0.2f);
        addCollider({{p.x - 6.0f, 0, p.z - 11.0f}, {p.x + 6.0f, 4.2f, p.z - 6.0f}});
    }
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildRacingCircuit() {
    // Dedicated Closed Racing Circuit: Buddh City Circuit (x in 390..540, z in -260..90)
    // Smooth oval with technical S-chicane on the east side!
    const Vec3 pts[] = {
        {410, 0,   60},
        {410, 0,  -40},
        {410, 0, -140},
        {412, 0, -210},
        {440, 0, -242},
        {485, 0, -242},
        {516, 0, -206},
        {516, 0, -135},
        {496, 0,  -85}, // chicane inward
        {520, 0,  -30}, // chicane outward
        {518, 0,   42},
        {488, 0,   78},
        {438, 0,   78}
    };
    int n = int(sizeof(pts) / sizeof(pts[0]));
    for (int i = 0; i < n; ++i) {
        circuitWaypoints_.push_back(pts[i]);
        const Vec3& a = pts[i];
        const Vec3& b = pts[(i + 1) % n];
        addRoadVisual(a, b, 15.0f, TexId::CircuitTarmac, true, false, true);
    }

    // Circuit Grandstand, Pit Garages & Start/Finish Gantry
    BatchCollector bc;
    auto& conc = bc.get(TexId::White, 0.08f, 0.78f);
    auto& metal = bc.get(TexId::MetalBrushed, 0.65f, 0.35f);
    auto& accent = bc.get(TexId::White, 0.1f, 0.5f);

    // Start/Finish Gantry across main west straight (z = -60, x = 410)
    metal.addBox({410, 6.2f, -60}, {19.0f, 1.4f, 1.2f}, {0.16f, 0.18f, 0.22f, 1.0f});
    accent.addBox({410, 6.2f, -59.3f}, {17.0f, 0.8f, 0.15f}, {0.96f, 0.42f, 0.08f, 1.0f});
    metal.addBox({401, 3.1f, -60}, {0.8f, 6.2f, 0.8f}, {0.65f, 0.68f, 0.72f, 1.0f});
    metal.addBox({419, 3.1f, -60}, {0.8f, 6.2f, 0.8f}, {0.65f, 0.68f, 0.72f, 1.0f});

    // Main Grandstand (east of pit lane / straight at x=438..454)
    conc.addBox({444, 4.5f, -60}, {14.0f, 9.0f, 52.0f}, {0.78f, 0.80f, 0.82f, 1.0f}, 0.2f);
    accent.addBox({444, 9.8f, -60}, {16.0f, 0.9f, 56.0f}, {0.10f, 0.34f, 0.68f, 1.0f});
    addCollider({{437, 0, -86}, {451, 9.0f, -34}});

    // Pit garage row
    conc.addBox({390, 3.2f, -60}, {10.0f, 6.4f, 44.0f}, {0.86f, 0.86f, 0.84f, 1.0f}, 0.25f);
    addCollider({{385, 0, -82}, {395, 6.4f, -38}});

    // Trackside checkered line at start/finish
    auto& kerb = bc.get(TexId::CheckerKerb, 0.0f, 0.65f, 0, true, false, false);
    kerb.addQuad({402.5f, 0.06f, -61.5f}, {417.5f, 0.06f, -61.5f}, {417.5f, 0.06f, -58.5f}, {402.5f, 0.06f, -58.5f},
                 {0, 1, 0}, {1, 1, 1, 1}, 0, 0, 6, 1);

    bc.flushInto(staticMeshes_);
}

void CityWorld::buildStuntAndParkourArena() {
    // Skyline Stunt & Parkour Arena: x in [378..552], z in [145..365]
    BatchCollector bc;
    auto& stunt = bc.get(TexId::StuntGrid, 0.15f, 0.55f, 0.15f, true, false, true);
    auto& orange = bc.get(TexId::White, 0.1f, 0.45f, 0.25f);
    auto& steel = bc.get(TexId::MetalBrushed, 0.72f, 0.32f);

    // Track 1: North Launch Ramp -> Gap Jump -> Elevated Sky Platform 1 (y=6.0)
    stunt.addRampSlope({415, 0.05f, 175}, {415, 5.8f, 208}, 11.0f, 0.7f, {0.95f, 0.52f, 0.12f, 1.0f}, 0.2f);
    ramps_.push_back({{415, 0.0f, 175}, {415, 5.8f, 208}, 5.5f, 1.05f, 0.0f});

    // Landing Deck 1 (z = 224..268, y = 5.8) -> 16m thrilling jump gap!
    stunt.addBox({415, 5.3f, 246}, {14.0f, 1.0f, 44.0f}, {0.16f, 0.68f, 0.88f, 1.0f}, 0.18f);
    decks_.push_back({{{408, 4.5f, 224}, {422, 6.2f, 268}}, 5.8f, 1.05f, 0.0f});
    steel.addBox({410, 2.5f, 232}, {1.2f, 5.0f, 1.2f}, {0.45f, 0.48f, 0.52f, 1.0f});
    steel.addBox({420, 2.5f, 260}, {1.2f, 5.0f, 1.2f}, {0.45f, 0.48f, 0.52f, 1.0f});

    // Step-up ramp to Sky Deck 2 (y=11.0)
    stunt.addRampSlope({415, 5.8f, 268}, {415, 10.6f, 298}, 10.0f, 0.7f, {0.96f, 0.72f, 0.14f, 1.0f}, 0.2f);
    ramps_.push_back({{415, 5.8f, 268}, {415, 10.6f, 298}, 5.0f, 1.05f, 0.0f});

    // High Sky Deck 2 + Turnaround Parkour Beam heading East
    stunt.addBox({432, 10.1f, 314}, {48.0f, 1.0f, 28.0f}, {0.12f, 0.78f, 0.46f, 1.0f}, 0.15f);
    decks_.push_back({{{408, 9.2f, 300}, {456, 11.2f, 328}}, 10.6f, 1.05f, 0.0f});
    steel.addBox({414, 5.0f, 314}, {1.4f, 10.0f, 1.4f}, {0.45f, 0.48f, 0.52f, 1.0f});
    steel.addBox({448, 5.0f, 314}, {1.4f, 10.0f, 1.4f}, {0.45f, 0.48f, 0.52f, 1.0f});

    // Parkour Narrow Elevated Bridge (y=10.6, width 8m) going east -> Descent Ramp to Ground
    stunt.addBox({476, 10.1f, 314}, {42.0f, 1.0f, 8.5f}, {0.88f, 0.22f, 0.42f, 1.0f}, 0.2f);
    decks_.push_back({{{455, 9.2f, 309.75f}, {497, 11.2f, 318.25f}}, 10.6f, 1.05f, 0.0f});
    stunt.addRampSlope({497, 10.6f, 314}, {534, 0.05f, 314}, 10.0f, 0.8f, {0.95f, 0.52f, 0.12f, 1.0f}, 0.18f);
    ramps_.push_back({{497, 10.6f, 314}, {534, 0.0f, 314}, 5.0f, 1.05f, 0.0f});

    // Twin side kicker jump ramps (freestyle big air!)
    stunt.addRampSlope({482, 0.05f, 185}, {482, 4.4f, 206}, 10.0f, 0.6f, {0.96f, 0.36f, 0.12f, 1.0f}, 0.2f);
    ramps_.push_back({{482, 0.0f, 185}, {482, 4.4f, 206}, 5.0f, 1.02f, 0.0f});
    stunt.addRampSlope({482, 4.4f, 232}, {482, 0.05f, 256}, 12.0f, 0.6f, {0.14f, 0.64f, 0.90f, 1.0f}, 0.2f);
    ramps_.push_back({{482, 4.4f, 232}, {482, 0.0f, 256}, 6.0f, 1.02f, 0.0f});

    // Bright guide pylons flanking stunt checkpoints
    stuntCheckpoints_ = {
        {{415, 0.5f, 168}, 9.0f},
        {{415, 6.2f, 206}, 9.0f},
        {{415, 6.2f, 246}, 9.0f},
        {{415, 11.0f, 314}, 10.0f},
        {{476, 11.0f, 314}, 9.0f},
        {{538, 0.5f, 314}, 10.0f},
        {{482, 4.8f, 206}, 9.0f},
        {{482, 0.5f, 266}, 10.0f}
    };
    for (const auto& cp : stuntCheckpoints_) {
        orange.addCylinder({cp.pos.x - 5.8f, cp.pos.y + 1.8f, cp.pos.z}, 0.28f, 3.6f, 8, {0.98f, 0.68f, 0.08f, 1.0f});
        orange.addCylinder({cp.pos.x + 5.8f, cp.pos.y + 1.8f, cp.pos.z}, 0.28f, 3.6f, 8, {0.98f, 0.68f, 0.08f, 1.0f});
    }
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildParkingLot() {
    // Grand Mall Parking Lot: x in [24..104], z in [142..218]
    BatchCollector bc;
    auto& lot = bc.get(TexId::Asphalt, 0.04f, 0.62f, 0, true, false, false);
    auto& lines = bc.get(TexId::White, 0.0f, 0.65f, 0.0f, false, false, false);
    lot.addQuad({24, 0.03f, 142}, {104, 0.03f, 142}, {104, 0.03f, 218}, {24, 0.03f, 218},
                {0, 1, 0}, {0.82f, 0.82f, 0.84f, 1.0f}, 0, 0, 4, 4);

    for (int i = 0; i < 6; ++i) {
        float px = 34.0f + i * 11.0f;
        lines.addBox({px - 2.0f, 0.045f, 162.0f}, {0.16f, 0.02f, 6.2f}, {0.96f, 0.86f, 0.16f, 1.0f});
        lines.addBox({px + 2.0f, 0.045f, 162.0f}, {0.16f, 0.02f, 6.2f}, {0.96f, 0.86f, 0.16f, 1.0f});
        parkingBays_.push_back({{px, 0.0f, 162.0f}, 0.0f, 3.6f, 6.4f});
    }
    // Mall facade on south edge
    auto& mall = bc.get(TexId::BuildingGlass, 0.45f, 0.25f, 0.35f, false, false, true, false,
                        {1, 1, 1, 1}, TexId::EmissiveWindows);
    mall.addBox({64, 9.0f, 206}, {68.0f, 18.0f, 18.0f}, {0.84f, 0.78f, 0.70f, 1.0f}, 0.12f);
    addCollider({{30, 0, 197}, {98, 18.0f, 215}});
    bc.flushInto(staticMeshes_);
}

void CityWorld::buildStreetProps() {
    // 1. Instanced Indian Neem/Banyan Trees (trunk + lush canopy)
    InstancedPropGroup trees;
    trees.maxDrawDist = 290.0f;
    trees.mesh.mat.albedoTex = TexId::White;
    trees.mesh.mat.roughness = 0.86f;
    trees.mesh.mat.castShadow = true;
    trees.mesh.addCylinder({0, 2.0f, 0}, 0.32f, 4.0f, 7, {0.34f, 0.22f, 0.14f, 1.0f});
    trees.mesh.addDome({0, 3.8f, 0}, 2.9f, 2.6f, 2.9f, 9, 6, {0.16f, 0.44f, 0.18f, 1.0f});
    trees.mesh.addDome({0.9f, 4.8f, 0.6f}, 2.0f, 1.9f, 2.0f, 8, 5, {0.20f, 0.50f, 0.20f, 1.0f});
    trees.mesh.computeBounds();

    uint32_t seed = 42;
    auto pushTree = [&](float x, float z, float s) {
        trees.transforms.push_back(Mat4::trs({x, 0, z}, hashRange(seed++, 0, kTwoPi), 0, 0, {s, s, s}));
        float tint = hashRange(seed++, 0.82f, 1.15f);
        trees.colors.push_back({tint * 0.96f, tint, tint * 0.92f, 1.0f});
    };
    // Along boulevards, parks, village
    for (float z = -300.0f; z <= 300.0f; z += 36.0f) {
        if (std::fabs(z) < 15.0f || std::fabs(std::fabs(z) - 120.0f) < 15.0f || std::fabs(std::fabs(z) - 240.0f) < 15.0f) continue;
        pushTree(-132.0f, z, hashRange(seed++, 0.9f, 1.35f));
        pushTree(-108.0f, z, hashRange(seed++, 0.85f, 1.25f));
        pushTree( 132.0f, z, hashRange(seed++, 0.9f, 1.30f));
        pushTree(-254.0f, z, hashRange(seed++, 1.0f, 1.55f));
        pushTree(-324.0f, z, hashRange(seed++, 1.1f, 1.65f));
        // Frame main South/North boulevard with lush neem trees!
        if (std::fabs(z) > 135.0f && std::fabs(z) < 230.0f) {
            pushTree(-14.5f, z, hashRange(seed++, 0.95f, 1.35f));
            pushTree( 14.5f, z, hashRange(seed++, 0.95f, 1.35f));
        }
    }
    instancedGroups_.push_back(std::move(trees));

    // 2. Instanced Streetlights (emissive warm lamps at dusk/night!)
    InstancedPropGroup lamps;
    lamps.maxDrawDist = 250.0f;
    lamps.mesh.mat.albedoTex = TexId::MetalBrushed;
    lamps.mesh.mat.metallic = 0.65f;
    lamps.mesh.mat.roughness = 0.42f;
    lamps.mesh.mat.castShadow = false;
    lamps.mesh.addCylinder({0, 3.6f, 0}, 0.14f, 7.2f, 6, {0.35f, 0.38f, 0.42f, 1.0f});
    lamps.mesh.addBox({1.0f, 7.1f, 0}, {2.2f, 0.16f, 0.22f}, {0.35f, 0.38f, 0.42f, 1.0f});
    lamps.mesh.computeBounds();

    InstancedPropGroup lampBulbs;
    lampBulbs.maxDrawDist = 260.0f;
    lampBulbs.mesh.mat.albedoTex = TexId::White;
    lampBulbs.mesh.mat.emissiveScale = 2.4f;
    lampBulbs.mesh.mat.castShadow = false;
    lampBulbs.mesh.addBox({1.9f, 6.95f, 0}, {0.65f, 0.14f, 0.34f}, {1.0f, 0.88f, 0.60f, 1.0f});
    lampBulbs.mesh.computeBounds();

    for (float c : {-240.0f, -120.0f, 0.0f, 120.0f, 240.0f}) {
        for (float z = -300.0f; z <= 300.0f; z += 48.0f) {
            if (c == 0.0f && std::fabs(z) < 185.0f) continue; // skip flyover core
            lamps.transforms.push_back(Mat4::trs({c - 9.4f, 0, z}, 0.0f, 0, 0, {1, 1, 1}));
            lamps.colors.push_back({1, 1, 1, 1});
            lampBulbs.transforms.push_back(Mat4::trs({c - 9.4f, 0, z}, 0.0f, 0, 0, {1, 1, 1}));
            lampBulbs.colors.push_back({1.0f, 0.90f, 0.62f, 1.0f});
        }
    }
    instancedGroups_.push_back(std::move(lamps));
    instancedGroups_.push_back(std::move(lampBulbs));

    // 3. Instanced Traffic Signal Gantries at key intersections
    InstancedPropGroup sigPosts;
    sigPosts.maxDrawDist = 220.0f;
    sigPosts.mesh.mat.albedoTex = TexId::White;
    sigPosts.mesh.mat.metallic = 0.55f;
    sigPosts.mesh.mat.roughness = 0.45f;
    sigPosts.mesh.addCylinder({0, 2.9f, 0}, 0.14f, 5.8f, 6, {0.18f, 0.20f, 0.24f, 1.0f});
    sigPosts.mesh.addBox({0, 5.1f, 0}, {0.52f, 1.45f, 0.42f}, {0.10f, 0.10f, 0.12f, 1.0f});
    sigPosts.mesh.computeBounds();
    for (float ix : {-240.0f, -120.0f, 0.0f, 120.0f, 240.0f}) {
        for (float iz : {-240.0f, -120.0f, 0.0f, 120.0f, 240.0f}) {
            sigPosts.transforms.push_back(Mat4::trs({ix + 9.2f, 0, iz + 9.2f}, 0, 0, 0, {1, 1, 1}));
            sigPosts.colors.push_back({1, 1, 1, 1});
            sigPosts.transforms.push_back(Mat4::trs({ix - 9.2f, 0, iz - 9.2f}, kPi, 0, 0, {1, 1, 1}));
            sigPosts.colors.push_back({1, 1, 1, 1});
        }
    }
    instancedGroups_.push_back(std::move(sigPosts));
}

void CityWorld::buildTrafficGraph() {
    // Authentic Indian LEFT-HAND traffic loops along main city grid & NH44 Ring Expressway!
    // Each loop runs clockwise around blocks so vehicles stay on the LEFT side of their travel direction.
    auto addLoop = [&](const std::vector<Vec3>& pts, float speedMs, bool nsFlags) {
        int start = static_cast<int>(trafficNodes_.size());
        int n = static_cast<int>(pts.size());
        for (int i = 0; i < n; ++i) {
            TrafficLaneNode node;
            node.pos = pts[i];
            node.speedLimitMs = speedMs;
            const Vec3& nxt = pts[(i + 1) % n];
            node.nsAxis = std::fabs(nxt.z - node.pos.z) > std::fabs(nxt.x - node.pos.x);
            node.nextIdx[0] = start + ((i + 1) % n);
            node.nextCount = 1;
            // Signal stops near inner intersections
            if (nsFlags) {
                bool nearInterX = std::fabs(std::fmod(std::fabs(node.pos.x) + 12.0f, 120.0f) - 12.0f) < 12.0f;
                bool nearInterZ = std::fabs(std::fmod(std::fabs(node.pos.z) + 12.0f, 120.0f) - 12.0f) < 12.0f;
                node.isSignalStop = nearInterX && nearInterZ && std::fabs(node.pos.x) < 250.0f && std::fabs(node.pos.z) < 250.0f;
            }
            trafficNodes_.push_back(node);
        }
    };

    // Outer NH44 Ring CCW & CW (Left-hand traffic: outer CW=right side? Wait: heading +Z on x=-340 -> left side is +X = -335!)
    // Inner lane on ring going South (+Z) at x=-335, East (+X) at z=335, North (-Z) at x=335, West (-X) at z=-335
    addLoop({{-335,0,-335}, {-335,0,-120}, {-335,0,0}, {-335,0,120}, {-335,0,335},
             {-120,0,335}, {0,0,335}, {120,0,335}, {335,0,335},
             {335,0,120}, {335,0,0}, {335,0,-120}, {335,0,-335},
             {120,0,-335}, {0,0,-335}, {-120,0,-335}}, 21.0f, false);

    // Opposite ring lane
    addLoop({{-345,0,345}, {-345,0,120}, {-345,0,0}, {-345,0,-120}, {-345,0,-345},
             {-120,0,-345}, {0,0,-345}, {120,0,-345}, {345,0,-345},
             {345,0,-120}, {345,0,0}, {345,0,120}, {345,0,345},
             {120,0,345}, {0,0,345}, {-120,0,345}}, 22.0f, false);

    // Inner City Loop A (left-hand traffic around x in [-120..120], z in [-120..120])
    addLoop({{-116,0,-116}, {-116,0,0}, {-116,0,116}, {0,0,116}, {116,0,116},
             {116,0,0}, {116,0,-116}, {0,0,-116}}, 12.5f, true);

    // Inner City Loop B (West & South boulevard)
    addLoop({{-236,0,-236}, {-236,0,0}, {-236,0,236}, {0,0,236}, {236,0,236},
             {236,0,0}, {236,0,-236}, {0,0,-236}}, 14.0f, true);

    // Reverse Midtown loop
    addLoop({{-124,0,124}, {-124,0,0}, {-124,0,-124}, {0,0,-124}, {124,0,-124},
             {124,0,0}, {124,0,124}, {0,0,124}}, 12.0f, true);

    // Street race loop (exciting downtown + bazaar + flyover run!)
    streetRaceWaypoints_ = {
        {  3.5f, 0.0f,  210.0f},
        {  3.5f, 6.5f,   90.0f},
        {  3.5f, 6.5f,  -90.0f},
        {  3.5f, 0.0f, -236.0f},
        {120.0f, 0.0f, -236.0f},
        {236.0f, 0.0f, -236.0f},
        {236.0f, 0.0f, -120.0f},
        {236.0f, 0.0f,    0.0f},
        {236.0f, 0.0f,  120.0f},
        {236.0f, 0.0f,  236.0f},
        {120.0f, 0.0f,  236.0f}
    };

    // Quick race loop (fast ring expressway dash)
    quickRaceWaypoints_ = {
        {-120, 0, -335}, {0, 0, -335}, {120, 0, -335}, {335, 0, -335},
        { 335, 0, -120}, {335, 0, 120}, {335, 0, 335},
        { 120, 0,  335}, {-120, 0, 335}, {-335, 0, 335},
        {-335, 0,  120}, {-335, 0, -120}, {-335, 0, -335}
    };

    // Checkpoint city tour route
    checkpointRoute_ = {
        {   4, 0,  195},
        {   4, 6.5f, 0},
        {   4, 0, -195},
        { 118, 0, -238},
        { 238, 0, -118},
        { 238, 0,  118},
        { 120, 0,  238},
        { -60, 0,   60},
        {-118, 0,  120},
        {-240, 0,  120}
    };
}

void CityWorld::buildPedestrianPaths() {
    // Footpaths strictly outside road carriageways & buildings
    pedestrianPaths_ = {
        {{-106, 0,  59}, {-26, 0,  59}, DistrictId::CommercialMarket},
        {{-106, 0,  61}, {-26, 0,  61}, DistrictId::CommercialMarket},
        {{-106, 0,  18}, {-26, 0,  18}, DistrictId::CommercialMarket},
        {{-106, 0, 102}, {-26, 0, 102}, DistrictId::CommercialMarket},
        {{-130, 0, -90}, {-130, 0,  90}, DistrictId::Residential},
        {{-110, 0, -90}, {-110, 0, -16}, DistrictId::CityCentre},
        {{  11, 0, -95}, {  11, 0,  95}, DistrictId::CityCentre},
        {{ 130, 0, -95}, { 130, 0,  95}, DistrictId::CityCentre},
        {{-296, 0,-180}, {-296, 0, 180}, DistrictId::VillageOutskirts},
        {{-280, 0,-160}, {-280, 0, 160}, DistrictId::VillageOutskirts},
        {{-130, 0, 140}, {-130, 0, 220}, DistrictId::Industrial},
        {{ 104, 0, 144}, {  24, 0, 144}, DistrictId::CityCentre}
    };
}

void CityWorld::buildLandmarks() {
    pois_ = {
        {"West Residency Enclave", DistrictId::Residential,      {-176, 0,   0}, 45.0f, 0},
        {"Chandni Bazaar Market",  DistrictId::CommercialMarket, { -66, 0,  60}, 45.0f, 5},
        {"Cyber IT Park Plaza",    DistrictId::CityCentre,       {  66, 0, -48}, 45.0f, 0},
        {"Peenya Industrial Area", DistrictId::Industrial,       {-178, 0, 180}, 45.0f, 0},
        {"NH44 Ring Expressway",   DistrictId::Highway,          {   0, 0,-340}, 50.0f, 0},
        {"Sonpur Village",         DistrictId::VillageOutskirts, {-288, 0,  10}, 45.0f, 0},
        {"NH44 Central Flyover",   DistrictId::FlyoverDistrict,  {   0, 6.5f, 0}, 40.0f, 0},
        {"Metro Underpass",        DistrictId::CityCentre,       {   0,-3.6f,120}, 35.0f, 0},
        {"Buddh City Circuit",     DistrictId::RacingCircuit,    { 410, 0, -60}, 45.0f, 3},
        {"Skyline Stunt Arena",    DistrictId::StuntArena,       { 415, 0, 175}, 45.0f, 4},
        {"Grand Mall Parking Lot", DistrictId::CityCentre,       {  64, 0, 162}, 32.0f, 2},
        {"Express Petrol Station", DistrictId::Highway,          { 148, 0, 266}, 18.0f, 1},
        {"NH44 Fuel & EV Pump",    DistrictId::Highway,          {-206, 0,-268}, 18.0f, 1},
        {"Midtown Fuel Stop",      DistrictId::CityCentre,       { -56, 0,-158}, 18.0f, 1}
    };
}

const PoiLandmark* CityWorld::findNearestPoi(const Vec3& pos, float maxDist) const {
    const PoiLandmark* best = nullptr;
    float bestD = maxDist;
    for (const auto& p : pois_) {
        float d = distXZ(pos, p.pos);
        if (d < bestD) { bestD = d; best = &p; }
    }
    return best;
}

const PoiLandmark* CityWorld::findNearestPetrol(const Vec3& pos, float maxDist) const {
    const PoiLandmark* best = nullptr;
    float bestD = maxDist;
    for (const auto& p : pois_) {
        if (p.kind != 1) continue;
        float d = distXZ(pos, p.pos);
        if (d < bestD) { bestD = d; best = &p; }
    }
    return best;
}

} // namespace isd
