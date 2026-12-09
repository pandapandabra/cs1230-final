#include "flagcontroller.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>


void FlagController::init() {
    m_env.poles = {{m_poleBase, m_poleRadius, m_poleHeight}};
    glm::vec3 origin = m_poleBase + glm::vec3(m_poleRadius + 0.01f, 4.8f, 0.f);
    m_cloth = std::make_unique<Cloth>(origin, 3.f, 2.f, 20, 30);
    m_clothMesh.init(*m_cloth);

    m_time = 0.f;
}

void FlagController::cleanup() {
    m_clothMesh.cleanup();
}


void FlagController::reset() {
    if (!m_cloth) return;
    m_cloth->reset();
    m_time = 0.f;
}

void FlagController::adjustWind(float speedChange, float angleChangeDeg) {
    m_wind.strength = glm::clamp(m_wind.strength + speedChange, 0.f, 12.f);
    m_wind.angleDeg += angleChangeDeg;
}


void FlagController::update() {
    if (!m_cloth) return;
    for (int i = 0; i < m_substeps; i++) {
        m_time += m_dt;
        m_env.wind = m_wind.at(m_time);
        m_cloth->step(m_dt, m_env);
    }
}
// ================== Drawing

glm::mat4 FlagController::poleMatrix() const {
    // Unit cylinder: radius 0.5, height 1, centered at the origin.
    return glm::translate(glm::mat4(1.f), m_poleBase + glm::vec3(0.f, m_poleHeight * 0.5f, 0.f));
}

glm::mat4 FlagController::capMatrix() const {
    return glm::translate(glm::mat4(1.f), m_poleBase + glm::vec3(0.f, m_poleHeight + 0.08f, 0.f));
}

void FlagController::setMaterial(GLuint shader, const glm::vec3 &diffuse,
                                 const glm::vec3 &specular, float shiny) {
    glUniform3fv(glGetUniformLocation(shader, "uAmbient"), 1, &diffuse[0]);
    glUniform3fv(glGetUniformLocation(shader, "uDiffuse"), 1, &diffuse[0]);
    glUniform3fv(glGetUniformLocation(shader, "uSpecular"), 1, &specular[0]);
    glUniform1f(glGetUniformLocation(shader, "uShininess"), shiny);
}

void FlagController::draw(GLuint shader) {
    if (!m_cloth) return;

    m_clothMesh.update(*m_cloth);

    glm::mat4 identity(1.f);
    glUniformMatrix4fv(glGetUniformLocation(shader, "uModel"), 1, GL_FALSE, &identity[0][0]);
    setMaterial(shader, glm::vec3(0.8f, 0.1f, 0.12f), glm::vec3(0.2f), 10.f);

    GLboolean cullWasOn = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);

    m_clothMesh.draw();

    if (cullWasOn) glEnable(GL_CULL_FACE);
    glBindVertexArray(0);
}