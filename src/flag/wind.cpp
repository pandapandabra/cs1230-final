#include "wind.h"

#include <cmath>

glm::vec3 Wind::at(float t) const {
    if (strength <= 0.f) return glm::vec3(0.f);

    float speed = strength * (1.f + gustiness * std::sin(gustFrequency * t));
    if (speed < 0.f) speed = 0.f;

    float a = glm::radians(angleDeg);
    return speed * glm::vec3(std::cos(a), 0.f, std::sin(a));
}