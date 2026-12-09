#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <memory>
#include <string>

#include "flag/cloth.h"
#include "flag/dynamicmesh.h"
#include "flag/wind.h"

class FlagController {
public:
    void init();
    void update();
    void draw(GLuint shader);
    void cleanup();

    void reset();
    void adjustWind(float speedChange, float angleChangeDeg);

    glm::mat4 poleMatrix() const;
    glm::mat4 capMatrix() const;

    float windSpeed() const { return m_wind.strength; }
    float windAngle() const { return m_wind.angleDeg; }

private:
    void setMaterial(GLuint shader, const glm::vec3 &diffuse, const glm::vec3 &specular, float shiny);

    const glm::vec3 m_poleBase = glm::vec3(0.f);
    const float m_poleRadius = 0.06f;
    const float m_poleHeight = 5.f;

    Environment m_env;
    Wind m_wind;
    std::unique_ptr<Cloth> m_cloth;
    DynamicMesh m_clothMesh;

    const float m_dt = 1.f / 600.f;
    const int m_substeps = 10;
    float m_time = 0.f;
};