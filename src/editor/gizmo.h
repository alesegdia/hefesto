#pragma once
// ===========================================================================
// gizmo.h  –  3-D transform gizmo (Translate / Rotate / Scale)
//
// Usage each frame:
//   1. gizmo.update(mouseX, mouseY, lmbDown, lmbJustPressed,
//                   imguiWantsMouse, obj, camPos, view, proj, w, h);
//   2. gizmo.render(obj, camPos, view, proj, w, h);
// ===========================================================================
#include "math_utils.h"
#include "scene.h"
#include "imgui.h"
#include <cmath>
#include <algorithm>

// ---------------------------------------------------------------------------
// Enums
// ---------------------------------------------------------------------------
enum class GizmoMode { Translate, Rotate, Scale };

enum class GizmoAxis {
    None,
    X, Y, Z,           // axis handles
    XZ, XY, YZ,        // translate/scale plane handles
    RotX, RotY, RotZ,   // rotation rings  (X=red ring in YZ plane, etc.)
    ScaleAll            // uniform scale (center dot)
};

// ---------------------------------------------------------------------------
// Internal 2-D hit-test helpers (screen-space)
// ---------------------------------------------------------------------------
namespace gizmo_detail {

inline float dist2D(ImVec2 a, ImVec2 b) {
    float dx = a.x - b.x, dy = a.y - b.y;
    return std::sqrt(dx*dx + dy*dy);
}

inline float distToSegment2D(ImVec2 p, ImVec2 a, ImVec2 b) {
    float dx = b.x-a.x, dy = b.y-a.y;
    float len2 = dx*dx + dy*dy;
    if (len2 < 1e-6f) return dist2D(p, a);
    float t = std::max(0.f, std::min(1.f, ((p.x-a.x)*dx + (p.y-a.y)*dy) / len2));
    ImVec2 closest = { a.x + t*dx, a.y + t*dy };
    return dist2D(p, closest);
}

// Is point P inside the convex quadrilateral A→B→C→D (screen space)?
inline bool pointInQuad2D(ImVec2 p, ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d) {
    // Use the cross-product sign test for each edge (assumes CCW or CW, just compare sign)
    auto cross2 = [](ImVec2 o, ImVec2 v, ImVec2 pt) {
        return (v.x-o.x)*(pt.y-o.y) - (v.y-o.y)*(pt.x-o.x);
    };
    float s0 = cross2(a,b,p), s1 = cross2(b,c,p),
          s2 = cross2(c,d,p), s3 = cross2(d,a,p);
    return (s0>=0&&s1>=0&&s2>=0&&s3>=0) || (s0<=0&&s1<=0&&s2<=0&&s3<=0);
}

// Distance from P to the nearest sample on a circle (screen-space projected ring)
inline float distToRing2D(ImVec2 p, ImVec2 center, float screenRadius) {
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
    // update() – call once per frame before render()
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
                applyDrag(mouseX, mouseY, rayOrig, rayDir, obj, view, proj, screenW, screenH);
            } else {
                // Button released – end drag
                isDragging = false;
                active     = GizmoAxis::None;
            }
        } else {
            // Update hover
            hovered = hitTest(static_cast<float>(mouseX), static_cast<float>(mouseY),
                              obj, cameraPos, view, proj, screenW, screenH);

            if (lmbJustPressed && hovered != GizmoAxis::None) {
                // Start drag
                isDragging        = true;
                active            = hovered;
                m_dragStartMouseY = static_cast<float>(mouseY);
                beginDrag(rayOrig, rayDir, obj, cameraPos);
            }
        }
    }

    // -----------------------------------------------------------------------
    // render() – draws the gizmo overlay using ImGui foreground draw list
    // -----------------------------------------------------------------------
    void render(const SceneObject& obj,
                Vec3 cameraPos, const Mat4& view, const Mat4& proj,
                float screenW, float screenH) const {

        Vec3 origin = obj.transform.position;
        float sz    = gizmoScale(origin, cameraPos);

        // Discard if behind camera
        Vec2 oVec = worldToScreen(origin, view, proj, screenW, screenH);
        if (oVec.x < -screenW) return;

        ImDrawList* dl = ImGui::GetForegroundDrawList();
        ImVec2 oSS     = { oVec.x, oVec.y };

        if (mode == GizmoMode::Translate || mode == GizmoMode::Scale) {
            drawTranslateScaleGizmo(dl, obj, cameraPos, oSS, sz, view, proj, screenW, screenH);
        } else if (mode == GizmoMode::Rotate) {
            drawRotateGizmo(dl, obj, cameraPos, oSS, sz, view, proj, screenW, screenH);
        }
    }

private:
    // -----------------------------------------------------------------------
    // Drag state
    // -----------------------------------------------------------------------
    Vec3  m_dragStartPos;
    Vec3  m_dragStartScale;
    Vec3  m_dragStartRot;
    Vec3  m_dragAnchor;         // world-space hit point at drag start
    float m_dragAnchorT     = 0; // parametric t along axis at drag start
    float m_dragStartAngle  = 0.f;
    float m_dragStartMouseY = 0.f; // screen-Y at drag start (for ScaleAll)

    // -----------------------------------------------------------------------
    // Helpers
    // -----------------------------------------------------------------------

    // Gizmo world-space size – constant apparent screen size
    float gizmoScale(Vec3 objPos, Vec3 cameraPos) const {
        return (objPos - cameraPos).length() * 0.13f;
    }

    // Colour for an axis handle, highlighting when hovered or active
    static ImU32 axisColor(GizmoAxis a, GizmoAxis hov, GizmoAxis act,
                            ImU32 normal, ImU32 hot = IM_COL32(255,220,50,255)) {
        return (hov == a || act == a) ? hot : normal;
    }

    // Convert world point to ImVec2 screen position
    ImVec2 ss(const Vec3& p, const Mat4& view, const Mat4& proj,
               float sw, float sh) const {
        Vec2 v = worldToScreen(p, view, proj, sw, sh);
        return { v.x, v.y };
    }

    // -----------------------------------------------------------------------
    // Hit testing (screen-space 2-D)
    // -----------------------------------------------------------------------
    GizmoAxis hitTest(float mx, float my,
                      const SceneObject& obj, Vec3 cameraPos,
                      const Mat4& view, const Mat4& proj,
                      float screenW, float screenH) const {

        using namespace gizmo_detail;
        Vec3 origin = obj.transform.position;
        float sz    = gizmoScale(origin, cameraPos);
        ImVec2 mp   = { mx, my };

        auto project = [&](Vec3 p) { return ss(p, view, proj, screenW, screenH); };

        if (mode == GizmoMode::Translate || mode == GizmoMode::Scale) {
            float axLen = sz;
            float ph    = sz * 0.35f;
            float hs    = sz * 0.25f;

            ImVec2 oSS  = project(origin);
            ImVec2 xEnd = project(origin + Vec3{ axLen, 0, 0 });
            ImVec2 yEnd = project(origin + Vec3{ 0, axLen, 0 });
            ImVec2 zEnd = project(origin + Vec3{ 0, 0, axLen });

            // --- Plane handles (check before axes to give priority) ---
            if (mode == GizmoMode::Translate) {
                // XZ plane (green quad)
                ImVec2 xzA = project(origin + Vec3{ph,    0, ph   });
                ImVec2 xzB = project(origin + Vec3{ph+hs, 0, ph   });
                ImVec2 xzC = project(origin + Vec3{ph+hs, 0, ph+hs});
                ImVec2 xzD = project(origin + Vec3{ph,    0, ph+hs});
                if (pointInQuad2D(mp, xzA, xzB, xzC, xzD)) return GizmoAxis::XZ;

                // XY plane (blue quad)
                ImVec2 xyA = project(origin + Vec3{ph,    ph,    0});
                ImVec2 xyB = project(origin + Vec3{ph+hs, ph,    0});
                ImVec2 xyC = project(origin + Vec3{ph+hs, ph+hs, 0});
                ImVec2 xyD = project(origin + Vec3{ph,    ph+hs, 0});
                if (pointInQuad2D(mp, xyA, xyB, xyC, xyD)) return GizmoAxis::XY;

                // YZ plane (red quad)
                ImVec2 yzA = project(origin + Vec3{0, ph,    ph   });
                ImVec2 yzB = project(origin + Vec3{0, ph+hs, ph   });
                ImVec2 yzC = project(origin + Vec3{0, ph+hs, ph+hs});
                ImVec2 yzD = project(origin + Vec3{0, ph,    ph+hs});
                if (pointInQuad2D(mp, yzA, yzB, yzC, yzD)) return GizmoAxis::YZ;
            }

            // Scale – center uniform handle
            if (mode == GizmoMode::Scale) {
                float cr = sz * 0.12f;
                if (dist2D(mp, oSS) < cr * 2.5f) return GizmoAxis::ScaleAll;
            }

            // --- Axis handles ---
            const float thresh = 9.f; // pixels
            if (distToSegment2D(mp, oSS, xEnd) < thresh) return GizmoAxis::X;
            if (distToSegment2D(mp, oSS, yEnd) < thresh) return GizmoAxis::Y;
            if (distToSegment2D(mp, oSS, zEnd) < thresh) return GizmoAxis::Z;
        }

        if (mode == GizmoMode::Rotate) {
            float ringR = sz * 1.1f;
            float thresh = 10.f; // pixels
            ImVec2 oSS = project(origin);

            // Estimate ring's screen radius by projecting one point on each ring
            Vec3 xRingPt = origin + Vec3{0,  ringR, 0};  // RotX ring in YZ plane
            Vec3 yRingPt = origin + Vec3{ringR, 0,  0};  // RotY ring in XZ plane
            Vec3 zRingPt = origin + Vec3{ringR, 0,  0};  // RotZ ring in XY plane

            float screenRing = gizmo_detail::dist2D(oSS, project(yRingPt));
            float distFromCenter = dist2D(mp, oSS);

            // Use the same screen radius for all rings (approximate)
            float outer = screenRing + thresh;
            float inner = std::max(0.f, screenRing - thresh);
            if (distFromCenter > inner && distFromCenter < outer) {
                // Determine which ring (closest normal to camera direction)
                Vec3 camDir = (origin - Vec3{
                    view.m[3*4+0], view.m[3*4+1], view.m[3*4+2]}).normalized();
                // Check which ring plane the mouse is near
                // Use secondary screen projections for X/Z ring distinction
                Vec3 xPt = origin + Vec3{0, 0, ringR};    // RotX ring
                Vec3 zPt = origin + Vec3{0, ringR, 0};    // RotZ ring
                float xRSS = gizmo_detail::dist2D(oSS, project(xPt));
                float zRSS = gizmo_detail::dist2D(oSS, project(zPt));
                float yRSS = screenRing;

                // Pick the ring with the largest projected radius (most face-on to camera)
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
    void beginDrag(Vec3 rayOrig, Vec3 rayDir, const SceneObject& obj, Vec3 cameraPos) {
        m_dragStartPos   = obj.transform.position;
        m_dragStartScale = obj.transform.scale;
        m_dragStartRot   = obj.transform.eulerDeg;

        Vec3 origin = obj.transform.position;
        float sz    = gizmoScale(origin, cameraPos);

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
        // --- Uniform scale ---
        case GizmoAxis::ScaleAll:
            m_dragAnchor = { (float)(0), (float)(0), (float)(0) }; // unused
            break;
        default: break;
        }
    }

    // -----------------------------------------------------------------------
    // Apply drag each frame
    // -----------------------------------------------------------------------
    void applyDrag(double mx, double my,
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

        // Handle scale modes re-used X/Y/Z above (they are overloaded with translate)
        // For Scale mode, apply scale instead of position
        if (mode == GizmoMode::Scale) {
            float sz = gizmoScale(origin, origin); // approx
            Vec3 ad  = axisDir(active);

            if (active == GizmoAxis::X || active == GizmoAxis::Y || active == GizmoAxis::Z) {
                float t;
                closestPointOnLine(rayOrig, rayDir, origin, ad, t);
                float delta = (t - m_dragAnchorT);
                float refLen = gizmoScale(m_dragStartPos, m_dragStartPos + Vec3{5,5,5});
                float factor = 1.f + delta / std::max(1e-4f, refLen * 5.f);
                factor = std::max(0.05f, factor);
                if (active == GizmoAxis::X) obj.transform.scale.x = m_dragStartScale.x * factor;
                if (active == GizmoAxis::Y) obj.transform.scale.y = m_dragStartScale.y * factor;
                if (active == GizmoAxis::Z) obj.transform.scale.z = m_dragStartScale.z * factor;
                // Also reset position to start (scale drag overwrites translate)
                obj.transform.position = m_dragStartPos;
            }
        }
    }

    // -----------------------------------------------------------------------
    // Axis direction for X/Y/Z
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
    // Draw helpers
    // -----------------------------------------------------------------------

    // Arrow (line + triangle arrowhead)
    static void drawArrow(ImDrawList* dl, ImVec2 from, ImVec2 to, ImU32 col,
                          float thickness = 2.5f) {
        dl->AddLine(from, to, col, thickness);
        float dx = to.x - from.x, dy = to.y - from.y;
        float len = std::sqrt(dx*dx + dy*dy);
        if (len < 2.f) return;
        dx /= len; dy /= len;
        float al = 14.f, aw = 5.f;
        ImVec2 left  = { to.x - dx*al + dy*aw, to.y - dy*al - dx*aw };
        ImVec2 right = { to.x - dx*al - dy*aw, to.y - dy*al + dx*aw };
        dl->AddTriangleFilled(to, left, right, col);
    }

    // Small box end-cap (for scale handles)
    static void drawBoxCap(ImDrawList* dl, ImVec2 center, ImU32 col, float size = 7.f) {
        float h = size * 0.5f;
        dl->AddRectFilled({center.x-h, center.y-h}, {center.x+h, center.y+h}, col);
        dl->AddRect({center.x-h, center.y-h}, {center.x+h, center.y+h},
                    IM_COL32(0,0,0,180), 0.f, 0, 1.f);
    }

    // Filled quad (plane handle)
    static void drawPlaneHandle(ImDrawList* dl,
                                 ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d,
                                 ImU32 fill, ImU32 edge) {
        dl->AddQuadFilled(a, b, c, d, fill);
        dl->AddQuad(a, b, c, d, edge, 1.5f);
    }

    // Circle projected onto screen (N segments)
    static void drawCircle3D(ImDrawList* dl,
                              Vec3 center, Vec3 axisX, Vec3 axisY, float radius,
                              const Mat4& view, const Mat4& proj,
                              float sw, float sh, ImU32 col, float thickness = 2.f) {
        constexpr int N = 64;
        ImVec2 pts[N + 1];
        for (int i = 0; i <= N; ++i) {
            float ang = (float)i / (float)N * 2.f * PI;
            Vec3 p = center + axisX * (std::cos(ang) * radius)
                             + axisY * (std::sin(ang) * radius);
            Vec2 s = worldToScreen(p, view, proj, sw, sh);
            pts[i] = { s.x, s.y };
        }
        dl->AddPolyline(pts, N + 1, col, ImDrawFlags_None, thickness);
    }

    // -----------------------------------------------------------------------
    // Translate / Scale gizmo rendering
    // -----------------------------------------------------------------------
    void drawTranslateScaleGizmo(ImDrawList* dl,
                                  const SceneObject& obj, Vec3 cameraPos,
                                  ImVec2 oSS, float sz,
                                  const Mat4& view, const Mat4& proj,
                                  float sw, float sh) const {
        Vec3 origin = obj.transform.position;
        float axLen = sz;

        auto proj3 = [&](Vec3 p){ return ss(p, view, proj, sw, sh); };

        ImVec2 xEnd = proj3(origin + Vec3{axLen, 0, 0});
        ImVec2 yEnd = proj3(origin + Vec3{0, axLen, 0});
        ImVec2 zEnd = proj3(origin + Vec3{0, 0, axLen});

        // Colors (Blender-like)
        const ImU32 xNorm = IM_COL32(220,  50,  50, 230);
        const ImU32 yNorm = IM_COL32( 50, 220,  50, 230);
        const ImU32 zNorm = IM_COL32( 50,  50, 220, 230);
        const ImU32 hot   = IM_COL32(255, 220,  50, 255);

        ImU32 xCol = axisColor(GizmoAxis::X,  hovered, active, xNorm, hot);
        ImU32 yCol = axisColor(GizmoAxis::Y,  hovered, active, yNorm, hot);
        ImU32 zCol = axisColor(GizmoAxis::Z,  hovered, active, zNorm, hot);

        // Draw axes
        if (mode == GizmoMode::Translate) {
            drawArrow(dl, oSS, xEnd, xCol);
            drawArrow(dl, oSS, yEnd, yCol);
            drawArrow(dl, oSS, zEnd, zCol);
        } else {
            // Scale: axis line + box cap
            dl->AddLine(oSS, xEnd, xCol, 2.5f);
            dl->AddLine(oSS, yEnd, yCol, 2.5f);
            dl->AddLine(oSS, zEnd, zCol, 2.5f);
            drawBoxCap(dl, xEnd, xCol);
            drawBoxCap(dl, yEnd, yCol);
            drawBoxCap(dl, zEnd, zCol);
            // Uniform scale center
            ImU32 cCol = axisColor(GizmoAxis::ScaleAll, hovered, active,
                                   IM_COL32(200,200,200,220), hot);
            drawBoxCap(dl, oSS, cCol, 10.f);
        }

        // Plane handles (translate only)
        if (mode == GizmoMode::Translate) {
            float ph = sz * 0.35f, hs = sz * 0.25f;
            const ImU32 alpha = 80;

            // XZ (green, moves on ground)
            ImU32 xzFill = (hovered==GizmoAxis::XZ||active==GizmoAxis::XZ)
                           ? IM_COL32(50,220,50,160) : IM_COL32(50,220,50,alpha);
            drawPlaneHandle(dl,
                proj3(origin + Vec3{ph,    0, ph   }),
                proj3(origin + Vec3{ph+hs, 0, ph   }),
                proj3(origin + Vec3{ph+hs, 0, ph+hs}),
                proj3(origin + Vec3{ph,    0, ph+hs}),
                xzFill, yNorm);

            // XY (blue, frontal plane)
            ImU32 xyFill = (hovered==GizmoAxis::XY||active==GizmoAxis::XY)
                           ? IM_COL32(50,50,220,160) : IM_COL32(50,50,220,alpha);
            drawPlaneHandle(dl,
                proj3(origin + Vec3{ph,    ph,    0}),
                proj3(origin + Vec3{ph+hs, ph,    0}),
                proj3(origin + Vec3{ph+hs, ph+hs, 0}),
                proj3(origin + Vec3{ph,    ph+hs, 0}),
                xyFill, zNorm);

            // YZ (red, side plane)
            ImU32 yzFill = (hovered==GizmoAxis::YZ||active==GizmoAxis::YZ)
                           ? IM_COL32(220,50,50,160) : IM_COL32(220,50,50,alpha);
            drawPlaneHandle(dl,
                proj3(origin + Vec3{0, ph,    ph   }),
                proj3(origin + Vec3{0, ph+hs, ph   }),
                proj3(origin + Vec3{0, ph+hs, ph+hs}),
                proj3(origin + Vec3{0, ph,    ph+hs}),
                yzFill, xNorm);
        }
    }

    // -----------------------------------------------------------------------
    // Rotate gizmo rendering (3 rings)
    // -----------------------------------------------------------------------
    void drawRotateGizmo(ImDrawList* dl,
                          const SceneObject& obj, Vec3 cameraPos,
                          ImVec2 oSS, float sz,
                          const Mat4& view, const Mat4& proj,
                          float sw, float sh) const {
        Vec3 origin = obj.transform.position;
        float ringR = sz * 1.1f;

        const ImU32 hot = IM_COL32(255, 220, 50, 255);

        ImU32 rxCol = axisColor(GizmoAxis::RotX, hovered, active,
                                IM_COL32(220, 50, 50, 230), hot);
        ImU32 ryCol = axisColor(GizmoAxis::RotY, hovered, active,
                                IM_COL32( 50,220, 50, 230), hot);
        ImU32 rzCol = axisColor(GizmoAxis::RotZ, hovered, active,
                                IM_COL32( 50, 50,220, 230), hot);

        // RotX – ring in YZ plane
        drawCircle3D(dl, origin, {0,1,0}, {0,0,1}, ringR, view, proj, sw, sh, rxCol, 2.5f);
        // RotY – ring in XZ plane
        drawCircle3D(dl, origin, {1,0,0}, {0,0,1}, ringR, view, proj, sw, sh, ryCol, 2.5f);
        // RotZ – ring in XY plane
        drawCircle3D(dl, origin, {1,0,0}, {0,1,0}, ringR, view, proj, sw, sh, rzCol, 2.5f);
    }
};
