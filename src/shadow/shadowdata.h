#pragma once

#include "GL/glew.h"
#include "glm/glm.hpp"
#include "utils/scenedata.h"

constexpr int SHADOW_WIDTH = 1024*4;
constexpr int SHADOW_HEIGHT = 1024*4;

struct ShadowData {
    bool isPointLight = false;

    int baseLayer = -1;

    // point light has 6, otherwise has 1
    std::vector<glm::mat4> lightSpaceMatrices{};

    // only for point light
    float farPlaneDistance = 0.0f;
    glm::vec3 lightPos = glm::vec3(0.0f);
};

ShadowData createShadowData(const SceneLightData& lightData, int baseLayer);
