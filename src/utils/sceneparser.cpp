#include "sceneparser.h"
#include "scenefilereader.h"
#include <glm/gtx/transform.hpp>

#include "sceneparser.h"
#include "scenefilereader.h"

#include <glm/glm.hpp>
#include <cmath>
#include <functional>

namespace {

// translation matrix
glm::mat4 translation(glm::vec3 t) {
    glm::mat4 m(1.f);
    m[3] = glm::vec4(t, 1.f);
    return m;
}

// scaling matrix
glm::mat4 scaling(glm::vec3 s) {
    glm::mat4 m(1.f);
    m[0][0] = s.x;
    m[1][1] = s.y;
    m[2][2] = s.z;
    return m;
}

// rotation matrix
glm::mat4 rotation(glm::vec3 axis, float angle) {
    if (glm::length(axis) < 1e-6f) {
        return glm::mat4(1.f);
    }

    axis = glm::normalize(axis);
    float c = std::cos(angle);
    float s = std::sin(angle);
    float k = 1.f - c;

    glm::mat4 m(1.f);

    m[0][0] = c + axis.x * axis.x * k;
    m[1][0] = axis.x * axis.y * k + axis.z * s;
    m[2][0] = axis.x * axis.z * k - axis.y * s;

    m[0][1] = axis.x * axis.y * k - axis.z * s;
    m[1][1] = c + axis.y * axis.y * k;
    m[2][1] = axis.y * axis.z * k + axis.x * s;

    m[0][2] = axis.x * axis.z * k + axis.y * s;
    m[1][2] = axis.y * axis.z * k - axis.x * s;
    m[2][2] = c + axis.z * axis.z * k;

    return m;
}

}

bool SceneParser::parse(std::string filepath, RenderData &renderData) {

    ScenefileReader reader(filepath);

    if (!reader.readJSON()) {
        return false;
    }

    renderData = {};

    renderData.cameraData = reader.getCameraData();
    renderData.globalData = reader.getGlobalData();

    std::function<void(const SceneNode *, const glm::mat4 &)> visit;

    visit = [&](const SceneNode *node, const glm::mat4 &parent) {

        if (!node) {
            return;
        }

        glm::mat4 ctm = parent;

        for (const auto *t : node->transformations) {
            if (!t) continue;

            switch (t->type) {

            case TransformationType::TRANSFORMATION_TRANSLATE:
                ctm *= translation(t->translate);
                break;

            case TransformationType::TRANSFORMATION_SCALE:
                ctm *= scaling(t->scale);
                break;

            case TransformationType::TRANSFORMATION_ROTATE:
                ctm *= rotation(t->rotate, t->angle);
                break;

            case TransformationType::TRANSFORMATION_MATRIX:
                ctm *= t->matrix;
                break;
            }
        }

        for (const auto *primitive : node->primitives) {
            if (!primitive) continue;

            renderData.shapes.push_back({*primitive, ctm});
        }

        for (const auto *light : node->lights) {
            if (!light) continue;

            SceneLightData ld{};
            ld.id = light->id;
            ld.type = light->type;
            ld.color = light->color;
            ld.function = light->function;
            ld.angle = light->angle;
            ld.penumbra = light->penumbra;
            ld.width = light->width;
            ld.height = light->height;

            ld.pos = ctm * glm::vec4(0, 0, 0, 1);

            glm::vec3 direction = glm::vec3(ctm * glm::vec4(light->dir));

            if (glm::length(direction) > 1e-6f) {
                direction = glm::normalize(direction);
            }

            ld.dir = glm::vec4(direction, 0);

            renderData.lights.push_back(ld);
        }

        for (const auto *child : node->children) {
            visit(child, ctm);
        }
    };

    visit(reader.getRootNode(), glm::mat4(1.f));

    return true;
}