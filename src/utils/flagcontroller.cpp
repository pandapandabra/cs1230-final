#include "flagcontroller.h"

#include <glm/gtc/matrix_transform.hpp>


void FlagController::init() {
    m_env.poles = {{m_poleBase, m_poleRadius, m_poleHeight}};
    m_clothMesh.init(m_cloth);

    m_time = 0.f;
}

void FlagController::cleanup() {
    m_clothMesh.cleanup();
}


void FlagController::reset() {
    m_cloth.reset();
    m_time = 0.f;
}

void FlagController::adjustWind(float speedChange, float angleChangeDeg) {
    m_wind.strength = glm::clamp(m_wind.strength + speedChange, 0.f, 25.f);
    m_wind.angleDeg += angleChangeDeg;
}


void FlagController::update() {
    for (int i = 0; i < m_substeps; i++) {
        m_time += m_dt;
        m_env.wind = m_wind.at(m_time);
        m_cloth.step(m_dt, m_env);
    }
    float frameDt = m_dt * m_substeps;
    float a = frameDt / (1.f + frameDt);
    m_treeWind += a * (m_env.wind - m_treeWind);
}
//Drawing

glm::mat4 FlagController::poleMatrix() const {
    return glm::translate(glm::mat4(1.f), m_poleBase + glm::vec3(0.f, m_poleHeight * 0.5f, 0.f))
    * glm::scale(glm::mat4(1.f), glm::vec3(2.f * m_poleRadius, m_poleHeight, 2.f * m_poleRadius));
}

glm::mat4 FlagController::capMatrix() const {
    return glm::translate(glm::mat4(1.f), m_poleBase + glm::vec3(0.f, m_poleHeight + 0.08f, 0.f))
    * glm::scale(glm::mat4(1.f), glm::vec3(0.3f));
}

void FlagController::setMaterial(GLuint shader, const glm::vec3 &diffuse,
                                 const glm::vec3 &specular, float shiny) {
    glUniform3fv(glGetUniformLocation(shader, "uAmbient"), 1, &diffuse[0]);
    glUniform3fv(glGetUniformLocation(shader, "uDiffuse"), 1, &diffuse[0]);
    glUniform3fv(glGetUniformLocation(shader, "uSpecular"), 1, &specular[0]);
    glUniform1f(glGetUniformLocation(shader, "uShininess"), shiny);
}

void FlagController::draw(GLuint shader) {

    m_clothMesh.update(m_cloth);

    glm::mat4 identity(1.f);
    glUniformMatrix4fv(glGetUniformLocation(shader, "uModel"), 1, GL_FALSE, &identity[0][0]);
    setMaterial(shader, glm::vec3(0.8f, 0.1f, 0.12f), glm::vec3(0.2f), 10.f);

    GLboolean cullWasOn = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);

    if (m_texture) {
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, m_texture);
        glUniform1i(glGetUniformLocation(shader, "uColorMap"), 5);
        glUniform1i(glGetUniformLocation(shader, "uUseColorMap"), GL_TRUE);
        glUniform2f(glGetUniformLocation(shader, "uColorRepeat"), 1.f, 1.f);
    }

    m_clothMesh.draw();

    glUniform1i(glGetUniformLocation(shader, "uUseColorMap"), GL_FALSE);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);

    if (cullWasOn) glEnable(GL_CULL_FACE);
    glBindVertexArray(0);
}

void FlagController::drawDepth(GLint modelLoc, GLint modelInvTLoc) {
    glm::mat4 identity(1.f);
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, &identity[0][0]);
    glUniformMatrix4fv(modelInvTLoc, 1, GL_FALSE, &identity[0][0]);

    GLboolean cullWasOn = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    m_clothMesh.draw();
    if (cullWasOn) glEnable(GL_CULL_FACE);
}