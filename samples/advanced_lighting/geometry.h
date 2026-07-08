#pragma once
// ===========================================================================
// geometry.h  –  procedural mesh generators: cube, plane, sphere, grid
// ===========================================================================
#include "types.h"
#include <vector>
#include <cmath>

static void generateCube(std::vector<Vertex>& verts, std::vector<uint32_t>& idx) {
    const float normals[6][3] = {
        { 0, 0, 1}, { 0, 0,-1}, { 0, 1, 0},
        { 0,-1, 0}, { 1, 0, 0}, {-1, 0, 0}
    };
    const float pos[6][4][3] = {
        {{-0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{-0.5f, 0.5f, 0.5f}},
        {{ 0.5f,-0.5f,-0.5f},{-0.5f,-0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f}},
        {{-0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},{-0.5f, 0.5f,-0.5f}},
        {{-0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f, 0.5f},{-0.5f,-0.5f, 0.5f}},
        {{ 0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f, 0.5f}},
        {{-0.5f,-0.5f,-0.5f},{-0.5f,-0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},{-0.5f, 0.5f,-0.5f}},
    };
    const float uv[4][2] = {{0,0},{1,0},{1,1},{0,1}};
    for (int f = 0; f < 6; ++f) {
        uint32_t base = static_cast<uint32_t>(verts.size());
        for (int v = 0; v < 4; ++v) {
            verts.push_back({ {pos[f][v][0], pos[f][v][1], pos[f][v][2]},
                              {normals[f][0], normals[f][1], normals[f][2]},
                              {uv[v][0], uv[v][1]} });
        }
        idx.push_back(base); idx.push_back(base+1); idx.push_back(base+2);
        idx.push_back(base+2); idx.push_back(base+3); idx.push_back(base);
    }
}

static void generatePlane(std::vector<Vertex>& verts, std::vector<uint32_t>& idx, float sz) {
    float h = sz * 0.5f;
    uint32_t base = static_cast<uint32_t>(verts.size());
    verts.push_back({{-h, 0, -h},{0,1,0},{0,0}});
    verts.push_back({{ h, 0, -h},{0,1,0},{1,0}});
    verts.push_back({{ h, 0,  h},{0,1,0},{1,1}});
    verts.push_back({{-h, 0,  h},{0,1,0},{0,1}});
    idx.push_back(base); idx.push_back(base+2); idx.push_back(base+1);
    idx.push_back(base); idx.push_back(base+3); idx.push_back(base+2);
}

static void generateSphere(std::vector<Vertex>& verts, std::vector<uint32_t>& idx,
                            float radius, int segs, int rings) {
    uint32_t base = static_cast<uint32_t>(verts.size());
    for (int y = 0; y <= rings; ++y) {
        for (int x = 0; x <= segs; ++x) {
            float xs = (float)x / segs, ys = (float)y / rings;
            float xp = std::cos(xs*2.f*PI) * std::sin(ys*PI);
            float yp = std::cos(ys*PI);
            float zp = std::sin(xs*2.f*PI) * std::sin(ys*PI);
            verts.push_back({{xp*radius,yp*radius,zp*radius},{xp,yp,zp},{xs,ys}});
        }
    }
    for (int y = 0; y < rings; ++y) {
        for (int x = 0; x < segs; ++x) {
            uint32_t i0 = base + y*(segs+1)+x,  i1 = i0+1;
            uint32_t i2 = base + (y+1)*(segs+1)+x, i3 = i2+1;
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i2);
            idx.push_back(i1); idx.push_back(i3); idx.push_back(i2);
        }
    }
}

static void generateGrid(std::vector<GridVertex>& verts, int halfExt, float y) {
    float lo = -(float)halfExt;
    float hi =  (float)halfExt;
    // Lines parallel to the X axis (sweep along Z)
    for (int i = -halfExt; i <= halfExt; ++i) {
        float z = (float)i;
        Vec3 col;
        if (i == 0)          col = {0.7f, 0.15f, 0.15f};  // X axis – red
        else if (i % 5 == 0) col = {0.5f, 0.5f, 0.5f};    // major line
        else                 col = {0.25f, 0.25f, 0.25f};  // minor line
        verts.push_back({{lo, y, z}, col});
        verts.push_back({{hi, y, z}, col});
    }
    // Lines parallel to the Z axis (sweep along X)
    for (int i = -halfExt; i <= halfExt; ++i) {
        float x = (float)i;
        Vec3 col;
        if (i == 0)          col = {0.15f, 0.15f, 0.7f};  // Z axis – blue
        else if (i % 5 == 0) col = {0.5f, 0.5f, 0.5f};
        else                 col = {0.25f, 0.25f, 0.25f};
        verts.push_back({{x, y, lo}, col});
        verts.push_back({{x, y, hi}, col});
    }
}
