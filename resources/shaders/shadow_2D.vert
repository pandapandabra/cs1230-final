#version 330 core

// declare a vec3 object-space position variable
layout(location = 0) in vec3 posInObj;

// declare a uniform mat4 to store model matrix
uniform mat4 modelMatrix;

// declare a uniform mat4 to store light matrix
uniform mat4 lightSpaceMatrix;

uniform vec3 uWind;
uniform bool uSway;
const float bendScale = 0.0035;

void main() {
    vec4 worldPos = modelMatrix * vec4(posInObj, 1);
    if (uSway) worldPos.xz += uWind.xz * (worldPos.y * bendScale);
    gl_Position = lightSpaceMatrix * modelMatrix * vec4(posInObj, 1);
}
