#include "vehicle_mesh.hpp"
#include "vehicle_catalog.hpp"
#include <cmath>

namespace isd {

void VehicleModel::destroy() {
    bodyPaint.destroy();
    trimDark.destroy();
    glass.destroy();
    interior.destroy();
    steeringWheel.destroy();
    headlights.destroy();
    brakeLights.destroy();
    mirrorsAndChrome.destroy();
    roofAccent.destroy();
    wheelTire.destroy();
    wheelRim.destroy();
    wheelCaliper.destroy();
    lodBody.destroy();
}

void buildWheelStyleMeshes(VehicleModel& out, const VehicleSpec& spec, int wheelStyleIndex) {
    const auto& wheels = getWheelCatalog();
    const WheelStyle& ws = wheels[clampf(float(wheelStyleIndex), 0.0f, float(wheels.size() - 1))];
    float r = spec.wheelRadius;
    float w = spec.wheelWidth;

    MeshBuilder tire, rim, caliper;
    // Outer rubber tire
    tire.addCylinderX({0, 0, 0}, r, w, 20, {0.09f, 0.09f, 0.10f}, false);
    // Sidewall rings (approximated with slightly smaller thick cylinders)
    tire.addCylinderX({-w * 0.42f, 0, 0}, r * 0.99f, w * 0.16f, 20, {0.08f, 0.08f, 0.09f}, true);
    tire.addCylinderX({w * 0.42f, 0, 0}, r * 0.99f, w * 0.16f, 20, {0.08f, 0.08f, 0.09f}, true);

    // Metallic rim barrel + center hub + customizable spokes
    Vec3 rimCol = Color3::hex(ws.rimHex).toVec3();
    float rr = r * 0.66f;
    rim.addCylinderX({w * 0.44f, 0, 0}, rr * 0.30f, w * 0.14f, 12, rimCol, true);
    rim.addCylinderX({-w * 0.44f, 0, 0}, rr * 0.30f, w * 0.14f, 12, rimCol, true);
    // Outer lip ring segments
    int ringSegs = 20;
    for (int i = 0; i < ringSegs; ++i) {
        float a0 = float(i) / ringSegs * TAU;
        float a1 = float(i + 1) / ringSegs * TAU;
        float am = 0.5f * (a0 + a1);
        float len = (2.0f * PI * rr) / ringSegs + 0.01f;
        for (int side = -1; side <= 1; side += 2) {
            MeshBuilder seg;
            seg.addBox({0, 0, 0}, {w * 0.12f, len, r * 0.09f}, rimCol);
            Mat4 m = Mat4::translation({side * w * 0.44f, std::cos(am) * rr * 0.96f, std::sin(am) * rr * 0.96f})
                   * Mat4::rotationX(am);
            seg.transform(m);
            rim.append(seg);
        }
    }
    // Spokes
    int spokes = std::max(4, ws.spokeCount);
    for (int i = 0; i < spokes; ++i) {
        float a = float(i) / spokes * TAU;
        for (int side = -1; side <= 1; side += 2) {
            MeshBuilder sp;
            sp.addBox({0, 0, 0}, {w * 0.08f, rr * 1.0f, r * 0.085f}, rimCol);
            Mat4 m = Mat4::translation({side * w * 0.43f, std::cos(a) * rr * 0.48f, std::sin(a) * rr * 0.48f})
                   * Mat4::rotationX(-a);
            sp.transform(m);
            rim.append(sp);
        }
    }

    // Brake disc + colored caliper
    Vec3 calCol = Color3::hex(ws.caliperHex).toVec3();
    caliper.addCylinderX({0, 0, 0}, r * 0.46f, w * 0.42f, 16, {0.52f, 0.54f, 0.56f}, true);
    caliper.addBox({w * 0.16f, r * 0.30f, -r * 0.22f}, {w * 0.36f, r * 0.24f, r * 0.18f}, calCol);

    out.wheelTire.upload(tire);
    out.wheelRim.upload(rim);
    out.wheelCaliper.upload(caliper);
}

void buildVehicleModel(VehicleModel& out, const VehicleSpec& spec, int wheelStyleIndex) {
    out.destroy();

    MeshBuilder paint, trim, glass, interior, steer, headL, brakeL, chrome, accent, lod;

    float W = spec.width;
    float hw = W * 0.5f;
    float L = spec.length;
    float hl = L * 0.5f;
    float gc = spec.groundClearance;
    float lowerH = spec.isThreeWheeler ? 0.55f : (spec.isSUV ? 0.72f : (spec.height - spec.cabinHeight - gc));
    lowerH = clampf(lowerH, 0.42f, 0.78f);
    float beltY = gc + lowerH;
    float roofY = gc + lowerH + spec.cabinHeight;

    // Wheel offsets (RHD Indian setup, +Z is forward)
    float halfWB = spec.wheelbase * 0.5f;
    float track = hw - spec.wheelWidth * 0.42f;
    if (spec.isThreeWheeler) {
        out.wheelCount = 3;
        out.wheelOffsets[0] = {0.0f, spec.wheelRadius, halfWB};
        out.wheelOffsets[1] = {0.0f, spec.wheelRadius, halfWB}; // unused
        out.wheelOffsets[2] = {-track, spec.wheelRadius, -halfWB};
        out.wheelOffsets[3] = {track, spec.wheelRadius, -halfWB};
    } else {
        out.wheelCount = 4;
        out.wheelOffsets[0] = {-track, spec.wheelRadius, halfWB};
        out.wheelOffsets[1] = {track, spec.wheelRadius, halfWB};
        out.wheelOffsets[2] = {-track, spec.wheelRadius, -halfWB};
        out.wheelOffsets[3] = {track, spec.wheelRadius, -halfWB};
    }

    if (spec.isThreeWheeler) {
        // Iconic Indian Yellow/Green Auto-Rickshaw!
        Vec3 green{0.08f, 0.48f, 0.24f};
        Vec3 yellow{0.96f, 0.76f, 0.09f};
        // Lower green steel body
        paint.addBox({0, gc + 0.25f, -0.1f}, {W * 0.94f, 0.46f, L * 0.80f}, green);
        // Front mudguard / nose cowl
        paint.addBox({0, gc + 0.44f, hl - 0.34f}, {0.58f, 0.72f, 0.62f}, green);
        paint.addBox({0, gc + 0.26f, hl - 0.06f}, {0.26f, 0.28f, 0.30f}, green); // front wheel fender
        // Yellow iconic curved canopy roof + rear beltline frame (open sides!)
        accent.addBox({0, roofY - 0.05f, -0.12f}, {W * 0.98f, 0.12f, L * 0.84f}, yellow);
        accent.addBox({0, beltY - 0.02f, -hl + 0.28f}, {W * 0.96f, 0.12f, 0.34f}, yellow);
        accent.addBox({0, beltY - 0.02f, hl - 0.66f}, {W * 0.92f, 0.10f, 0.16f}, yellow);
        // Thin yellow side waist trim rails
        for (int sx = -1; sx <= 1; sx += 2) {
            accent.addBox({sx * hw * 0.92f, beltY - 0.02f, -0.12f}, {0.07f, 0.09f, L * 0.76f}, yellow);
            trim.addBox({sx * hw * 0.88f, (beltY + roofY) * 0.5f, hl - 0.64f}, {0.055f, spec.cabinHeight, 0.055f}, {0.14f, 0.14f, 0.16f});
            trim.addBox({sx * hw * 0.88f, (beltY + roofY) * 0.5f, -hl + 0.22f}, {0.07f, spec.cabinHeight, 0.09f}, {0.14f, 0.14f, 0.16f});
        }
        // Back panel canvas
        accent.addBox({0, (beltY + roofY) * 0.5f, -hl + 0.18f}, {W * 0.92f, spec.cabinHeight * 0.94f, 0.07f}, yellow);
        // Flat windshield
        glass.addBox({0, beltY + spec.cabinHeight * 0.5f, hl - 0.64f}, {W * 0.72f, spec.cabinHeight * 0.66f, 0.04f}, {0.42f, 0.56f, 0.66f});
        // Interior seats & handlebar
        interior.addBox({0, gc + 0.34f, -0.55f}, {W * 0.78f, 0.22f, 0.52f}, {0.20f, 0.17f, 0.15f});
        interior.addBox({0, gc + 0.68f, -0.82f}, {W * 0.78f, 0.50f, 0.12f}, {0.20f, 0.17f, 0.15f});
        interior.addBox({0, gc + 0.42f, 0.22f}, {0.44f, 0.20f, 0.34f}, {0.14f, 0.13f, 0.13f});
        steer.addBox({0, 0, 0}, {0.54f, 0.045f, 0.045f}, {0.12f, 0.12f, 0.14f});
        out.steeringWheelPos = {0.0f, gc + 0.80f, hl - 0.82f};
        out.cockpitEyePos = {0.0f, roofY - 0.32f, 0.05f};
        out.hoodEyePos = {0.0f, beltY + 0.22f, hl - 0.55f};
        // Center headlight + twin tail lamps
        headL.addCylinderY({0, gc + 0.56f, hl - 0.02f}, 0.11f, 0.11f, 0.08f, 12, {1, 0.96f, 0.84f});
        out.headlightPosL = {-0.14f, gc + 0.56f, hl + 0.02f};
        out.headlightPosR = {0.14f, gc + 0.56f, hl + 0.02f};
        brakeL.addBox({-hw * 0.68f, gc + 0.36f, -hl + 0.02f}, {0.16f, 0.10f, 0.05f}, {1.0f, 0.12f, 0.10f});
        brakeL.addBox({hw * 0.68f, gc + 0.36f, -hl + 0.02f}, {0.16f, 0.10f, 0.05f}, {1.0f, 0.12f, 0.10f});
        // Black bumper & underbody
        trim.addBox({0, gc + 0.08f, -0.05f}, {W * 0.88f, 0.10f, L * 0.78f}, {0.12f, 0.12f, 0.13f});
        chrome.addBox({0, gc + 0.18f, hl + 0.04f}, {0.62f, 0.05f, 0.06f}, {0.82f, 0.84f, 0.86f});
        lod.addBox({0, gc + (roofY - gc) * 0.5f, 0}, {W, roofY - gc, L}, green);
    } else {
        // Sculpted modern 4-wheel car chassis!
        float zFront = hl;
        float zRear = -hl;
        float zHoodRear = zFront - spec.hoodLength;
        float zCabinRear = zHoodRear - spec.cabinLength;
        float roofFrontZ = zHoodRear - (spec.isSUV ? 0.24f : (spec.category == VehicleCategory::SUPERCAR ? 0.42f : 0.32f));
        float roofRearZ = zCabinRear + (spec.isSUV ? 0.14f : (spec.category == VehicleCategory::HATCHBACK ? 0.18f : 0.28f));
        float taper = spec.isSUV ? 0.88f : 0.82f;

        // Underbody skid plate
        trim.addBox({0, gc + 0.05f, 0}, {W * 0.88f, 0.10f, L * 0.90f}, {0.09f, 0.09f, 0.10f});

        // Sculpted lower main body prism (slightly sloped nose for sporty aerodynamics!)
        float noseDrop = (spec.category == VehicleCategory::SUPERCAR) ? 0.14f : (spec.category == VehicleCategory::SPORTS ? 0.09f : 0.04f);
        Vec3 lb[8] = {
            {-hw * 0.94f, gc + 0.08f, zFront - 0.08f}, { hw * 0.94f, gc + 0.08f, zFront - 0.08f},
            { hw * 0.94f, gc + 0.08f, zRear + 0.06f},  {-hw * 0.94f, gc + 0.08f, zRear + 0.06f},
            {-hw * 0.96f, beltY - noseDrop, zFront - 0.10f}, { hw * 0.96f, beltY - noseDrop, zFront - 0.10f},
            { hw * 0.98f, beltY + 0.04f, zRear + 0.04f},     {-hw * 0.98f, beltY + 0.04f, zRear + 0.04f}
        };
        paint.addPrism8(lb, {1, 1, 1});

        // Flared wheel arches (4 sculpted fenders + recessed liners so custom alloys shine!)
        for (int i = 0; i < 4; ++i) {
            Vec3 wo = out.wheelOffsets[i];
            float side = (wo.x < 0) ? -1.0f : 1.0f;
            out.wheelOffsets[i].x += side * 0.045f;
            paint.addBox({wo.x + side * spec.wheelWidth * 0.16f, wo.y + spec.wheelRadius * 0.92f, wo.z},
                         {spec.wheelWidth * 0.72f, 0.11f, spec.wheelRadius * 2.18f}, {1, 1, 1});
            // Recessed inner wheel well liner
            trim.addBox({wo.x - side * 0.18f, wo.y + 0.05f, wo.z},
                        {spec.wheelWidth * 0.85f, spec.wheelRadius * 1.55f, spec.wheelRadius * 2.02f},
                        {0.05f, 0.05f, 0.06f});
        }

        // Front & rear sculpted bumpers + splitter + diffuser
        trim.addBox({0, gc + 0.17f, zFront - 0.02f}, {W * 0.93f, 0.20f, 0.18f}, {0.10f, 0.10f, 0.12f});
        trim.addBox({0, gc + 0.34f, zFront - 0.04f}, {W * 0.56f, 0.22f, 0.08f}, {0.07f, 0.07f, 0.09f}); // front grille
        chrome.addBox({0, gc + 0.36f, zFront + 0.01f}, {W * 0.44f, 0.03f, 0.04f}, {0.86f, 0.88f, 0.92f}); // grille accent bar
        chrome.addBox({0, gc + 0.36f, zFront + 0.02f}, {0.14f, 0.08f, 0.04f}, {0.92f, 0.93f, 0.96f}); // badge
        trim.addBox({0, gc + 0.19f, zRear + 0.02f}, {W * 0.92f, 0.24f, 0.16f}, {0.10f, 0.10f, 0.12f}); // diffuser
        // Twin chrome exhaust tips
        for (int sx = -1; sx <= 1; sx += 2) {
            chrome.addBox({sx * hw * 0.55f, gc + 0.17f, zRear - 0.02f}, {0.12f, 0.07f, 0.14f}, {0.82f, 0.84f, 0.88f});
        }
        // License plates (classic Indian white private plate!)
        chrome.addBox({0, gc + 0.26f, zFront + 0.02f}, {0.48f, 0.11f, 0.02f}, {0.94f, 0.94f, 0.90f});
        chrome.addBox({0, beltY - 0.14f, zRear - 0.01f}, {0.48f, 0.11f, 0.02f}, {0.94f, 0.94f, 0.90f});

        // Greenhouse / Cabin roof prism (full sleek coupe/sedan/SUV span!)
        Vec3 cabBot = {0, beltY, (zHoodRear + zCabinRear) * 0.5f};
        Vec3 roofP[8] = {
            {-hw * taper, roofY - 0.06f, roofFrontZ}, { hw * taper, roofY - 0.06f, roofFrontZ},
            { hw * taper, roofY - 0.06f, roofRearZ},  {-hw * taper, roofY - 0.06f, roofRearZ},
            {-hw * taper * 0.96f, roofY, roofFrontZ - 0.03f}, { hw * taper * 0.96f, roofY, roofFrontZ - 0.03f},
            { hw * taper * 0.96f, roofY, roofRearZ + 0.03f},  {-hw * taper * 0.96f, roofY, roofRearZ + 0.03f}
        };
        paint.addPrism8(roofP, {1, 1, 1});

        // A, B, C Pillars connecting beltline to roof
        auto addPillar = [&](Vec3 b, Vec3 t, float thick) {
            Vec3 d = t - b;
            Vec3 mid = (b + t) * 0.5f;
            float pitch = std::atan2(d.z, d.y);
            MeshBuilder pb;
            pb.addBox({0, 0, 0}, {thick, d.length(), thick * 1.1f}, {0.09f, 0.10f, 0.12f});
            pb.transform(Mat4::translation(mid) * Mat4::rotationX(pitch));
            trim.append(pb);
        };
        for (int sx = -1; sx <= 1; sx += 2) {
            float bx = sx * hw * 0.90f;
            float tx = sx * hw * taper * 0.96f;
            addPillar({bx, beltY, zHoodRear}, {tx, roofY - 0.03f, roofFrontZ}, 0.075f);
            addPillar({bx, beltY, (zHoodRear + zCabinRear) * 0.5f}, {tx, roofY - 0.03f, (roofFrontZ + roofRearZ) * 0.5f}, 0.07f);
            addPillar({bx, beltY, zCabinRear}, {tx, roofY - 0.03f, roofRearZ}, 0.10f);
            // Wing mirror stalks + painted mirror caps
            trim.addBox({sx * (hw + 0.08f), beltY + 0.08f, zHoodRear - 0.14f}, {0.16f, 0.05f, 0.08f}, {0.10f, 0.10f, 0.12f});
            chrome.addBox({sx * (hw + 0.17f), beltY + 0.12f, zHoodRear - 0.16f}, {0.16f, 0.11f, 0.12f}, {0.80f, 0.84f, 0.88f});
            // Door handles
            chrome.addBox({sx * (hw * 0.99f), beltY - 0.14f, zHoodRear - 0.58f}, {0.04f, 0.04f, 0.18f}, {0.84f, 0.86f, 0.88f});
        }

        // Glass cabin wrap (windshield, side windows, rear window)
        Vec3 gp[8] = {
            {-hw * 0.88f, beltY + 0.02f, zHoodRear - 0.03f}, { hw * 0.88f, beltY + 0.02f, zHoodRear - 0.03f},
            { hw * 0.88f, beltY + 0.02f, zCabinRear + 0.03f}, {-hw * 0.88f, beltY + 0.02f, zCabinRear + 0.03f},
            {-hw * taper * 0.94f, roofY - 0.06f, roofFrontZ - 0.01f}, { hw * taper * 0.94f, roofY - 0.06f, roofFrontZ - 0.01f},
            { hw * taper * 0.94f, roofY - 0.06f, roofRearZ + 0.01f},  {-hw * taper * 0.94f, roofY - 0.06f, roofRearZ + 0.01f}
        };
        glass.addPrism8(gp, {0.18f, 0.28f, 0.36f});

        // Detailed Interior (visible in cockpit & through tinted glass!)
        // Dashboard + glowing digital instrument screen
        interior.addBox({0, beltY - 0.02f, zHoodRear - 0.24f}, {W * 0.80f, 0.22f, 0.36f}, {0.14f, 0.15f, 0.17f});
        interior.addBox({hw * 0.38f, beltY + 0.10f, zHoodRear - 0.28f}, {0.42f, 0.11f, 0.18f}, {0.10f, 0.12f, 0.15f});
        // Center infotainment cyan screen
        headL.addBox({0.0f, beltY + 0.09f, zHoodRear - 0.36f}, {0.22f, 0.11f, 0.02f}, {0.15f, 0.72f, 0.95f});
        // Center console
        interior.addBox({0, gc + 0.34f, (zHoodRear + zCabinRear) * 0.5f}, {0.26f, 0.34f, spec.cabinLength * 0.65f}, {0.12f, 0.13f, 0.15f});
        // Front bucket seats (RHD driver + passenger)
        for (int sx = -1; sx <= 1; sx += 2) {
            interior.addBox({sx * hw * 0.42f, gc + 0.32f, cabBot.z - 0.08f}, {0.48f, 0.16f, 0.48f}, {0.20f, 0.18f, 0.17f});
            interior.addBox({sx * hw * 0.42f, beltY + 0.05f, cabBot.z - 0.30f}, {0.46f, 0.52f, 0.12f}, {0.20f, 0.18f, 0.17f});
            interior.addBox({sx * hw * 0.42f, beltY + 0.34f, cabBot.z - 0.33f}, {0.22f, 0.16f, 0.10f}, {0.24f, 0.21f, 0.20f});
        }
        // Smooth steering wheel mesh (centered at origin, rotates around Z when steering!)
        float swR = 0.165f;
        int swSegs = 24;
        for (int i = 0; i < swSegs; ++i) {
            float a = float(i) / swSegs * TAU;
            MeshBuilder s;
            s.addBox({0, 0, 0}, {0.026f, 0.054f, 0.028f}, {0.14f, 0.15f, 0.17f});
            s.transform(Mat4::translation({std::cos(a) * swR, std::sin(a) * swR, 0}) * Mat4::rotationZ(a));
            steer.append(s);
        }
        steer.addBox({0, 0, 0}, {swR * 1.9f, 0.032f, 0.024f}, {0.32f, 0.34f, 0.38f});
        steer.addBox({0, -swR * 0.45f, 0}, {0.042f, swR * 0.9f, 0.024f}, {0.32f, 0.34f, 0.38f});
        steer.addCylinderY({0, 0, 0.015f}, 0.048f, 0.048f, 0.036f, 12, {0.18f, 0.19f, 0.22f});
        // Red center stripe at top of steering wheel
        steer.addBox({0, swR, 0.004f}, {0.026f, 0.032f, 0.034f}, {0.95f, 0.22f, 0.16f});

        // RHD Indian driver seat steering wheel & clear unobstructed cockpit view!
        out.steeringWheelPos = {hw * 0.42f, beltY + 0.08f, zHoodRear - 0.48f};
        out.cockpitEyePos = {hw * 0.42f, beltY + spec.cabinHeight * 0.44f, zHoodRear - 0.72f};
        out.hoodEyePos = {0.0f, beltY + 0.24f, zHoodRear + 0.32f};

        // Headlights + LED DRLs
        float hlY = beltY - noseDrop - 0.12f;
        for (int sx = -1; sx <= 1; sx += 2) {
            headL.addBox({sx * hw * 0.68f, hlY, zFront - 0.05f}, {0.36f, 0.11f, 0.08f}, {1.0f, 0.98f, 0.90f});
            headL.addBox({sx * hw * 0.68f, hlY + 0.07f, zFront - 0.04f}, {0.42f, 0.025f, 0.06f}, {0.85f, 0.96f, 1.0f});
        }
        out.headlightPosL = {-hw * 0.68f, hlY, zFront + 0.05f};
        out.headlightPosR = {hw * 0.68f, hlY, zFront + 0.05f};

        // Brake / Taillights (sleek LED bar on sports/super/luxury)
        float tlY = beltY - 0.08f;
        if (spec.category == VehicleCategory::SPORTS || spec.category == VehicleCategory::SUPERCAR || spec.category == VehicleCategory::LUXURY_SEDAN) {
            brakeL.addBox({0, tlY, zRear + 0.01f}, {W * 0.86f, 0.08f, 0.06f}, {1.0f, 0.08f, 0.08f});
        } else {
            for (int sx = -1; sx <= 1; sx += 2) {
                brakeL.addBox({sx * hw * 0.72f, tlY, zRear + 0.01f}, {0.38f, 0.13f, 0.06f}, {1.0f, 0.10f, 0.08f});
            }
        }

        // Sports / Supercar Rear Wing Spoiler
        if (spec.hasSpoiler) {
            paint.addBox({0, beltY + 0.34f, zRear + 0.24f}, {W * 0.98f, 0.05f, 0.28f}, {1, 1, 1});
            for (int sx = -1; sx <= 1; sx += 2) {
                trim.addBox({sx * hw * 0.56f, beltY + 0.18f, zRear + 0.26f}, {0.06f, 0.30f, 0.20f}, {0.08f, 0.08f, 0.09f});
                paint.addBox({sx * hw * 0.98f, beltY + 0.34f, zRear + 0.24f}, {0.03f, 0.14f, 0.30f}, {1, 1, 1});
            }
        }

        // SUV Roof Rails & Spare wheel on tailgate
        if (spec.isSUV) {
            for (int sx = -1; sx <= 1; sx += 2) {
                accent.addBox({sx * hw * 0.68f, roofY + 0.06f, (roofFrontZ + roofRearZ) * 0.5f},
                              {0.06f, 0.08f, (roofFrontZ - roofRearZ) * 0.85f}, {0.22f, 0.23f, 0.25f});
            }
            trim.addCylinderY({0, beltY - 0.12f, zRear - 0.08f}, 0.34f, 0.34f, 0.16f, 16, {0.10f, 0.10f, 0.12f}, true);
        }

        // LOD1 simplified body for far AI traffic
        lod.addBox({0, gc + lowerH * 0.5f, 0}, {W, lowerH, L}, {1, 1, 1});
        lod.addBox({0, beltY + spec.cabinHeight * 0.5f, (roofFrontZ + roofRearZ) * 0.5f},
                   {W * taper, spec.cabinHeight, spec.cabinLength * 0.85f}, {1, 1, 1});
    }

    out.bodyPaint.upload(paint);
    out.trimDark.upload(trim);
    out.glass.upload(glass);
    out.interior.upload(interior);
    out.steeringWheel.upload(steer);
    out.headlights.upload(headL);
    out.brakeLights.upload(brakeL);
    out.mirrorsAndChrome.upload(chrome);
    out.roofAccent.upload(accent);
    out.lodBody.upload(lod);

    buildWheelStyleMeshes(out, spec, wheelStyleIndex);
}

} // namespace isd
