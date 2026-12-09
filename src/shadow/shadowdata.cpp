#include "shadowdata.h"

#include "glm/ext/matrix_clip_space.hpp"
#include "glm/ext/matrix_transform.hpp"

constexpr float nearPlane = 0.1f;
constexpr float farPlane = 50.0f;
constexpr float shadowRange = 25.f;
constexpr float aspect = static_cast<float>(SHADOW_WIDTH) / static_cast<float>(SHADOW_HEIGHT);

static glm::mat4 getDirectionalLightSpaceMatrix(const SceneLightData& lightData);
static glm::mat4 getSpotLightSpaceMatrix(const SceneLightData& lightData);
static std::vector<glm::mat4> getPointLightSpaceMatrix(const SceneLightData& lightData);

ShadowData createShadowData(const SceneLightData& lightData, const int baseLayer) {
    auto data = ShadowData {
        .baseLayer = baseLayer,
    };

    switch (lightData.type) {
        case LightType::LIGHT_DIRECTIONAL: {
            // get light space matrix
            data.lightSpaceMatrices.push_back(getDirectionalLightSpaceMatrix(lightData));
            break;
        }
        case LightType::LIGHT_SPOT: {
            // get light space matrix
            data.lightSpaceMatrices.push_back(getSpotLightSpaceMatrix(lightData));
            break;
        }
        case LightType::LIGHT_POINT: {
            data.isPointLight = true;
            data.farPlaneDistance = farPlane;
            data.lightPos = glm::vec3(lightData.pos);

            // get light space matrices
            auto matrices = getPointLightSpaceMatrix(lightData);
            data.lightSpaceMatrices.insert(data.lightSpaceMatrices.end(), matrices.begin(), matrices.end());
            break;
        }
    }

    return data;
}

glm::mat4 getDirectionalLightSpaceMatrix(const SceneLightData& lightData) {
    const glm::vec3 direction = glm::normalize(glm::vec3(lightData.dir));

    // get view matrix
    constexpr glm::vec3 sceneCenter(0.0f);
    constexpr float distance = 20.0f;
    const glm::vec3 lightPosition = sceneCenter - direction * distance;
    const glm::mat4 lightView = glm::lookAt(lightPosition, sceneCenter,glm::vec3(0.0f, 1.0f, 0.0f));

    // get projection matrix
    const glm::mat4 lightProjection = glm::ortho(
        -shadowRange, shadowRange,  // left, right
        -shadowRange, shadowRange,  // bottom, top
        nearPlane, farPlane   // near, far
    );

    // get light space matrix
    const glm::mat4 lightSpaceMatrix = lightProjection * lightView;
    return lightSpaceMatrix;
}

glm::mat4 getSpotLightSpaceMatrix(const SceneLightData& lightData) {
    // get light position
    const auto lightPos = glm::vec3(lightData.pos);

    // get view matrix
    const glm::vec3 direction = glm::normalize(glm::vec3(lightData.dir));
    glm::vec3 up(0.f, 1.f, 0.f);
    if (glm::abs(glm::dot(direction, up)) > 0.999f) {
        up = glm::vec3(0.f, 0.f, 1.f);
    }
    const glm::mat4 lightView = glm::lookAt(lightPos,lightPos + direction, up);

    // get projection matrix
    const float fov = 2.0f * lightData.angle;
    const glm::mat4 lightProjection = glm::perspective(fov, aspect, nearPlane, farPlane);

    // get light space matrix
    const glm::mat4 lightSpaceMatrix = lightProjection * lightView;
    return lightSpaceMatrix;
}

std::vector<glm::mat4> getPointLightSpaceMatrix(const SceneLightData& lightData) {
    std::vector<glm::mat4> matrices;

    // get projection matrix
    const glm::mat4 lightProjection = glm::perspective(glm::radians(90.0f), aspect, nearPlane, farPlane);

    // get light position
    const auto lightPos = glm::vec3(lightData.pos);

    // get view matrix and its light space matrix
    matrices.push_back(lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f)));
    matrices.push_back(lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f)));
    matrices.push_back(lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)));
    matrices.push_back(lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f)));
    matrices.push_back(lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, -1.0f, 0.0f)));
    matrices.push_back(lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, -1.0f, 0.0f)));

    return matrices;
}
