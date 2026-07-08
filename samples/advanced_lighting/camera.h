#pragma once
// ===========================================================================
// camera.h  –  free-fly camera state and per-frame update logic
//
// Usage:
//   Camera m_camera;                   // defaults: pos={4,3,6}, yaw/pitch set
//   m_camera.Update(window, dt);       // call each frame in the main loop
//   Mat4 view = m_camera.BuildView();  // use for rendering
// ===========================================================================
#include "math_utils.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "imgui.h"

struct Camera {
    Vec3   position   = {4.f, 3.f, 6.f};
    float  yaw        = -100.f * DEG2RAD;  // radians, horizontal rotation
    float  pitch      = -20.f  * DEG2RAD;  // radians, vertical rotation
    float  speed      = 5.f;               // units per second
    float  sensitivity = 0.002f;           // mouse look sensitivity

    // Internal mouse-look state
    bool   rmb        = false;
    double prevMouseX = 0.0;
    double prevMouseY = 0.0;

    // Camera basis vectors from yaw + pitch
    Vec3 Forward() const {
        return Vec3{
            std::cos(pitch) * std::sin(yaw),
            std::sin(pitch),
            std::cos(pitch) * std::cos(yaw)
        }.normalized();
    }

    Vec3 Right() const {
        return cross(Forward(), {0,1,0}).normalized();
    }

    Mat4 BuildView() const {
        Vec3 fwd = Forward();
        return lookAt(position, position + fwd, {0,1,0});
    }

    // Call once per frame. Reads keyboard and mouse from the given GLFW window.
    void Update(GLFWwindow* window, float dt) {
        if (ImGui::GetIO().WantCaptureKeyboard) return;

        Vec3  fwd   = Forward();
        Vec3  right = Right();
        float s     = speed * dt;
        // Holding Shift triples speed
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) s *= 3.f;

        if (glfwGetKey(window, GLFW_KEY_W)     == GLFW_PRESS) position += fwd   * s;
        if (glfwGetKey(window, GLFW_KEY_S)     == GLFW_PRESS) position -= fwd   * s;
        if (glfwGetKey(window, GLFW_KEY_D)     == GLFW_PRESS) position += right * s;
        if (glfwGetKey(window, GLFW_KEY_A)     == GLFW_PRESS) position -= right * s;
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) position.y += s;
        if (glfwGetKey(window, GLFW_KEY_C)     == GLFW_PRESS) position.y -= s;

        // Mouse look – active only while right mouse button is held
        bool rmbNow = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        if (rmbNow) {
            if (!rmb) {
                // Button just pressed – capture cursor and record position
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                prevMouseX = mx;
                prevMouseY = my;
            } else {
                double dx = mx - prevMouseX;
                double dy = my - prevMouseY;
                yaw   -= static_cast<float>(dx) * sensitivity;
                pitch -= static_cast<float>(dy) * sensitivity;
                // Clamp pitch to avoid gimbal lock
                const float maxPitch = 89.f * DEG2RAD;
                if (pitch >  maxPitch) pitch =  maxPitch;
                if (pitch < -maxPitch) pitch = -maxPitch;
            }
            prevMouseX = mx;
            prevMouseY = my;
        } else if (rmb) {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
        rmb = rmbNow;
    }
};
