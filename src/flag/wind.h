#pragma once

#include <glm/glm.hpp>

class Wind {
public:
    glm::vec3 at(float t) const;   // wind velocity at time t

    float strength = 4.f;
    float angleDeg = 0.f;
    float gustiness = 0.5f;
    float gustFrequency = 1.5f;
};