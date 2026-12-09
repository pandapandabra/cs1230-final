#version 330 core

in vec2 vNDC;
out vec4 fragColor;

uniform mat4 uInvProjection;
uniform mat4 uInvView;
uniform sampler2D uCloudTexture;
uniform vec3 uSkyColor;
uniform vec3 uSunDirection;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform float uCloudTime;

void main() {
    vec4 viewPos = uInvProjection * vec4(vNDC, 1.0, 1.0);
    vec3 viewDir = normalize(viewPos.xyz / viewPos.w);
    vec3 ray = normalize(mat3(uInvView) * viewDir);

    float elevation = ray.y;

    vec3 horizonColor = uSkyColor;
    vec3 zenithColor = uSkyColor * vec3(0.5, 0.7, 1.0);
    vec3 lowerSkyColor = uSkyColor * vec3(0.45, 0.55, 0.75);

    float upperBlend = smoothstep(0.0, 1.0, elevation);
    float lowerBlend = smoothstep(-0.8, 0.0, elevation);

    vec3 color = mix(lowerSkyColor, horizonColor, lowerBlend);
    color = mix(color, zenithColor, upperBlend);

    // Sun
    float sunDot = dot(ray, normalize(uSunDirection));
    float sunDisk = smoothstep(0.997, 0.9985, sunDot);
    float sunGlow = pow(max(sunDot, 0.0), 64.0);
    color += uSunColor * uSunIntensity * (sunDisk * 1.5 + sunGlow * 0.25);

    // Moon
    vec3 moonDirection = -normalize(uSunDirection);
    float moonVisibility = smoothstep(0.02, 0.35, -uSunDirection.y);
    float moonDot = dot(ray, moonDirection);
    float moonDisk = smoothstep(0.9985, 0.9995, moonDot);
    float moonGlow = pow(max(moonDot, 0.0), 90.0);
    vec3 moonColor = vec3(0.75, 0.85, 1.0);
    color += moonColor * moonVisibility * (moonDisk * 1.2 + moonGlow * 0.15);

    // Clouds
    float projectionScale = sqrt(elevation * elevation + 0.0625);
    vec2 uv = ray.xz / projectionScale * 0.15;
    uv += vec2(uCloudTime, uCloudTime * 0.3);
    float density = texture(uCloudTexture, uv).r;

    float horizonFade = smoothstep(0.03, 0.35, elevation);

    float cloudAlpha = smoothstep(0.1, 0.85, density) * horizonFade * 0.65;

    vec3 cloudColor = mix(vec3(0.08, 0.09, 0.14), vec3(1.0, 0.98, 0.95), uSunIntensity);

    color = mix(color, cloudColor, cloudAlpha);

    fragColor = vec4(color, 1.0);
}