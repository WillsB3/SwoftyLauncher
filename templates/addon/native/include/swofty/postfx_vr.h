// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

// The camera that wrote the depth of a single OpenVR eye. Matrices are row-major
// and use row vectors, in the game's world coordinate system.
typedef struct SwoftyPostfxEyeCamera {
    uint32_t size;
    uint32_t eye; // 0 = left, 1 = right
    uint64_t submission;
    float world_to_camera[16];
    float camera_to_world[16];
    float projection[16];
} SwoftyPostfxEyeCamera;

// Export SwoftyPostfxEyeData from the same native DLL that publishes the pass's
// desktop data. Called on the rendering thread for an active VR scene pass.
// Write at most capacity bytes, return their count, or zero to omit the pass.
// The callback must be thread-safe and must not call the PostFX data setter.
typedef uint32_t (*SwoftyPostfxEyeDataFn)(const char *pass, const SwoftyPostfxEyeCamera *camera,
                                        void *data, uint32_t capacity);
