#version 330 core

// declare a vec3 object-space position variable
layout(location = 0) in vec3 posInObj;

out vec3 fragPos;

// declare a uniform mat4 to store model matrix
uniform mat4 modelMatrix;

// declare a uniform mat4 to store light matrix
uniform mat4 lightSpaceMatrix;

void main() {
    vec4 posInWorld = modelMatrix * vec4(posInObj, 1);
    fragPos = posInWorld.xyz;
    gl_Position = lightSpaceMatrix * posInWorld;
}
