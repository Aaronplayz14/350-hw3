#version 120

uniform sampler2D texture;
uniform float time;

void main()
{
    vec4 pixel = texture2D(texture, gl_TexCoord[0].xy);
    float pulse = 0.75 + 0.25 * sin(time * 4.0 + gl_FragCoord.x * 0.01);
    gl_FragColor = vec4(pixel.rgb * (0.9 + 0.2 * pulse), pixel.a) * gl_Color;
}
