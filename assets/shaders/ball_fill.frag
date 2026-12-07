#version 120

uniform vec2 effectCenter;
uniform float ballRadius;
uniform float splitAngle;

void main()
{
    vec2 fromCenter = gl_FragCoord.xy - effectCenter;
    float splitSide = dot(fromCenter, vec2(cos(splitAngle), sin(splitAngle)));
    float blend = smoothstep(-1.5, 1.5, splitSide);

    vec3 oceanBlue = vec3(0.12, 0.76, 0.91);
    vec3 sunsetOrange = vec3(1.0, 0.48, 0.25);
    vec3 color = mix(oceanBlue, sunsetOrange, blend);

    float distanceFromCenter = length(fromCenter) / ballRadius;
    float lighting = 0.88 + 0.12 * (1.0 - distanceFromCenter);
    gl_FragColor = vec4(color * lighting, 0.68);
}
