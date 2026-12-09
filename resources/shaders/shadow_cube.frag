#version 330 core

// received a vec3 fragment position variable from vertice shader
in vec3 fragPos;

uniform vec3 lightPos;
uniform float farPlane;

void main() {
    float lightDistance = length(fragPos - lightPos);
    gl_FragDepth = lightDistance / farPlane;
}
