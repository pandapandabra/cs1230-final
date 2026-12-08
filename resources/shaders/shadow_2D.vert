#version 330 core

// declare a vec3 object-space position variable
layout(location = 0) in vec3 posInObj;

// declare a uniform mat4 to store model matrix
uniform mat4 modelMatrix;

// declare a uniform mat4 to store light matrix
uniform mat4 lightSpaceMatrix;

void main() {
    gl_Position = lightSpaceMatrix * modelMatrix * vec4(posInObj, 1);
}
