#version 120

uniform vec2 effectCenter;
uniform float glowRadius;
uniform float time;

void main()
{
    vec2 fromCenter = (gl_FragCoord.xy - effectCenter) / glowRadius;
    float distanceSquared = dot(fromCenter, fromCenter);
    float pulse = 0.78 + 0.22 * sin(time * 3.2);
    float glow = exp(-distanceSquared * 3.0) * pulse;
    gl_FragColor = vec4(1.0, 0.68, 0.24, glow * 0.72);
}
