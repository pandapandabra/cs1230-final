#version 330 core

layout(location = 0) in vec2 aPosition;

out vec2 vNDC;

void main() {
    vNDC = aPosition;
    gl_Position = vec4(aPosition, 1.0, 1.0);
}