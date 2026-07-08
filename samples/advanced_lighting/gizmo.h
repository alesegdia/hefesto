#pragma once
// ===========================================================================
// gizmo.h  –  3-D transform gizmo (Translate / Rotate / Scale)
//
// The gizmo has two concerns:
//   1. Input / hit-testing  – Gizmo::update()  (ray-cast, drag logic)
//   2. Geometry generation  – Gizmo::BuildGeometry()  (fills CPU vertex
//      arrays that are uploaded to RHI buffers and drawn each frame)
//
// CPU -> GPU flow each frame:
//   BuildGeometry(obj, cam, view, proj, w, h, lines, tris)
//     -> UploadData to m_gizmoLineBuffer / m_gizmoTriBuffer
//     -> BindPipeline(m_gizmoLinePipeline)  -> Draw(lineCount)
//     -> BindPipeline(m_gizmoTriPipeline)   -> Draw(triCount)
//
// Usage each frame:
//   1. gizmo.update(mouseX, mouseY, lmbDown, lmbJustPressed,
//                   imguiWantsMouse, obj, camPos, view, proj, w, h);
//   2. gizmo.BuildGeometry(obj, camPos, view, proj, w, h, lines, tris);
//   3. Upload lines/tris, bind pipelines, draw.
// ===========================================================================
#include "math_utils.h"
#include "scene.h"
#include "types.h"      // GizmoVertex, GizmoPushConstants
#include <cmath>
#include <algorithm>
#include <vector>

// ---------------------------------------------------------------------------
// Enums
// ---------------------------------------------------------------------------
enum class GizmoMode { Translate, Rotate, Scale };

enum class GizmoAxis {
    None,
    X, Y, Z,           // axis handles
    XZ, XY, YZ,        // translate/scale plane handles
    RotX, RotY, RotZ,  // rotation rings (X=red ring in YZ plane, etc.)
    ScaleAll           // uniform scale (center cube)
};

// ---------------------------------------------------------------------------
// Internal 2-D hit-test helpers (screen-space, no ImGui dependency)
// ---------------------------------------------------------------------------
namespace gizmo_detail {

inline float dist2D(Vec2 a, Vec2 b) {
    float dx = a.x - b.x, dy = a.y - b.y;
    return std::sqrt(dx*dx + dy*dy);
}

inline float distToSegment2D(Vec2 p, Vec2 a, Vec2 b) {
    float dx = b.x-a.x, dy = b.y-a.y;
    float len2 = dx*dx + dy*dy;
    if (len2 < 1e-6f) return dist2D(p, a);
    float t = std::max(0.f, std::min(1.f, ((p.x-a.x)*dx + (p.y-a.y)*dy) / len2));
    Vec2 closest = { a.x + t*dx, a.y + t*dy };
    return dist2D(p, closest);
}

// Is point P inside the convex quadrilateral A→B→C→D (screen space)?
inline bool pointInQuad2D(Vec2 p, Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    // Cross-product sign test for each edge (works for both CW and CCW windings)
    auto cross2 = [](Vec2 o, Vec2 v, Vec2 pt) {
        return (v.x-o.x)*(pt.y-o.y) - (v.y-o.y)*(pt.x-o.x);
    };
    float s0 = cross2(a,b,p), s1 = cross2(b,c,p),
          s2 = cross2(c,d,p), s3 = cross2(d,a,p);
    return (s0>=0&&s1>=0&&s2>=0&&s3>=0) || (s0<=0&&s1<=0&&s2<=0&&s3<=0);
}

// Distance from P to the nearest point on a projected circle (ring hit test)
inline float distToRing2D(Vec2 p, Vec2 center, float screenRadius) {
    float r = dist2D(p, center);
    return std::abs(r - screenRadius);
}

} // namespace gizmo_detail

// ---------------------------------------------------------------------------
// Gizmo
// ---------------------------------------------------------------------------
class Gizmo {
public:
    GizmoMode mode      = GizmoMode::Translate;
    GizmoAxis hovered   = GizmoAxis::None;
    GizmoAxis active    = GizmoAxis::None;
    bool      isDragging = false;

    // -----------------------------------------------------------------------
    // update() – call once per frame before BuildGeometry()
    // -----------------------------------------------------------------------
    void update(double mouseX, double mouseY,
                bool lmbDown, bool lmbJustPressed,
                bool imguiWantsMouse,
                SceneObject& obj,
                Vec3 cameraPos, const Mat4& view, const Mat4& proj,
                float screenW, float screenH) {

        if (imguiWantsMouse && !isDragging) {
            hovered = GizmoAxis::None;
            return;
        }

        Vec3 rayOrig = cameraPos;
        Vec3 rayDir  = screenToWorldRay(
            static_cast<float>(mouseX), static_cast<float>(mouseY),
            screenW, screenH, view, proj);

        if (isDragging) {
            if (lmbDown) {
                ApplyDrag(mouseX, mouseY, rayOrig, rayDir, obj, view, proj, screenW, screenH);
            } else {
                // Button released – end drag
                isDragging = false;
                active     = GizmoAxis::None;
            }
        } else {
            // Update hover
            hovered = HitTest(static_cast<float>(mouseX), static_cast<float>(mouseY),
                              obj, cameraPos, view, proj, screenW, screenH);

            if (lmbJustPressed && hovered != GizmoAxis::None) {
                // Start drag
                isDragging        = true;
                active            = hovered;
                m_dragStartMouseY = static_cast<float>(mouseY);
                BeginDrag(rayOrig, rayDir, obj, cameraPos);
            }
        }
    }

    // -----------------------------------------------------------------------
    // BuildGeometry() – fills CPU-side vertex arrays each frame.
    //
    // lines → upload to m_gizmoLineBuffer, draw with LineList topology
    // tris  → upload to m_gizmoTriBuffer,  draw with TriangleList topology
    //
    // The caller clears both vectors before calling, then uploads them
    // to CpuToGpu RHI buffers and issues two Draw() calls inside the
    // lighting render pass (after the scene and grid).
    // -----------------------------------------------------------------------
    void BuildGeometry(const SceneObject& obj,
                       Vec3 cameraPos,
                       const Mat4& view, const Mat4& proj,
                       float screenW, float screenH,
                       std::vector<GizmoVertex>& lines,
                       std::vector<GizmoVertex>& tris) const {

        Vec3  origin = obj.transform.position;
        float sz     = GizmoScale(origin, cameraPos);

        // Discard if behind the camera (worldToScreen returns very negative x)
        Vec2 oVec = worldToScreen(origin, view, proj, screenW, screenH);
        if (oVec.x < -screenW) return;

        if (mode == GizmoMode::Translate || mode == GizmoMode::Scale) {
            BuildTranslateScaleGeometry(obj, cameraPos, sz, lines, tris);
        } else if (mode == GizmoMode::Rotate) {
            BuildRotateGeometry(obj, cameraPos, sz, lines);
        }
    }

private:
    // -----------------------------------------------------------------------
    // Drag state
    // -----------------------------------------------------------------------
    Vec3  m_dragStartPos;
    Vec3  m_dragStartScale;
    Vec3  m_dragStartRot;
    Vec3  m_dragAnchor;          // world-space hit point at drag start
    float m_dragAnchorT     = 0; // parametric t along axis at drag start
    float m_dragStartAngle  = 0.f;
    float m_dragStartMouseY = 0.f; // screen-Y at drag start (for ScaleAll)

    // -----------------------------------------------------------------------
    // Constants / colour palette (normalised 0-1 RGBA)
    // -----------------------------------------------------------------------

    // Gizmo world-space size – constant apparent screen size
    static float GizmoScale(Vec3 objPos, Vec3 cameraPos) {
        return (objPos - cameraPos).length() * 0.13f;
    }

    // Returns the axis colour, highlighted when hovered or active
    static Vec4 AxisColor(GizmoAxis a, GizmoAxis hov, GizmoAxis act,
                          Vec4 normal,
                          Vec4 hot = {1.f, 0.863f, 0.196f, 1.f}) {
        return (hov == a || act == a) ? hot : normal;
    }

    static constexpr Vec4 kXNorm = {0.863f, 0.196f, 0.196f, 0.902f};
    static constexpr Vec4 kYNorm = {0.196f, 0.863f, 0.196f, 0.902f};
    static constexpr Vec4 kZNorm = {0.196f, 0.196f, 0.863f, 0.902f};
    static constexpr Vec4 kHot   = {1.f,    0.863f, 0.196f, 1.f   };

    // Screen-space projection helper (used by HitTest)
    Vec2 ss(const Vec3& p, const Mat4& view, const Mat4& proj,
            float sw, float sh) const {
        return worldToScreen(p, view, proj, sw, sh);
    }

    // -----------------------------------------------------------------------
    // Hit testing (screen-space 2-D)
    // -----------------------------------------------------------------------
    GizmoAxis HitTest(float mx, float my,
                      const SceneObject& obj, Vec3 cameraPos,
                      const Mat4& view, const Mat4& proj,
                      float screenW, float screenH) const {

        using namespace gizmo_detail;
        Vec3  origin = obj.transform.position;
        float sz     = GizmoScale(origin, cameraPos);
        Vec2  mp     = { mx, my };

        auto project = [&](Vec3 p) { return ss(p, view, proj, screenW, screenH); };

        if (mode == GizmoMode::Translate || mode == GizmoMode::Scale) {
            float axLen = sz;
            float ph    = sz * 0.35f;
            float hs    = sz * 0.25f;

            Vec2 oSS  = project(origin);
            Vec2 xEnd = project(origin + Vec3{axLen, 0,     0    });
            Vec2 yEnd = project(origin + Vec3{0,     axLen, 0    });
            Vec2 zEnd = project(origin + Vec3{0,     0,     axLen});

            // Plane handles (checked before axes for priority)
            if (mode == GizmoMode::Translate) {
                Vec2 xzA = project(origin + Vec3{ph,    0, ph   });
                Vec2 xzB = project(origin + Vec3{ph+hs, 0, ph   });
                Vec2 xzC = project(origin + Vec3{ph+hs, 0, ph+hs});
                Vec2 xzD = project(origin + Vec3{ph,    0, ph+hs});
                if (pointInQuad2D(mp, xzA, xzB, xzC, xzD)) return GizmoAxis::XZ;

                Vec2 xyA = project(origin + Vec3{ph,    ph,    0});
                Vec2 xyB = project(origin + Vec3{ph+hs, ph,    0});
                Vec2 xyC = project(origin + Vec3{ph+hs, ph+hs, 0});
                Vec2 xyD = project(origin + Vec3{ph,    ph+hs, 0});
                if (pointInQuad2D(mp, xyA, xyB, xyC, xyD)) return GizmoAxis::XY;

                Vec2 yzA = project(origin + Vec3{0, ph,    ph   });
                Vec2 yzB = project(origin + Vec3{0, ph+hs, ph   });
                Vec2 yzC = project(origin + Vec3{0, ph+hs, ph+hs});
                Vec2 yzD = project(origin + Vec3{0, ph,    ph+hs});
                if (pointInQuad2D(mp, yzA, yzB, yzC, yzD)) return GizmoAxis::YZ;
            }

            // Uniform scale center cube
            if (mode == GizmoMode::Scale) {
                float cr = sz * 0.12f;
                if (dist2D(mp, oSS) < cr * 2.5f) return GizmoAxis::ScaleAll;
            }

            // Axis lines
            const float thresh = 9.f;
            if (distToSegment2D(mp, oSS, xEnd) < thresh) return GizmoAxis::X;
            if (distToSegment2D(mp, oSS, yEnd) < thresh) return GizmoAxis::Y;
            if (distToSegment2D(mp, oSS, zEnd) < thresh) return GizmoAxis::Z;
        }

        if (mode == GizmoMode::Rotate) {
            float ringR  = sz * 1.1f;
            float thresh = 10.f;
            Vec2  oSS    = project(origin);

            Vec3  yRingPt    = origin + Vec3{ringR, 0, 0};
            float screenRing = gizmo_detail::dist2D(oSS, project(yRingPt));
            float distFromCenter = dist2D(mp, oSS);

            float outer = screenRing + thresh;
            float inner = std::max(0.f, screenRing - thresh);
            if (distFromCenter > inner && distFromCenter < outer) {
                Vec3  xPt  = origin + Vec3{0, 0, ringR};
                Vec3  zPt  = origin + Vec3{0, ringR, 0};
                float xRSS = gizmo_detail::dist2D(oSS, project(xPt));
                float zRSS = gizmo_detail::dist2D(oSS, project(zPt));
                float yRSS = screenRing;

                if (xRSS >= yRSS && xRSS >= zRSS) return GizmoAxis::RotX;
                if (yRSS >= xRSS && yRSS >= zRSS) return GizmoAxis::RotY;
                return GizmoAxis::RotZ;
            }
        }

        return GizmoAxis::None;
    }

    // -----------------------------------------------------------------------
    // Begin drag – record all starting state
    // -----------------------------------------------------------------------
    void BeginDrag(Vec3 rayOrig, Vec3 rayDir, const SceneObject& obj, Vec3 cameraPos) {
        m_dragStartPos   = obj.transform.position;
        m_dragStartScale = obj.transform.scale;
        m_dragStartRot   = obj.transform.eulerDeg;

        Vec3 origin = obj.transform.position;
        (void)GizmoScale(origin, cameraPos); // sz not needed in BeginDrag

        switch (active) {
        // --- Translate/Scale axis ---
        case GizmoAxis::X:
        case GizmoAxis::Y:
        case GizmoAxis::Z: {
            Vec3 axDir = axisDir(active);
            closestPointOnLine(rayOrig, rayDir, m_dragStartPos, axDir, m_dragAnchorT);
            m_dragAnchor = m_dragStartPos + axDir * m_dragAnchorT;
            break;
        }
        // --- Translate plane ---
        case GizmoAxis::XZ: {
            float t = rayPlaneIntersect(rayOrig, rayDir, m_dragStartPos, {0,1,0});
            m_dragAnchor = (t > 0.f) ? rayOrig + rayDir * t : m_dragStartPos;
            break;
        }
        case GizmoAxis::XY: {
            float t = rayPlaneIntersect(rayOrig, rayDir, m_dragStartPos, {0,0,1});
            m_dragAnchor = (t > 0.f) ? rayOrig + rayDir * t : m_dragStartPos;
            break;
        }
        case GizmoAxis::YZ: {
            float t = rayPlaneIntersect(rayOrig, rayDir, m_dragStartPos, {1,0,0});
            m_dragAnchor = (t > 0.f) ? rayOrig + rayDir * t : m_dragStartPos;
            break;
        }
        // --- Rotate rings ---
        case GizmoAxis::RotX: {
            float t = rayPlaneIntersect(rayOrig, rayDir, m_dragStartPos, {1,0,0});
            if (t > 0.f) {
                Vec3 hit = rayOrig + rayDir * t;
                Vec3 d = hit - m_dragStartPos;
                m_dragStartAngle = std::atan2(d.z, d.y);
            }
            break;
        }
        case GizmoAxis::RotY: {
            float t = rayPlaneIntersect(rayOrig, rayDir, m_dragStartPos, {0,1,0});
            if (t > 0.f) {
                Vec3 hit = rayOrig + rayDir * t;
                Vec3 d = hit - m_dragStartPos;
                m_dragStartAngle = std::atan2(d.z, d.x);
            }
            break;
        }
        case GizmoAxis::RotZ: {
            float t = rayPlaneIntersect(rayOrig, rayDir, m_dragStartPos, {0,0,1});
            if (t > 0.f) {
                Vec3 hit = rayOrig + rayDir * t;
                Vec3 d = hit - m_dragStartPos;
                m_dragStartAngle = std::atan2(d.y, d.x);
            }
            break;
        }
        case GizmoAxis::ScaleAll:
            // uniform scale – drag delta computed from screen-Y in ApplyDrag
            break;
        default: break;
        }
    }

    // -----------------------------------------------------------------------
    // Apply drag each frame
    // -----------------------------------------------------------------------
    void ApplyDrag(double mx, double my,
                   Vec3 rayOrig, Vec3 rayDir,
                   SceneObject& obj,
                   const Mat4& view, const Mat4& proj,
                   float screenW, float screenH) {

        Vec3 origin = m_dragStartPos; // axis passes through original position

        switch (active) {
        // --- Axis translate ---
        case GizmoAxis::X: {
            Vec3 ad = {1,0,0};
            float t;
            closestPointOnLine(rayOrig, rayDir, origin, ad, t);
            obj.transform.position.x = origin.x + (t - m_dragAnchorT);
            break;
        }
        case GizmoAxis::Y: {
            Vec3 ad = {0,1,0};
            float t;
            closestPointOnLine(rayOrig, rayDir, origin, ad, t);
            obj.transform.position.y = origin.y + (t - m_dragAnchorT);
            break;
        }
        case GizmoAxis::Z: {
            Vec3 ad = {0,0,1};
            float t;
            closestPointOnLine(rayOrig, rayDir, origin, ad, t);
            obj.transform.position.z = origin.z + (t - m_dragAnchorT);
            break;
        }
        // --- Plane translate ---
        case GizmoAxis::XZ: {
            float t = rayPlaneIntersect(rayOrig, rayDir, origin, {0,1,0});
            if (t > 0.f) {
                Vec3 hit = rayOrig + rayDir * t;
                obj.transform.position.x = origin.x + (hit.x - m_dragAnchor.x);
                obj.transform.position.z = origin.z + (hit.z - m_dragAnchor.z);
            }
            break;
        }
        case GizmoAxis::XY: {
            float t = rayPlaneIntersect(rayOrig, rayDir, origin, {0,0,1});
            if (t > 0.f) {
                Vec3 hit = rayOrig + rayDir * t;
                obj.transform.position.x = origin.x + (hit.x - m_dragAnchor.x);
                obj.transform.position.y = origin.y + (hit.y - m_dragAnchor.y);
            }
            break;
        }
        case GizmoAxis::YZ: {
            float t = rayPlaneIntersect(rayOrig, rayDir, origin, {1,0,0});
            if (t > 0.f) {
                Vec3 hit = rayOrig + rayDir * t;
                obj.transform.position.y = origin.y + (hit.y - m_dragAnchor.y);
                obj.transform.position.z = origin.z + (hit.z - m_dragAnchor.z);
            }
            break;
        }
        // --- Uniform scale ---
        case GizmoAxis::ScaleAll: {
            // Map vertical mouse movement (up=bigger) to uniform scale.
            // Anchored to drag-start mouse Y so there is no jump on first frame.
            float normY   = 1.f - static_cast<float>(my)            / screenH;
            float startY  = 1.f - m_dragStartMouseY                 / screenH;
            float scaleFactor = 1.f + (normY - startY) * 2.f;
            scaleFactor = std::max(0.05f, scaleFactor);
            obj.transform.scale = m_dragStartScale * scaleFactor;
            break;
        }
        // --- Rotate ---
        case GizmoAxis::RotX: {
            float t = rayPlaneIntersect(rayOrig, rayDir, origin, {1,0,0});
            if (t > 0.f) {
                Vec3 d = (rayOrig + rayDir * t) - origin;
                float angle = std::atan2(d.z, d.y);
                float delta = angle - m_dragStartAngle;
                if (delta >  PI) delta -= 2.f*PI;
                if (delta < -PI) delta += 2.f*PI;
                obj.transform.eulerDeg.x = m_dragStartRot.x + delta * RAD2DEG;
            }
            break;
        }
        case GizmoAxis::RotY: {
            float t = rayPlaneIntersect(rayOrig, rayDir, origin, {0,1,0});
            if (t > 0.f) {
                Vec3 d = (rayOrig + rayDir * t) - origin;
                float angle = std::atan2(d.z, d.x);
                float delta = angle - m_dragStartAngle;
                if (delta >  PI) delta -= 2.f*PI;
                if (delta < -PI) delta += 2.f*PI;
                obj.transform.eulerDeg.y = m_dragStartRot.y + delta * RAD2DEG;
            }
            break;
        }
        case GizmoAxis::RotZ: {
            float t = rayPlaneIntersect(rayOrig, rayDir, origin, {0,0,1});
            if (t > 0.f) {
                Vec3 d = (rayOrig + rayDir * t) - origin;
                float angle = std::atan2(d.y, d.x);
                float delta = angle - m_dragStartAngle;
                if (delta >  PI) delta -= 2.f*PI;
                if (delta < -PI) delta += 2.f*PI;
                obj.transform.eulerDeg.z = m_dragStartRot.z + delta * RAD2DEG;
            }
            break;
        }
        default: break;
        }

        // In Scale mode the X/Y/Z cases above modify position; override with scale
        if (mode == GizmoMode::Scale) {
            Vec3 ad = axisDir(active);
            if (active == GizmoAxis::X || active == GizmoAxis::Y || active == GizmoAxis::Z) {
                float t;
                closestPointOnLine(rayOrig, rayDir, origin, ad, t);
                float delta  = t - m_dragAnchorT;
                float refLen = GizmoScale(m_dragStartPos, m_dragStartPos + Vec3{5,5,5});
                float factor = std::max(0.05f, 1.f + delta / std::max(1e-4f, refLen * 5.f));
                if (active == GizmoAxis::X) obj.transform.scale.x = m_dragStartScale.x * factor;
                if (active == GizmoAxis::Y) obj.transform.scale.y = m_dragStartScale.y * factor;
                if (active == GizmoAxis::Z) obj.transform.scale.z = m_dragStartScale.z * factor;
                obj.transform.position = m_dragStartPos; // restore position
            }
        }
    }

    // -----------------------------------------------------------------------
    // Axis direction helpers
    // -----------------------------------------------------------------------
    static Vec3 axisDir(GizmoAxis a) {
        switch(a) {
        case GizmoAxis::X: return {1,0,0};
        case GizmoAxis::Y: return {0,1,0};
        case GizmoAxis::Z: return {0,0,1};
        default:           return {0,0,0};
        }
    }

    // -----------------------------------------------------------------------
    // Geometry emit helpers
    //
    // These replace all ImGui draw-list calls.  Each helper appends
    // vertices directly into the CPU-side vector; the caller uploads the
    // result to a CpuToGpu RHI buffer once per frame.
    // -----------------------------------------------------------------------

    static void EmitLine(std::vector<GizmoVertex>& lines,
                         Vec3 a, Vec3 b, Vec4 col) {
        lines.push_back({a, col});
        lines.push_back({b, col});
    }

    static void EmitTriangle(std::vector<GizmoVertex>& tris,
                             Vec3 a, Vec3 b, Vec3 c, Vec4 col) {
        tris.push_back({a, col});
        tris.push_back({b, col});
        tris.push_back({c, col});
    }

    // Filled quad split along the a-c diagonal
    static void EmitQuad(std::vector<GizmoVertex>& tris,
                         Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec4 col) {
        EmitTriangle(tris, a, b, c, col);
        EmitTriangle(tris, a, c, d, col);
    }

    // Cone arrowhead: N-sided base centred at (tip - axDir*height), apex at tip.
    // Side faces only (open base) keeps vertex count low.
    // GPU concept: each triangle shares the apex vertex; the winding order
    // is consistent so back-face culling is disabled in the gizmo pipeline.
    static void EmitCone(std::vector<GizmoVertex>& tris,
                         Vec3 tip, Vec3 axDir,
                         float radius, float height, int N, Vec4 col) {
        Vec3 right      = perpendicularTo(axDir);
        Vec3 up         = cross(axDir, right).normalized();
        Vec3 baseCenter = tip - axDir * height;

        for (int i = 0; i < N; ++i) {
            float a0 = 2.f * PI * float(i)     / float(N);
            float a1 = 2.f * PI * float(i + 1) / float(N);
            Vec3  b0 = baseCenter + right * (std::cos(a0) * radius)
                                  + up    * (std::sin(a0) * radius);
            Vec3  b1 = baseCenter + right * (std::cos(a1) * radius)
                                  + up    * (std::sin(a1) * radius);
            // Side face (visible from outside)
            EmitTriangle(tris, tip, b0, b1, col);
            // Base cap (winding reversed to face away from tip)
            EmitTriangle(tris, baseCenter, b1, b0, col);
        }
    }

    // Axis-aligned cube centred at 'center' with half-size h (6 faces = 12 tris).
    static void EmitCube(std::vector<GizmoVertex>& tris,
                         Vec3 center, float h, Vec4 col) {
        Vec3 v[8] = {
            {center.x-h, center.y-h, center.z-h},
            {center.x+h, center.y-h, center.z-h},
            {center.x+h, center.y+h, center.z-h},
            {center.x-h, center.y+h, center.z-h},
            {center.x-h, center.y-h, center.z+h},
            {center.x+h, center.y-h, center.z+h},
            {center.x+h, center.y+h, center.z+h},
            {center.x-h, center.y+h, center.z+h},
        };
        EmitQuad(tris, v[0], v[1], v[2], v[3], col); // -Z face
        EmitQuad(tris, v[5], v[4], v[7], v[6], col); // +Z face
        EmitQuad(tris, v[4], v[0], v[3], v[7], col); // -X face
        EmitQuad(tris, v[1], v[5], v[6], v[2], col); // +X face
        EmitQuad(tris, v[4], v[5], v[1], v[0], col); // -Y face
        EmitQuad(tris, v[3], v[2], v[6], v[7], col); // +Y face
    }

    // Ring in the plane spanned by axX and axY (N line segments, LineList).
    static void EmitRing(std::vector<GizmoVertex>& lines,
                         Vec3 center, Vec3 axX, Vec3 axY,
                         float radius, int N, Vec4 col) {
        for (int i = 0; i < N; ++i) {
            float a0 = 2.f * PI * float(i)     / float(N);
            float a1 = 2.f * PI * float(i + 1) / float(N);
            Vec3  p0 = center + axX * (std::cos(a0) * radius)
                              + axY * (std::sin(a0) * radius);
            Vec3  p1 = center + axX * (std::cos(a1) * radius)
                              + axY * (std::sin(a1) * radius);
            EmitLine(lines, p0, p1, col);
        }
    }

    // Returns a unit vector perpendicular to v (arbitrary orientation)
    static Vec3 perpendicularTo(const Vec3& v) {
        Vec3 candidate = (std::abs(v.x) < 0.9f) ? Vec3{1,0,0} : Vec3{0,1,0};
        return cross(v, candidate).normalized();
    }

    // -----------------------------------------------------------------------
    // Translate / Scale geometry builder
    // -----------------------------------------------------------------------
    void BuildTranslateScaleGeometry(const SceneObject& obj,
                                     Vec3 cameraPos, float sz,
                                     std::vector<GizmoVertex>& lines,
                                     std::vector<GizmoVertex>& tris) const {
        Vec3  origin = obj.transform.position;
        float axLen  = sz;

        Vec4 xCol = AxisColor(GizmoAxis::X, hovered, active, kXNorm, kHot);
        Vec4 yCol = AxisColor(GizmoAxis::Y, hovered, active, kYNorm, kHot);
        Vec4 zCol = AxisColor(GizmoAxis::Z, hovered, active, kZNorm, kHot);

        Vec3 xTip = origin + Vec3{axLen, 0,     0    };
        Vec3 yTip = origin + Vec3{0,     axLen, 0    };
        Vec3 zTip = origin + Vec3{0,     0,     axLen};

        // Axis shafts (LineList topology)
        EmitLine(lines, origin, xTip, xCol);
        EmitLine(lines, origin, yTip, yCol);
        EmitLine(lines, origin, zTip, zCol);

        if (mode == GizmoMode::Translate) {
            // Arrowhead cones at each tip (TriangleList topology)
            // Cone radius = 7% of gizmo size, height = 22%
            float coneR = sz * 0.07f;
            float coneH = sz * 0.22f;
            EmitCone(tris, xTip, {1,0,0}, coneR, coneH, 8, xCol);
            EmitCone(tris, yTip, {0,1,0}, coneR, coneH, 8, yCol);
            EmitCone(tris, zTip, {0,0,1}, coneR, coneH, 8, zCol);

            // Plane handles: semi-transparent quads (alpha ~0.35 normal, ~0.65 hot)
            float ph = sz * 0.35f;
            float hs = sz * 0.25f;

            // XZ plane (moves X and Z, coloured green like the Y axis norm)
            Vec4 xzFill = AxisColor(GizmoAxis::XZ, hovered, active,
                {kYNorm.x, kYNorm.y, kYNorm.z, 0.35f},
                {kHot.x,  kHot.y,  kHot.z,  0.65f});
            EmitQuad(tris,
                origin + Vec3{ph,    0, ph   }, origin + Vec3{ph+hs, 0, ph   },
                origin + Vec3{ph+hs, 0, ph+hs}, origin + Vec3{ph,    0, ph+hs},
                xzFill);

            // XY plane (moves X and Y, coloured blue like Z norm)
            Vec4 xyFill = AxisColor(GizmoAxis::XY, hovered, active,
                {kZNorm.x, kZNorm.y, kZNorm.z, 0.35f},
                {kHot.x,  kHot.y,  kHot.z,  0.65f});
            EmitQuad(tris,
                origin + Vec3{ph,    ph,    0}, origin + Vec3{ph+hs, ph,    0},
                origin + Vec3{ph+hs, ph+hs, 0}, origin + Vec3{ph,    ph+hs, 0},
                xyFill);

            // YZ plane (moves Y and Z, coloured red like X norm)
            Vec4 yzFill = AxisColor(GizmoAxis::YZ, hovered, active,
                {kXNorm.x, kXNorm.y, kXNorm.z, 0.35f},
                {kHot.x,  kHot.y,  kHot.z,  0.65f});
            EmitQuad(tris,
                origin + Vec3{0, ph,    ph   }, origin + Vec3{0, ph+hs, ph   },
                origin + Vec3{0, ph+hs, ph+hs}, origin + Vec3{0, ph,    ph+hs},
                yzFill);

        } else { // Scale mode
            // Cube end-caps at each axis tip
            float cubeH = sz * 0.065f;
            EmitCube(tris, xTip, cubeH, xCol);
            EmitCube(tris, yTip, cubeH, yCol);
            EmitCube(tris, zTip, cubeH, zCol);

            // Uniform scale: larger center cube
            Vec4 cCol = AxisColor(GizmoAxis::ScaleAll, hovered, active,
                                  {0.8f, 0.8f, 0.8f, 0.9f}, kHot);
            EmitCube(tris, origin, cubeH * 1.5f, cCol);
        }
    }

    // -----------------------------------------------------------------------
    // Rotate geometry builder (three orthogonal rings, LineList topology)
    // -----------------------------------------------------------------------
    void BuildRotateGeometry(const SceneObject& obj,
                             Vec3 cameraPos, float sz,
                             std::vector<GizmoVertex>& lines) const {
        Vec3  origin = obj.transform.position;
        float ringR  = sz * 1.1f;

        Vec4 rxCol = AxisColor(GizmoAxis::RotX, hovered, active, kXNorm, kHot);
        Vec4 ryCol = AxisColor(GizmoAxis::RotY, hovered, active, kYNorm, kHot);
        Vec4 rzCol = AxisColor(GizmoAxis::RotZ, hovered, active, kZNorm, kHot);

        // RotX: ring in the YZ plane  (span axes: Y and Z)
        EmitRing(lines, origin, {0,1,0}, {0,0,1}, ringR, 64, rxCol);
        // RotY: ring in the XZ plane  (span axes: X and Z)
        EmitRing(lines, origin, {1,0,0}, {0,0,1}, ringR, 64, ryCol);
        // RotZ: ring in the XY plane  (span axes: X and Y)
        EmitRing(lines, origin, {1,0,0}, {0,1,0}, ringR, 64, rzCol);
    }
};
