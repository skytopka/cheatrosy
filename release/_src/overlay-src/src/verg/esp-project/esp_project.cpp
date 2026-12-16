#include "esp_project.h"
#include <cmath>

bool esp_project(const esp_cam_sample& cam, int sw, int sh, float x, float y, float z, float& sx, float& sy)
{
    // perspective from camera basis, vertical fov from the game camera, Y down
    float rx = x - cam.cam[0];
    float ry = y - cam.cam[1];
    float rz = z - cam.cam[2];
    float vz = rx * cam.fwd[0] + ry * cam.fwd[1] + rz * cam.fwd[2];
    if (vz < 0.15f)
        return false;
    float vx = rx * cam.right[0] + ry * cam.right[1] + rz * cam.right[2];
    float vy = rx * cam.up[0] + ry * cam.up[1] + rz * cam.up[2];
    float fov = cam.fov >= 5.f ? cam.fov : 60.f;
    float tf = 1.f / tanf(fov * 3.14159265f / 360.f);
    float kx = tf * (float)sh / (float)sw;
    sx = (vx / vz * kx + 1.f) * 0.5f * (float)sw;
    sy = (1.f - vy / vz * tf) * 0.5f * (float)sh;
    return true;
}
