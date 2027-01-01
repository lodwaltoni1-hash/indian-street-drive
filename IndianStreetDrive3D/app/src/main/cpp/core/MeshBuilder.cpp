#include "MeshData.h"
#include "Catalog.h"
#include <cmath>

namespace isd {

void rebuildWheelCpuMeshes(VehicleCpuModel& m, const VehicleSpec& spec, int wheelStyle) {
    m.tireMesh.clear();
    m.rimMesh.clear();
    m.caliperMesh.clear();
    m.wheelStyle = wheelStyle;

    float r = spec.wheelRadius;
    float w = spec.wheelWidth;
    const auto& wheels = getWheelCatalog();
    const WheelSpec& ws = wheels[std::clamp(wheelStyle, 0, int(wheels.size()) - 1)];

    // Tire outer barrel + sidewalls
    m.tireMesh.mat.albedoTex = TexId::TireTread;
    m.tireMesh.mat.roughness = 0.88f;
    m.tireMesh.mat.metallic = 0.04f;
    m.tireMesh.addCylinder({0, 0, 0}, r, w, 16, {0.10f, 0.10f, 0.11f, 1.0f}, true);
    m.tireMesh.computeBounds();

    // Rim hub & spokes
    m.rimMesh.mat.albedoTex = TexId::MetalBrushed;
    m.rimMesh.mat.baseColor = ws.color;
    m.rimMesh.mat.metallic = ws.metallic;
    m.rimMesh.mat.roughness = ws.roughness;
    float rimR = r * 0.66f;
    m.rimMesh.addCylinder({0, 0, 0}, rimR * 0.30f, w * 1.06f, 10, ws.color, true);
    // Rim lip ring (front/back faces emulated with thin cylinder)
    m.rimMesh.addCylinder({0, 0, 0}, rimR, w * 0.86f, 14, ws.color * 0.85f, true);
    int spokes = std::max(4, ws.spokes);
    for (int i = 0; i < spokes; ++i) {
        float a = kTwoPi * float(i) / float(spokes);
        float sy = std::sin(a) * rimR * 0.52f;
        float sz = std::cos(a) * rimR * 0.52f;
        m.rimMesh.addBox({w * 0.48f, sy, sz}, {0.03f, rimR * 0.72f, 0.042f}, ws.color, 1.0f, 0.0f);
        m.rimMesh.addBox({-w * 0.48f, sy, sz}, {0.03f, rimR * 0.72f, 0.042f}, ws.color, 1.0f, 0.0f);
    }
    m.rimMesh.computeBounds();

    // Sporty painted brake caliper inside wheel
    m.caliperMesh.mat.albedoTex = TexId::White;
    m.caliperMesh.mat.roughness = 0.32f;
    m.caliperMesh.mat.metallic = 0.4f;
    Vec4 calCol = (spec.vClass == VehicleClass::Hypercar || spec.vClass == VehicleClass::SportsCoupe)
                  ? Vec4{0.92f, 0.14f, 0.12f, 1.0f} : Vec4{0.48f, 0.50f, 0.54f, 1.0f};
    m.caliperMesh.addBox({0, r * 0.25f, r * 0.30f}, {w * 0.65f, r * 0.30f, r * 0.24f}, calCol);
    m.caliperMesh.computeBounds();
}

VehicleCpuModel buildVehicleCpuModel(const VehicleSpec& spec, int wheelStyle) {
    VehicleCpuModel m;
    float L = spec.length, W = spec.width, H = spec.height;
    float gc = spec.groundClearance;
    float hw = W * 0.5f, hl = L * 0.5f;
    float bodyBase = gc + spec.wheelRadius * 0.42f;

    m.bodyPaint.mat.albedoTex = TexId::White;
    m.bodyPaint.mat.metallic = 0.62f;
    m.bodyPaint.mat.roughness = 0.22f;

    m.trimDark.mat.albedoTex = TexId::White;
    m.trimDark.mat.metallic = 0.15f;
    m.trimDark.mat.roughness = 0.72f;

    m.glass.mat.albedoTex = TexId::White;
    m.glass.mat.baseColor = {0.10f, 0.18f, 0.28f, 0.56f};
    m.glass.mat.metallic = 0.85f;
    m.glass.mat.roughness = 0.06f;
    m.glass.mat.isGlass = true;
    m.glass.mat.castShadow = false;

    m.chrome.mat.albedoTex = TexId::MetalBrushed;
    m.chrome.mat.metallic = 0.96f;
    m.chrome.mat.roughness = 0.12f;

    m.mirrorGlass.mat.albedoTex = TexId::White;
    m.mirrorGlass.mat.metallic = 1.0f;
    m.mirrorGlass.mat.roughness = 0.02f;
    m.mirrorGlass.mat.isMirror = true;
    m.mirrorGlass.mat.castShadow = false;

    m.interiorWheel.mat.albedoTex = TexId::White;
    m.interiorWheel.mat.roughness = 0.65f;

    m.headlightMesh.mat.albedoTex = TexId::White;
    m.headlightMesh.mat.emissiveScale = 2.8f;
    m.headlightMesh.mat.castShadow = false;

    m.brakeLightMesh.mat.albedoTex = TexId::White;
    m.brakeLightMesh.mat.emissiveScale = 2.2f;
    m.brakeLightMesh.mat.castShadow = false;

    m.revLightMesh.mat.albedoTex = TexId::White;
    m.revLightMesh.mat.emissiveScale = 2.4f;
    m.revLightMesh.mat.castShadow = false;

    m.indLeftMesh.mat.albedoTex = TexId::White;
    m.indLeftMesh.mat.emissiveScale = 2.6f;
    m.indLeftMesh.mat.castShadow = false;

    m.indRightMesh.mat.albedoTex = TexId::White;
    m.indRightMesh.mat.emissiveScale = 2.6f;
    m.indRightMesh.mat.castShadow = false;

    const Vec4 white{1, 1, 1, 1};
    const Vec4 darkTrim{0.10f, 0.11f, 0.13f, 1.0f};
    const Vec4 interior{0.14f, 0.14f, 0.16f, 1.0f};
    const Vec4 chromeCol{0.92f, 0.94f, 0.96f, 1.0f};
    const Vec4 hlCol{1.0f, 0.96f, 0.84f, 1.0f};
    const Vec4 blCol{1.0f, 0.10f, 0.08f, 1.0f};
    const Vec4 amber{1.0f, 0.62f, 0.06f, 1.0f};

    // Wheel offsets (FL=+X,+Z; FR=-X,+Z; RL=+X,-Z; RR=-X,-Z)
    float halfTrack = spec.trackWidth * 0.5f;
    float halfWb = spec.wheelbase * 0.5f;
    m.wheelCount = spec.wheelCount;
    if (spec.wheelCount == 3) {
        m.wheelOffsets[0] = { 0.0f, spec.wheelRadius, halfWb };
        m.wheelOffsets[1] = { halfTrack, spec.wheelRadius, -halfWb };
        m.wheelOffsets[2] = {-halfTrack, spec.wheelRadius, -halfWb };
        m.wheelOffsets[3] = { 0.0f, spec.wheelRadius, 0.0f };
    } else if (spec.wheelCount == 2) {
        m.wheelOffsets[0] = { 0.0f, spec.wheelRadius, halfWb };
        m.wheelOffsets[1] = { 0.0f, spec.wheelRadius, -halfWb };
        m.wheelOffsets[2] = { 0.0f, 0, 0 };
        m.wheelOffsets[3] = { 0.0f, 0, 0 };
    } else {
        m.wheelOffsets[0] = { halfTrack, spec.wheelRadius,  halfWb };
        m.wheelOffsets[1] = {-halfTrack, spec.wheelRadius,  halfWb };
        m.wheelOffsets[2] = { halfTrack, spec.wheelRadius, -halfWb };
        m.wheelOffsets[3] = {-halfTrack, spec.wheelRadius, -halfWb };
    }

    if (spec.vClass == VehicleClass::AutoRickshaw) {
        // Classic Indian Auto-Rickshaw (Yellow lower / Green or selected canopy + handlebars!)
        m.bodyPaint.addBox({0, bodyBase + 0.30f, 0.0f}, {W * 0.96f, 0.58f, L * 0.92f}, white);
        m.bodyPaint.addBox({0, bodyBase + 0.52f, hl * 0.62f}, {W * 0.58f, 0.52f, L * 0.30f}, white);
        // Classic dark green/canvas top canopy
        m.trimDark.addBox({0, H - 0.14f, -0.10f}, {W * 0.98f, 0.28f, L * 0.80f}, {0.08f, 0.42f, 0.20f, 1.0f});
        for (float px : {-hw * 0.88f, hw * 0.88f}) {
            m.chrome.addCylinder({px, bodyBase + 0.88f,  hl * 0.45f}, 0.025f, 0.95f, 6, chromeCol);
            m.chrome.addCylinder({px, bodyBase + 0.88f, -hl * 0.82f}, 0.025f, 0.95f, 6, chromeCol);
        }
        m.glass.addBox({0, bodyBase + 0.95f, hl * 0.52f}, {W * 0.72f, 0.46f, 0.05f}, {0.12f, 0.22f, 0.32f, 0.55f});
        m.trimDark.addBox({0, bodyBase + 0.25f, -0.35f}, {W * 0.82f, 0.36f, 0.65f}, interior);
        m.interiorWheel.addBox({0, bodyBase + 0.68f, hl * 0.28f}, {0.62f, 0.05f, 0.05f}, chromeCol);
        m.headlightMesh.addCylinder({0, bodyBase + 0.52f, hl * 0.96f}, 0.12f, 0.08f, 10, hlCol);
        m.brakeLightMesh.addBox({ hw * 0.68f, bodyBase + 0.38f, -hl * 0.96f}, {0.22f, 0.14f, 0.08f}, blCol);
        m.brakeLightMesh.addBox({-hw * 0.68f, bodyBase + 0.38f, -hl * 0.96f}, {0.22f, 0.14f, 0.08f}, blCol);
        m.cockpitEye = {0.0f, bodyBase + 1.10f, 0.05f};
        m.mirrorPos = {0.0f, bodyBase + 1.12f, hl * 0.46f};
        m.mirrorGlass.addQuad({-0.14f, bodyBase + 1.07f, hl * 0.45f}, {0.14f, bodyBase + 1.07f, hl * 0.45f},
                              {0.14f, bodyBase + 1.18f, hl * 0.45f}, {-0.14f, bodyBase + 1.18f, hl * 0.45f}, {0, 0, -1}, white);
        m.exhaustPos[0] = {-0.35f, gc + 0.12f, -hl * 0.92f};
        m.exhaustCount = 1;
    } else if (spec.vClass == VehicleClass::Motorcycle || spec.vClass == VehicleClass::Scooter) {
        // Stylized detailed 2-wheeler with seat, tank/apron, forks, rider silhouette, handlebars & headlight
        bool isScoot = (spec.vClass == VehicleClass::Scooter);
        m.bodyPaint.addBox({0, bodyBase + 0.32f, isScoot ? -0.10f : 0.18f}, {W * 0.56f, 0.36f, L * 0.46f}, white);
        if (isScoot) {
            m.bodyPaint.addBox({0, bodyBase + 0.48f, hl * 0.56f}, {W * 0.68f, 0.64f, 0.32f}, white);
        }
        // Seat
        m.trimDark.addBox({0, bodyBase + 0.46f, -0.25f}, {W * 0.42f, 0.14f, L * 0.38f}, interior);
        // Front fork & handlebar
        m.chrome.addCylinder({0.0f, bodyBase + 0.48f, hl * 0.58f}, 0.04f, 0.68f, 8, chromeCol);
        m.interiorWheel.addBox({0, bodyBase + 0.80f, hl * 0.46f}, {W * 0.96f, 0.04f, 0.04f}, chromeCol);
        // Headlight & tail
        m.headlightMesh.addCylinder({0, bodyBase + 0.66f, hl * 0.72f}, 0.10f, 0.08f, 10, hlCol);
        m.brakeLightMesh.addBox({0, bodyBase + 0.48f, -hl * 0.72f}, {0.18f, 0.09f, 0.08f}, blCol);
        // Rider torso + helmet
        m.trimDark.addBox({0, bodyBase + 0.82f, -0.14f}, {0.34f, 0.52f, 0.24f}, {0.16f, 0.22f, 0.30f, 1.0f});
        m.bodyPaint.addDome({0, bodyBase + 1.24f, -0.06f}, 0.16f, 0.17f, 0.18f, 10, 8, {0.92f, 0.24f, 0.14f, 1.0f});
        m.cockpitEye = {0.0f, bodyBase + 1.24f, 0.18f};
        m.mirrorGlass.addQuad({-0.36f, bodyBase + 0.88f, hl * 0.42f}, {-0.22f, bodyBase + 0.88f, hl * 0.42f},
                              {-0.22f, bodyBase + 0.96f, hl * 0.42f}, {-0.36f, bodyBase + 0.96f, hl * 0.42f}, {0, 0, -1}, white);
        m.exhaustPos[0] = {-0.22f, gc + 0.16f, -hl * 0.68f};
        m.exhaustCount = 1;
    } else if (spec.vClass == VehicleClass::Bus) {
        // Indian Mahanagar City Bus with panoramic windows, destination board & roof AC pods
        m.bodyPaint.addBox({0, bodyBase + H * 0.44f, 0}, {W, H * 0.84f, L}, white);
        m.trimDark.addBox({0, gc + 0.14f, 0}, {W * 0.98f, 0.28f, L * 0.98f}, darkTrim);
        // Wrap-around window band
        m.glass.addBox({0, bodyBase + H * 0.56f, 0.0f}, {W + 0.03f, H * 0.34f, L * 0.92f}, {0.10f, 0.18f, 0.28f, 0.58f});
        m.glass.addBox({0, bodyBase + H * 0.54f, hl + 0.02f}, {W * 0.92f, H * 0.42f, 0.06f}, {0.10f, 0.18f, 0.28f, 0.58f});
        // Route destination LED board
        m.headlightMesh.addBox({0, H - 0.34f, hl + 0.03f}, {W * 0.62f, 0.24f, 0.06f}, {1.0f, 0.62f, 0.10f, 1.0f});
        // Roof AC unit
        m.trimDark.addBox({0, H + 0.12f, 0.6f}, {W * 0.56f, 0.30f, 2.8f}, {0.82f, 0.84f, 0.86f, 1.0f});
        // Headlights / Brake / Rev / Indicators
        for (float sx : {-1.0f, 1.0f}) {
            m.headlightMesh.addBox({sx * hw * 0.72f, bodyBase + 0.45f, hl + 0.02f}, {0.38f, 0.20f, 0.06f}, hlCol);
            m.brakeLightMesh.addBox({sx * hw * 0.76f, bodyBase + 0.58f, -hl - 0.02f}, {0.26f, 0.36f, 0.06f}, blCol);
            m.revLightMesh.addBox({sx * hw * 0.56f, bodyBase + 0.42f, -hl - 0.02f}, {0.18f, 0.12f, 0.06f}, white);
        }
        m.indLeftMesh.addBox({ hw * 0.88f, bodyBase + 0.45f,  hl + 0.02f}, {0.16f, 0.14f, 0.06f}, amber);
        m.indLeftMesh.addBox({ hw * 0.88f, bodyBase + 0.42f, -hl - 0.02f}, {0.16f, 0.14f, 0.06f}, amber);
        m.indRightMesh.addBox({-hw * 0.88f, bodyBase + 0.45f,  hl + 0.02f}, {0.16f, 0.14f, 0.06f}, amber);
        m.indRightMesh.addBox({-hw * 0.88f, bodyBase + 0.42f, -hl - 0.02f}, {0.16f, 0.14f, 0.06f}, amber);
        m.cockpitEye = {-hw * 0.46f, H * 0.66f, hl - 1.1f};
        m.mirrorPos = {-hw * 0.46f, H * 0.74f, hl - 0.5f};
        m.mirrorGlass.addQuad({-hw * 0.60f, H * 0.70f, hl - 0.52f}, {-hw * 0.28f, H * 0.70f, hl - 0.52f},
                              {-hw * 0.28f, H * 0.80f, hl - 0.52f}, {-hw * 0.60f, H * 0.80f, hl - 0.52f}, {0, 0, -1}, white);
        m.exhaustPos[0] = {hw * 0.65f, gc + 0.18f, -hl + 0.1f};
        m.exhaustCount = 1;
    } else if (spec.vClass == VehicleClass::Truck) {
        // Indian Highway Cargo Truck ("Bharat Hauler" cab + high painted cargo body!)
        m.bodyPaint.addBox({0, bodyBase + 1.05f, hl * 0.56f}, {W * 0.96f, 1.85f, L * 0.32f}, white);
        // Tall decorated cargo box (saffron/yellow stripe)
        m.trimDark.addBox({0, bodyBase + 1.38f, -hl * 0.22f}, {W * 0.98f, 2.25f, L * 0.68f}, {0.72f, 0.34f, 0.14f, 1.0f});
        m.bodyPaint.addBox({0, bodyBase + 2.52f, -hl * 0.22f}, {W * 0.98f, 0.24f, L * 0.68f}, {0.96f, 0.76f, 0.12f, 1.0f});
        m.glass.addBox({0, bodyBase + 1.35f, hl * 0.56f + L * 0.16f + 0.02f}, {W * 0.86f, 0.78f, 0.06f}, {0.10f, 0.18f, 0.28f, 0.58f});
        m.chrome.addBox({0, bodyBase + 0.20f, hl + 0.06f}, {W * 0.96f, 0.36f, 0.18f}, chromeCol);
        for (float sx : {-1.0f, 1.0f}) {
            m.headlightMesh.addBox({sx * hw * 0.72f, bodyBase + 0.44f, hl + 0.04f}, {0.34f, 0.18f, 0.08f}, hlCol);
            m.brakeLightMesh.addBox({sx * hw * 0.72f, bodyBase + 0.38f, -hl - 0.02f}, {0.32f, 0.18f, 0.08f}, blCol);
        }
        m.cockpitEye = {-hw * 0.44f, bodyBase + 1.35f, hl * 0.55f};
        m.mirrorPos = {-hw * 0.44f, bodyBase + 1.56f, hl * 0.78f};
        m.mirrorGlass.addQuad({-hw * 0.62f, bodyBase + 1.50f, hl * 0.76f}, {-hw * 0.30f, bodyBase + 1.50f, hl * 0.76f},
                              {-hw * 0.30f, bodyBase + 1.62f, hl * 0.76f}, {-hw * 0.62f, bodyBase + 1.62f, hl * 0.76f}, {0, 0, -1}, white);
        m.exhaustPos[0] = {hw * 0.80f, gc + 0.22f, -hl + 0.1f};
        m.exhaustCount = 1;
    } else {
        // Detailed sculpted passenger car (Hatchback, Sedan, SUV, Luxury, Sports Coupe, Hypercar!)
        bool isLow = (spec.vClass == VehicleClass::Hypercar || spec.vClass == VehicleClass::SportsCoupe);
        bool isSUV = (spec.vClass == VehicleClass::SUV);
        float wheelTop = spec.wheelRadius * 2.0f + 0.13f;
        float bodyBot = spec.groundClearance;
        float beltY = std::max(isLow ? H * 0.66f : (isSUV ? H * 0.60f : H * 0.56f), wheelTop);
        float lowerH = beltY - bodyBot;
        float cabLen = isLow ? L * 0.44f : (isSUV ? L * 0.68f : L * 0.54f);
        float cabZ   = isLow ? -L * 0.05f : (isSUV ? -L * 0.08f : -L * 0.04f);
        float cabTop = std::max(H, beltY + (isLow ? 0.44f : 0.56f));
        float cabH   = cabTop - beltY;

        // Chassis underbody / side skirts / front splitter
        m.trimDark.addBox({0, bodyBot + 0.04f, 0}, {W * 0.96f, 0.12f, L * 1.00f}, darkTrim);
        // Sculpted main body lower hull (sits cleanly over wheel tops so tires never clip through hood!)
        m.bodyPaint.addBox({0, bodyBot + lowerH * 0.5f, 0}, {W * 0.96f, lowerH, L * 0.96f}, white);
        // Slightly lower front nose & rear deck skirts for athletic wedge silhouette
        m.bodyPaint.addBox({0, bodyBot + lowerH * 0.42f,  hl * 0.92f}, {W * 0.92f, lowerH * 0.72f, L * 0.14f}, white);
        m.bodyPaint.addBox({0, bodyBot + lowerH * 0.48f, -hl * 0.92f}, {W * 0.94f, lowerH * 0.80f, L * 0.14f}, white);
        m.trimDark.addBox({0, bodyBot + 0.12f, -hl * 1.00f}, {W * 0.74f, 0.18f, 0.10f}, darkTrim);
        // Subtle racing stripe down center hood & roof for low sports/hypercars
        if (isLow) {
            m.trimDark.addBox({0, beltY + 0.015f, hl * 0.52f}, {0.16f, 0.025f, L * 0.44f}, {0.12f, 0.13f, 0.16f, 1.0f});
            m.trimDark.addBox({0, cabTop + 0.015f, cabZ}, {0.16f, 0.025f, cabLen * 0.72f}, {0.12f, 0.13f, 0.16f, 1.0f});
        }

        // Recessed fender flares framing the wheels cleanly
        for (int i = 0; i < 4; ++i) {
            float sx = (i % 2 == 0) ? 1.0f : -1.0f;
            float wz = (i < 2) ? halfWb : -halfWb;
            m.bodyPaint.addBox({sx * (hw + 0.01f), bodyBot + lowerH * 0.55f, wz}, {0.06f, lowerH * 0.58f, spec.wheelRadius * 2.35f}, white);
        }

        // Front grille & chrome badge bar
        m.trimDark.addBox({0, bodyBot + lowerH * 0.36f, hl + 0.03f}, {W * 0.56f, lowerH * 0.34f, 0.08f}, darkTrim);
        m.chrome.addBox({0, bodyBot + lowerH * 0.40f, hl + 0.075f}, {W * 0.50f, 0.04f, 0.03f}, chromeCol);

        // Sleek cabin roof + dark A/C pillars + tinted glass panes (no milky box filling view!)
        m.bodyPaint.addBox({0, cabTop - 0.04f, cabZ}, {W * 0.78f, 0.09f, cabLen * 0.74f}, white);
        for (float sx : {-1.0f, 1.0f}) {
            m.trimDark.addBox({sx * W * 0.38f, beltY + cabH * 0.48f, cabZ + cabLen * 0.36f}, {0.06f, cabH * 0.94f, 0.08f}, darkTrim);
            m.trimDark.addBox({sx * W * 0.38f, beltY + cabH * 0.48f, cabZ - cabLen * 0.36f}, {0.08f, cabH * 0.94f, 0.14f}, darkTrim);
        }
        // Thin glass panes (windshield, rear window, side windows)
        float gh = cabH * 0.88f, gy = beltY + cabH * 0.46f;
        m.glass.addBox({0, gy, cabZ + cabLen * 0.38f}, {W * 0.74f, gh, 0.03f}, {0.06f, 0.12f, 0.20f, 0.36f});
        m.glass.addBox({0, gy, cabZ - cabLen * 0.38f}, {W * 0.74f, gh, 0.03f}, {0.06f, 0.12f, 0.20f, 0.42f});
        m.glass.addBox({ W * 0.385f, gy, cabZ}, {0.03f, gh, cabLen * 0.72f}, {0.06f, 0.12f, 0.20f, 0.38f});
        m.glass.addBox({-W * 0.385f, gy, cabZ}, {0.03f, gh, cabLen * 0.72f}, {0.06f, 0.12f, 0.20f, 0.38f});

        // Interior dashboard, instrument glow, seats, upright steering wheel (RHD -X!)
        m.trimDark.addBox({0, beltY + 0.02f, cabZ + cabLen * 0.27f}, {W * 0.72f, 0.24f, 0.38f}, interior);
        m.trimDark.addBox({-0.36f, beltY + 0.12f, cabZ - 0.10f}, {0.42f, 0.44f, 0.36f}, {0.18f, 0.16f, 0.16f, 1.0f});
        m.trimDark.addBox({ 0.36f, beltY + 0.12f, cabZ - 0.10f}, {0.42f, 0.44f, 0.36f}, {0.18f, 0.16f, 0.16f, 1.0f});
        float swX = spec.rightHandDrive ? -hw * 0.40f : hw * 0.40f;
        float swY = beltY + 0.18f, swZ = cabZ + cabLen * 0.18f;
        // Upright spoked steering wheel facing driver!
        m.interiorWheel.addBox({swX, swY + 0.14f, swZ}, {0.26f, 0.035f, 0.035f}, {0.12f, 0.12f, 0.14f, 1.0f});
        m.interiorWheel.addBox({swX, swY - 0.14f, swZ}, {0.26f, 0.035f, 0.035f}, {0.12f, 0.12f, 0.14f, 1.0f});
        m.interiorWheel.addBox({swX - 0.13f, swY, swZ}, {0.035f, 0.28f, 0.035f}, {0.12f, 0.12f, 0.14f, 1.0f});
        m.interiorWheel.addBox({swX + 0.13f, swY, swZ}, {0.035f, 0.28f, 0.035f}, {0.12f, 0.12f, 0.14f, 1.0f});
        m.interiorWheel.addBox({swX, swY, swZ}, {0.24f, 0.045f, 0.04f}, {0.28f, 0.30f, 0.34f, 1.0f});
        m.interiorWheel.addBox({swX, swY - 0.06f, swZ}, {0.05f, 0.12f, 0.04f}, {0.88f, 0.20f, 0.14f, 1.0f});
        m.cockpitEye = {swX, beltY + cabH * 0.56f, cabZ - 0.06f};

        // Side mirrors with live mirror quads
        for (float sx : {-1.0f, 1.0f}) {
            m.bodyPaint.addBox({sx * (hw + 0.12f), beltY + 0.08f, cabZ + cabLen * 0.26f}, {0.20f, 0.12f, 0.14f}, white);
            m.mirrorGlass.addQuad({sx * (hw + 0.04f), beltY + 0.03f, cabZ + cabLen * 0.26f - 0.075f},
                                  {sx * (hw + 0.20f), beltY + 0.03f, cabZ + cabLen * 0.26f - 0.075f},
                                  {sx * (hw + 0.20f), beltY + 0.13f, cabZ + cabLen * 0.26f - 0.075f},
                                  {sx * (hw + 0.04f), beltY + 0.13f, cabZ + cabLen * 0.26f - 0.075f}, {0, 0, -1}, white);
        }
        // Interior Rear-View Mirror at top center windshield!
        m.mirrorPos = {0.0f, cabTop - 0.14f, cabZ + cabLen * 0.32f};
        m.trimDark.addBox(m.mirrorPos + Vec3{0, 0, 0.02f}, {0.30f, 0.09f, 0.04f}, darkTrim);
        m.mirrorGlass.addQuad({-0.14f, m.mirrorPos.y - 0.038f, m.mirrorPos.z - 0.005f},
                              { 0.14f, m.mirrorPos.y - 0.038f, m.mirrorPos.z - 0.005f},
                              { 0.14f, m.mirrorPos.y + 0.038f, m.mirrorPos.z - 0.005f},
                              {-0.14f, m.mirrorPos.y + 0.038f, m.mirrorPos.z - 0.005f}, {0, 0, -1}, white);

        // Sport rear spoiler for Coupe / Hypercar / Track RS
        if (isLow) {
            float sy = beltY + 0.32f;
            m.trimDark.addBox({0, sy, -hl * 0.88f}, {W * 0.96f, 0.06f, 0.30f}, darkTrim);
            m.trimDark.addBox({ hw * 0.36f, sy - 0.16f, -hl * 0.88f}, {0.06f, 0.32f, 0.18f}, darkTrim);
            m.trimDark.addBox({-hw * 0.36f, sy - 0.16f, -hl * 0.88f}, {0.06f, 0.32f, 0.18f}, darkTrim);
        }

        // Functional lights cleanly mounted OUTSIDE bumper planes so they ALWAYS glow crisply!
        float fZ = hl * 1.07f;
        float rZ = -hl * 1.07f;
        for (float sx : {-1.0f, 1.0f}) {
            m.headlightMesh.addBox({sx * hw * 0.64f, bodyBot + lowerH * 0.66f, fZ}, {0.38f, 0.13f, 0.08f}, hlCol);
            m.brakeLightMesh.addBox({sx * hw * 0.62f, bodyBot + lowerH * 0.68f, rZ}, {0.44f, 0.13f, 0.08f}, blCol);
            m.revLightMesh.addBox({sx * hw * 0.30f, bodyBot + lowerH * 0.66f, rZ}, {0.16f, 0.08f, 0.08f}, white);
        }
        m.indLeftMesh.addBox({ hw * 0.85f, bodyBot + lowerH * 0.66f, fZ}, {0.14f, 0.10f, 0.08f}, amber);
        m.indLeftMesh.addBox({ hw * 0.85f, bodyBot + lowerH * 0.68f, rZ}, {0.16f, 0.10f, 0.08f}, amber);
        m.indRightMesh.addBox({-hw * 0.85f, bodyBot + lowerH * 0.66f, fZ}, {0.14f, 0.10f, 0.08f}, amber);
        m.indRightMesh.addBox({-hw * 0.85f, bodyBot + lowerH * 0.68f, rZ}, {0.16f, 0.10f, 0.08f}, amber);

        // Dual chrome exhaust tips
        m.chrome.addCylinder({-hw * 0.44f, bodyBot + 0.10f, rZ - 0.03f}, 0.055f, 0.16f, 8, chromeCol);
        m.chrome.addCylinder({ hw * 0.44f, bodyBot + 0.10f, rZ - 0.03f}, 0.055f, 0.16f, 8, chromeCol);
        m.exhaustPos[0] = {-hw * 0.44f, bodyBot + 0.10f, rZ - 0.10f};
        m.exhaustPos[1] = { hw * 0.44f, bodyBot + 0.10f, rZ - 0.10f};
        m.exhaustCount = 2;

        // Indian HSRP License Plate (front & rear clearly visible!)
        m.trimDark.addBox({0, bodyBot + 0.28f, fZ + 0.02f}, {0.54f, 0.13f, 0.03f}, {0.96f, 0.96f, 0.94f, 1.0f});
        m.trimDark.addBox({0, bodyBot + 0.34f, rZ - 0.02f}, {0.54f, 0.13f, 0.03f}, {0.96f, 0.96f, 0.94f, 1.0f});
    }

    m.headPosL = { hw * 0.65f, bodyBase + 0.50f,  hl};
    m.headPosR = {-hw * 0.65f, bodyBase + 0.50f,  hl};
    m.brakePos = { 0.0f,       bodyBase + 0.55f, -hl};

    m.bodyPaint.computeBounds();
    m.trimDark.computeBounds();
    m.glass.computeBounds();
    m.chrome.computeBounds();
    m.mirrorGlass.computeBounds();
    m.interiorWheel.computeBounds();
    m.headlightMesh.computeBounds();
    m.brakeLightMesh.computeBounds();
    m.revLightMesh.computeBounds();
    m.indLeftMesh.computeBounds();
    m.indRightMesh.computeBounds();

    rebuildWheelCpuMeshes(m, spec, wheelStyle);
    m.built = true;
    return m;
}

CpuMesh buildPedestrianMesh() {
    CpuMesh m;
    m.mat.albedoTex = TexId::White;
    m.mat.roughness = 0.85f;
    m.mat.castShadow = true;
    // Legs
    m.addBox({-0.11f, 0.42f, 0}, {0.14f, 0.84f, 0.16f}, {0.16f, 0.22f, 0.36f, 1.0f});
    m.addBox({ 0.11f, 0.42f, 0}, {0.14f, 0.84f, 0.16f}, {0.16f, 0.22f, 0.36f, 1.0f});
    // Kurta / shirt torso
    m.addBox({0, 1.12f, 0}, {0.42f, 0.62f, 0.22f}, {1.0f, 1.0f, 1.0f, 1.0f});
    // Arms
    m.addBox({-0.28f, 1.10f, 0}, {0.12f, 0.52f, 0.13f}, {1.0f, 1.0f, 1.0f, 1.0f});
    m.addBox({ 0.28f, 1.10f, 0}, {0.12f, 0.52f, 0.13f}, {1.0f, 1.0f, 1.0f, 1.0f});
    // Head
    m.addDome({0, 1.54f, 0}, 0.13f, 0.15f, 0.13f, 8, 6, {0.72f, 0.48f, 0.34f, 1.0f});
    m.computeBounds();
    return m;
}

} // namespace isd
