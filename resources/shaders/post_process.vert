#version 330 core

// declare variable representing a position of full screen quad position and UV coordinate
layout (location = 0) in vec3 position;
layout (location = 1) in vec2 uvCoordinate;

// declare out variable representing a UV coordinate
out vec2 uv;

void main() {
    // assign the UV layout variable to the UV "out" variable
    uv = uvCoordinate;

    gl_Position = vec4(position, 1.0);
}