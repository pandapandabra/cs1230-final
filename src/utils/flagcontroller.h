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
    void drawDepth(GLint modelLoc, GLint modelInvTLoc);
    void cleanup();

    void reset();
    void adjustWind(float speedChange, float angleChangeDeg);

    glm::mat4 poleMatrix() const;
    glm::mat4 capMatrix() const;

    glm::vec3 treeWind() const { return m_treeWind; }
    float windSpeed() const { return m_wind.strength; }
    float windAngle() const { return m_wind.angleDeg; }
    void setTexture(GLuint texture) { m_texture = texture; }
    glm::vec3 poleBase() const {return m_poleBase;}


private:
    void setMaterial(GLuint shader, const glm::vec3 &diffuse, const glm::vec3 &specular, float shiny);
    glm::vec3 m_treeWind = glm::vec3(0.f);

    const glm::vec3 m_poleBase = glm::vec3(3.f, 0.f, 0.f);
    const float m_poleRadius = 0.08f;
    const float m_poleHeight = 8.f;
    Cloth m_cloth{m_poleBase + glm::vec3(m_poleRadius + 0.01f, 7.8f, 0.f),
                  4.5f, 3.f, 30, 45};
    GLuint m_texture = 0;

    Environment m_env;
    Wind m_wind;
    DynamicMesh m_clothMesh;

    const float m_dt = 1.f / 600.f;
    const int m_substeps = 10;
    float m_time = 0.f;
};