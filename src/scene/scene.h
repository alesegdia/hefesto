#pragma once
// ===========================================================================
// scene.h  –  scene-graph types: Transform, MeshHandle, Material, SceneObject
// ===========================================================================
#include "math_utils.h"
#include <string>
#include <vector>
#include <algorithm>

// ---------------------------------------------------------------------------
// Mesh reference into the shared GPU vertex/index buffers
// ---------------------------------------------------------------------------
struct MeshHandle {
    uint32_t indexOffset = 0;   // first index in the shared index buffer
    uint32_t indexCount  = 0;   // number of indices
    float    boundRadius = 1.f; // unscaled bounding-sphere radius for picking
};

enum class MeshType : int { Cube = 0, Plane = 1, Sphere = 2 };

// ---------------------------------------------------------------------------
// Transform – TRS (ZYX Euler order, degrees)
// ---------------------------------------------------------------------------
struct Transform {
    Vec3 position = {0.f, 0.f, 0.f};
    Vec3 eulerDeg = {0.f, 0.f, 0.f};  // degrees, applied Z then Y then X
    Vec3 scale    = {1.f, 1.f, 1.f};

    Mat4 ToMatrix() const {
        // Scale
        Mat4 S = identity();
        S.m[0] = scale.x; S.m[5] = scale.y; S.m[10] = scale.z;
        // Rotation  ZYX
        Mat4 Rx = rotateX(eulerDeg.x * DEG2RAD);
        Mat4 Ry = rotateY(eulerDeg.y * DEG2RAD);
        Mat4 Rz = rotateZ(eulerDeg.z * DEG2RAD);
        Mat4 R = multiply(Rz, multiply(Ry, Rx));
        // Translation
        Mat4 T = identity();
        T.m[12] = position.x; T.m[13] = position.y; T.m[14] = position.z;
        return multiply(T, multiply(R, S));
    }

    // Maximum component of scale (for bounding-sphere estimation)
    float MaxScale() const {
        return std::max({scale.x, scale.y, scale.z});
    }
};

// ---------------------------------------------------------------------------
// Material – simple PBR-ish properties
// ---------------------------------------------------------------------------
struct Material {
    Vec3  color     = {1.f, 1.f, 1.f};
    float metallic  = 0.f;
    float roughness = 0.5f;
    float emissive  = 0.f;
};

// ---------------------------------------------------------------------------
// SceneObject
// ---------------------------------------------------------------------------
struct SceneObject {
    std::string name;
    Transform   transform;
    MeshHandle  mesh;
    MeshType    meshType  = MeshType::Cube;
    Material    material;
    bool        visible    = true;
    bool        selectable = true;  // e.g. set false for the ground plane
};

// ---------------------------------------------------------------------------
// Scene – flat list of objects + selection state
// ---------------------------------------------------------------------------
struct Scene {
    std::vector<SceneObject> objects;
    int selected = -1;  // index into objects, -1 = none

    // Convenience helper to add an object and return a reference to it
    SceneObject& AddObject(const std::string& name,
                           MeshType type,
                           const MeshHandle& mesh,
                           const Transform& transform = {},
                           const Material& material   = {}) {
        SceneObject obj;
        obj.name      = name;
        obj.meshType  = type;
        obj.mesh      = mesh;
        obj.transform = transform;
        obj.material  = material;
        objects.push_back(std::move(obj));
        return objects.back();
    }

    // Pick the closest object whose bounding sphere the ray hits.
    // Returns the index of the hit object, or -1 on miss.
    int PickObject(Vec3 rayOrig, Vec3 rayDir) const {
        int   best  = -1;
        float bestT = 1e30f;
        for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
            const auto& o = objects[i];
            if (!o.visible || !o.selectable) continue;
            float r = o.mesh.boundRadius * o.transform.MaxScale();
            float t = raySphereIntersect(rayOrig, rayDir, o.transform.position, r);
            if (t > 0.f && t < bestT) { bestT = t; best = i; }
        }
        return best;
    }
};
